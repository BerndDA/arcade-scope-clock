#include "sid_bus.h"

#include <zephyr/drivers/clock_control.h>
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(sid_bus, LOG_LEVEL_INF);

#define SID_NODE DT_NODELABEL(sid)

/* Bits of the upper byte, see hardware/sid/README.md */
#define CTL_AMP_EN BIT(14)
#define CTL_RES_N  BIT(13)

static const struct spi_dt_spec spi =
	SPI_DT_SPEC_GET(SID_NODE, SPI_OP_MODE_MASTER | SPI_TRANSFER_MSB | SPI_WORD_SET(8));
static const struct gpio_dt_spec cs = GPIO_DT_SPEC_GET(SID_NODE, sid_cs_gpios);
static const struct gpio_dt_spec oe = GPIO_DT_SPEC_GET(SID_NODE, oe_gpios);
static const struct pwm_dt_spec phi2 = PWM_DT_SPEC_GET(SID_NODE);

static uint16_t ctl; /* AMP_EN and RES# as currently driven */

static void shift_out(uint16_t word)
{
	uint8_t tx[2] = {word >> 8, word & 0xff};
	const struct spi_buf buf = {.buf = tx, .len = sizeof(tx)};
	const struct spi_buf_set set = {.buffers = &buf, .count = 1};

	spi_write_dt(&spi, &set); /* RCLK (the CS) rises at the end: latched */
}

void sid_bus_write(uint8_t reg, uint8_t val)
{
	shift_out(ctl | ((reg & 0x1f) << 8) | val);
	/* CS# low for 2 us: always spans a whole PHI2 cycle, whose falling edge stores */
	gpio_pin_set_dt(&cs, 1);
	k_busy_wait(2);
	gpio_pin_set_dt(&cs, 0);
}

void sid_bus_reset(void)
{
	ctl &= ~CTL_RES_N;
	shift_out(ctl);
	k_busy_wait(20);
	ctl |= CTL_RES_N;
	shift_out(ctl);
}

void sid_bus_amp(bool on)
{
	ctl = on ? (ctl | CTL_AMP_EN) : (ctl & ~CTL_AMP_EN);
	shift_out(ctl);
}

/* PHI2 comes from HFCLK: run it from the crystal, not the +-1.5 % RC */
static int start_hfxo(void)
{
	struct onoff_manager *mgr = z_nrf_clock_control_get_onoff(CLOCK_CONTROL_NRF_SUBSYS_HF);
	struct onoff_client cli;
	int res, err;

	sys_notify_init_spinwait(&cli.notify);
	err = onoff_request(mgr, &cli);
	if (err < 0) {
		return err;
	}
	do {
		err = sys_notify_fetch_result(&cli.notify, &res);
	} while (err == -EAGAIN);
	return err ? err : res;
}

int sid_bus_init(void)
{
	int err;

	if (!spi_is_ready_dt(&spi) || !gpio_is_ready_dt(&cs) || !gpio_is_ready_dt(&oe) ||
	    !pwm_is_ready_dt(&phi2)) {
		LOG_ERR("SID bus devices not ready");
		return -ENODEV;
	}
	gpio_pin_configure_dt(&cs, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&oe, GPIO_OUTPUT_INACTIVE); /* 595 outputs off */

	err = start_hfxo();
	if (err) {
		LOG_WRN("HFXO request failed (%d), PHI2 runs from the RC", err);
	}

	/* 1. PHI2 */
	err = pwm_set_dt(&phi2, PWM_NSEC(1000), PWM_NSEC(500));
	if (err) {
		LOG_ERR("PHI2 PWM: %d", err);
		return err;
	}

	/* 2. RES# = 0, amplifier off, then let the 595s drive */
	ctl = 0;
	shift_out(ctl);
	gpio_pin_set_dt(&oe, 1);

	/* 3. Out of reset after more than ten PHI2 cycles */
	k_busy_wait(20);
	ctl = CTL_RES_N;
	shift_out(ctl);

	/* 4. Amplifier on 10 ms later, against the pop */
	k_msleep(10);
	sid_bus_amp(true);

	LOG_INF("SID bus up: PHI2 1 MHz, SPI %u Hz", spi.config.frequency);
	return 0;
}
