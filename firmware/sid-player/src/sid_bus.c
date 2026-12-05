#include "sid_bus.h"

#include <zephyr/drivers/clock_control.h>
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <cmsis_core.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_spim.h>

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

/*
 * Fast path. Zephyr's SPI driver sets up the pins at boot, but a transfer
 * through it costs about 43 us (locking, DMA setup, an interrupt); sample
 * tunes write the SID over 10000 times a second. So the writes program SPIM
 * directly and poll for the end, and the GPIOs go through their registers.
 */
#define SPIM ((NRF_SPIM_Type *)DT_REG_ADDR(DT_BUS(SID_NODE)))
#define GPIO_ABS(ctlr, pin) NRF_GPIO_PIN_MAP(DT_PROP(ctlr, port), pin)
#define RCLK_PIN GPIO_ABS(DT_GPIO_CTLR_BY_IDX(DT_BUS(SID_NODE), cs_gpios, 0), \
			  DT_GPIO_PIN_BY_IDX(DT_BUS(SID_NODE), cs_gpios, 0))
#define CS_PIN GPIO_ABS(DT_GPIO_CTLR(SID_NODE, sid_cs_gpios), DT_GPIO_PIN(SID_NODE, sid_cs_gpios))

BUILD_ASSERT(DT_GPIO_FLAGS(SID_NODE, sid_cs_gpios) & GPIO_ACTIVE_LOW, "SID CS# is active low");

static uint16_t ctl;  /* AMP_EN and RES# as currently driven */
static uint8_t tx[2]; /* EasyDMA reads from RAM */

static void shift_out(uint16_t word)
{
	tx[0] = word >> 8;
	tx[1] = word & 0xff;
	nrf_gpio_pin_clear(RCLK_PIN);
	nrf_spim_tx_buffer_set(SPIM, tx, sizeof(tx));
	nrf_spim_rx_buffer_set(SPIM, NULL, 0);
	nrf_spim_event_clear(SPIM, NRF_SPIM_EVENT_END);
	nrf_spim_task_trigger(SPIM, NRF_SPIM_TASK_START);
	while (!nrf_spim_event_check(SPIM, NRF_SPIM_EVENT_END)) {
	}
	nrf_gpio_pin_set(RCLK_PIN); /* rising edge: the 595s latch the word */
}

/* 1.5 us: always spans a whole PHI2 cycle, whose falling edge stores */
static inline void cs_pulse(void)
{
	uint32_t t0 = DWT->CYCCNT;
	uint32_t len = SystemCoreClock / 1000000 * 3 / 2;

	nrf_gpio_pin_clear(CS_PIN);
	while (DWT->CYCCNT - t0 < len) {
	}
	nrf_gpio_pin_set(CS_PIN);
}

void sid_bus_write(uint8_t reg, uint8_t val)
{
	shift_out(ctl | ((reg & 0x1f) << 8) | val);
	cs_pulse();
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

	/* Cycle counter, for the CS# pulse */
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

	/* Take SPIM over from the driver: mode 0, MSB first, no interrupts */
	nrf_spim_int_disable(SPIM, 0xffffffff);
	nrf_spim_configure(SPIM, NRF_SPIM_MODE_0, NRF_SPIM_BIT_ORDER_MSB_FIRST);
	nrf_spim_frequency_set(SPIM, NRF_SPIM_FREQ_8M);
	nrf_spim_orc_set(SPIM, 0);
	nrf_spim_enable(SPIM);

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

	LOG_INF("SID bus up: PHI2 1 MHz, SPIM 8 MHz");
	return 0;
}
