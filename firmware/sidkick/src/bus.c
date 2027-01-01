/* bus.h */
#include "bus.h"

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "hardware/timer.h"
#include "pico.h"

#include "bus.pio.h"
#include "pins.h"

#define RING 1024           /* 6 ms of nothing but writes */
static struct bus_write ring[RING];
static volatile uint32_t head, tail;
static volatile struct bus_stats stats;
static uint sm;

static void __not_in_flash_func(arrived)(void)
{
	while (!pio_sm_is_rx_fifo_empty(pio0, sm)) {
		const uint32_t in = pio0->rxf[sm];
		if (in >> PIN_RW & 1) { stats.reads++; continue; }
		if (head - tail >= RING) { stats.lost++; continue; }
		ring[head % RING] = (struct bus_write){ timer_hw->timerawl, in >> PIN_A0 & 31, (uint8_t)in };
		__dmb();
		head++;
		stats.writes++;
	}
	if (pio0->fdebug >> (PIO_FDEBUG_RXSTALL_LSB + sm) & 1) { pio0->fdebug = 1u << (PIO_FDEBUG_RXSTALL_LSB + sm); stats.late++; }
}

bool __not_in_flash_func(bus_take)(struct bus_write *w)
{
	if (head == tail) return false;
	*w = ring[tail % RING];
	__dmb();
	tail++;
	return true;
}

struct bus_stats bus_stats(void) { return (struct bus_stats){ stats.writes, stats.reads, stats.lost, stats.late }; }

/* bus.pio waits in steps of 1/150 us */
void bus_clock(void) { pio_sm_set_clkdiv_int_frac8(pio0, sm, clock_get_hz(clk_sys) / 150000000, 0); }

void bus_start(void)
{
	/* all of it only listened to: PHI2 is the clock's, and nothing switches the lines (they come straight in) */
	for (uint p = PIN_D0; p <= PIN_CS; p++) { gpio_init(p); gpio_disable_pulls(p); }
	for (uint p = PIN_A0; p <= PIN_A0 + 4; p++) { gpio_init(p); gpio_disable_pulls(p); }

	sm = (uint)pio_claim_unused_sm(pio0, true);
	const uint at = (uint)pio_add_program(pio0, &bus_program);
	pio_sm_config c = bus_program_get_default_config(at);
	sm_config_set_in_pins(&c, 0);
	sm_config_set_jmp_pin(&c, PIN_CS);
	sm_config_set_in_shift(&c, false, true, 32);
	sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
	pio_sm_init(pio0, sm, at, &c);
	pio_set_irq0_source_enabled(pio0, (enum pio_interrupt_source)((uint)pis_sm0_rx_fifo_not_empty + sm), true);
	irq_set_exclusive_handler(PIO0_IRQ_0, arrived);
	irq_set_priority(PIO0_IRQ_0, PICO_HIGHEST_IRQ_PRIORITY);
	irq_set_enabled(PIO0_IRQ_0, true);
	bus_clock();
	pio_sm_set_enabled(pio0, sm, true);
}
