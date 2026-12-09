/*
 * The SID board's bus, see sid_bus.h.
 *
 * The emulator runs ahead (tunes.c: 25 ms) and queues each write with its
 * due time. A hardware alarm fires at the oldest one; its handler sends all
 * that are due and sets the alarm for the next. One write takes about 4 us:
 * 16 bits at 10 MHz, the latch, then CS# low for 2 us (always a whole PHI2
 * cycle, whose falling edge stores the value).
 */
#include "sid_bus.h"

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "hardware/sync.h"
#include "hardware/timer.h"
#include "pico/stdlib.h"

#define PIN_PHI2 20
#define PIN_CS   21
#define PIN_OE   22
#define PIN_SCK  26
#define PIN_SER  27
#define PIN_RCLK 28

/* The upper byte's control bits; below them the register number */
#define CTL_AMP_EN (1u << 14)
#define CTL_RES_N  (1u << 13)

#define QSIZE 2048   /* a power of two; a digi tune queues a few hundred in 25 ms, @digi 800 (32 kHz) */

static struct {
	uint32_t due;
	uint8_t reg, val;
} q[QSIZE];
static volatile uint32_t q_head, q_tail;   /* head: next to send (the alarm); tail: next free (the main loop) */
static volatile bool armed;                /* the alarm will come: it has writes to send */
static int alarm = -1;
static uint16_t ctl;
static volatile struct sid_bus_stats stats;

static void __not_in_flash_func(shift_out)(uint16_t word)
{
	gpio_put(PIN_RCLK, 0);
	spi_write16_blocking(spi1, &word, 1);   /* returns when the last bit is out */
	gpio_put(PIN_RCLK, 1);                  /* rising edge: the 595s latch the word */
}

static void __not_in_flash_func(write_reg)(uint8_t reg, uint8_t val)
{
	shift_out((uint16_t)(ctl | (reg & 0x1Fu) << 8 | val));
	gpio_put(PIN_CS, 0);
	busy_wait_at_least_cycles(2 * 150);   /* 2 us at 150 MHz */
	gpio_put(PIN_CS, 1);
}

/* The alarm: send what is due, then wait for the next */
static void __not_in_flash_func(on_alarm)(uint alarm_num)
{
	for (;;) {
		uint32_t h = q_head;
		if (h == q_tail) {   /* empty: sid_bus_queue() sets the alarm again */
			armed = false;
			return;
		}
		uint32_t now = time_us_32(), due = q[h % QSIZE].due;
		if ((int32_t)(due - now) > 1) {
			/* Not yet: wake then. If it passed meanwhile, the call says so: go on */
			if (!hardware_alarm_set_target(alarm_num, from_us_since_boot(time_us_64() + (due - now)))) return;
			continue;
		}
		write_reg(q[h % QSIZE].reg, q[h % QSIZE].val);
		uint32_t late = now - due;
		if ((int32_t)late > 0 && late > stats.late_max) stats.late_max = late;
		stats.writes++;
		q_head = h + 1;
	}
}

/* With interrupts off for a moment: the alarm runs on this core too */
bool sid_bus_queue(uint32_t due_us, uint8_t reg, uint8_t val)
{
	uint32_t irq = save_and_disable_interrupts();
	uint32_t t = q_tail, n = t - q_head;
	bool ok = n < QSIZE;

	if (ok) {
		q[t % QSIZE].due = due_us;
		q[t % QSIZE].reg = reg;
		q[t % QSIZE].val = val;
		q_tail = t + 1;
		if (n + 1 > stats.queued_max) stats.queued_max = n + 1;
		if (!armed) {   /* the alarm had nothing: start it */
			armed = true;
			if (hardware_alarm_set_target((uint)alarm, from_us_since_boot(time_us_64() + 2))) on_alarm((uint)alarm);
		}
	} else {
		stats.dropped++;
	}
	restore_interrupts(irq);
	return ok;
}

void sid_bus_flush(void)
{
	uint32_t irq = save_and_disable_interrupts();
	hardware_alarm_cancel((uint)alarm);
	armed = false;
	q_head = q_tail;
	ctl &= ~CTL_RES_N;   /* reset: all registers 0, silent */
	shift_out(ctl);
	busy_wait_us(20);    /* more than ten PHI2 cycles */
	ctl |= CTL_RES_N;
	shift_out(ctl);
	restore_interrupts(irq);
}

void sid_bus_get_stats(struct sid_bus_stats *st, bool reset)
{
	uint32_t irq = save_and_disable_interrupts();
	st->writes = stats.writes;
	st->dropped = stats.dropped;
	st->late_max = stats.late_max;
	st->queued_max = stats.queued_max;
	if (reset) {
		stats.writes = stats.dropped = stats.late_max = stats.queued_max = 0;
	}
	restore_interrupts(irq);
}

void sid_bus_init(void)
{
	gpio_init(PIN_CS);
	gpio_put(PIN_CS, 1);
	gpio_set_dir(PIN_CS, GPIO_OUT);
	gpio_init(PIN_OE);
	gpio_put(PIN_OE, 1);   /* the 595s' outputs off for now: the board's pull-downs hold the SID in reset */
	gpio_set_dir(PIN_OE, GPIO_OUT);
	gpio_init(PIN_RCLK);
	gpio_put(PIN_RCLK, 1);
	gpio_set_dir(PIN_RCLK, GPIO_OUT);
	spi_init(spi1, 10 * 1000 * 1000);
	spi_set_format(spi1, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
	gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
	gpio_set_function(PIN_SER, GPIO_FUNC_SPI);

	/* 1. PHI2: 1 MHz, half high (150 MHz / 150) */
	uint slice = pwm_gpio_to_slice_num(PIN_PHI2);
	gpio_set_function(PIN_PHI2, GPIO_FUNC_PWM);
	pwm_set_clkdiv_int_frac(slice, (uint8_t)(clock_get_hz(clk_sys) / 150000000u), 0);
	pwm_set_wrap(slice, 149);
	pwm_set_gpio_level(PIN_PHI2, 75);
	pwm_set_enabled(slice, true);
	/* 2. RES# low, amplifier off, then let the 595s drive */
	ctl = 0;
	shift_out(ctl);
	gpio_put(PIN_OE, 0);
	/* 3. Out of reset after more than ten PHI2 cycles */
	busy_wait_us(20);
	ctl = CTL_RES_N;
	shift_out(ctl);
	/* 4. The amplifier 10 ms later, against the pop */
	sleep_ms(10);
	ctl |= CTL_AMP_EN;
	shift_out(ctl);

	alarm = hardware_alarm_claim_unused(true);
	hardware_alarm_set_callback((uint)alarm, on_alarm);
}
