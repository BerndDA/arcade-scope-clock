/* led.h */
#include "led.h"

#include "hardware/clocks.h"
#include "hardware/pio.h"

#include "bus.pio.h"
#include "pins.h"

static uint sm;

void led_set(uint32_t rgb)
{
	if (!pio_sm_is_tx_fifo_empty(pio1, sm)) return;
	pio_sm_put(pio1, sm, (rgb >> 8 & 0xFF) << 24 | (rgb >> 16 & 0xFF) << 16 | (rgb & 0xFF) << 8);
}

void led_start(void)
{
	const uint at = (uint)pio_add_program(pio1, &led_program);
	sm = (uint)pio_claim_unused_sm(pio1, true);
	pio_sm_config c = led_program_get_default_config(at);
	sm_config_set_sideset_pins(&c, PIN_LED);
	sm_config_set_out_shift(&c, false, true, 24);
	sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
	sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / 8e6f);     /* ten to a bit of 1.25 us */
	pio_sm_set_pins_with_mask(pio1, sm, 0, 1u << PIN_LED);
	pio_sm_set_consecutive_pindirs(pio1, sm, PIN_LED, 1, true);
	pio_gpio_init(pio1, PIN_LED);
	pio_sm_init(pio1, sm, at, &c);
	pio_sm_set_enabled(pio1, sm, true);
	led_set(0);
}
