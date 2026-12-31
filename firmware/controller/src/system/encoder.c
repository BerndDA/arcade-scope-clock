/* The rotary encoder, see encoder.h */
#include "encoder.h"

#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

#define TURN_PINS (1u << PIN_ENC_A | 1u << PIN_ENC_B)
#define EDGES (GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL)

static uint8_t was = 3;          /* A << 1 | B; 3: both open, as between two clicks */
static int8_t quarters;          /* since the last click */
static volatile int clicks;

/* A click is four steps, clockwise 3 1 0 2 3. Bouncing goes to and fro and adds up to nothing; a step that
 * was missed (both changed) counts as none, so a click is whatever comes back to rest with most of its steps */
static void __not_in_flash_func(turned)(uint8_t ab)
{
	static const int8_t step[16] = {   /* was << 2 | ab */
		0, -1, 1, 0,
		1, 0, 0, -1,
		-1, 0, 0, 1,
		0, 1, -1, 0,
	};
	quarters = (int8_t)(quarters + step[was << 2 | ab]);
	was = ab;
	if (ab != 3) return;
	if (quarters >= 2) clicks = clicks + 1;
	else if (quarters <= -2) clicks = clicks - 1;
	quarters = 0;
}

static void __not_in_flash_func(edge)(void)
{
	gpio_acknowledge_irq(PIN_ENC_A, EDGES);
	gpio_acknowledge_irq(PIN_ENC_B, EDGES);
	turned((uint8_t)(gpio_get(PIN_ENC_A) << 1 | gpio_get(PIN_ENC_B)));
}

void encoder_init(void)
{
	static const uint8_t pins[] = {PIN_ENC_A, PIN_ENC_B, PIN_ENC_SW};

	for (int i = 0; i < 3; i++) {
		gpio_init(pins[i]);
		gpio_pull_up(pins[i]);   /* beside the board's 10k: a bare Pico's are high, too */
	}
	busy_wait_us(500);               /* the 10 nF */
	was = (uint8_t)(gpio_get(PIN_ENC_A) << 1 | gpio_get(PIN_ENC_B));
	gpio_add_raw_irq_handler_masked(TURN_PINS, edge);   /* beside the Wi-Fi chip's own */
	gpio_set_irq_enabled(PIN_ENC_A, EDGES, true);
	gpio_set_irq_enabled(PIN_ENC_B, EDGES, true);
	irq_set_enabled(IO_IRQ_BANK0, true);
}

int encoder_turned(void)
{
	const uint32_t irq = save_and_disable_interrupts();
	const int n = clicks;

	clicks = 0;
	restore_interrupts(irq);
	return n;
}

enum encoder_event encoder_button(uint32_t now_ms)
{
	static bool down, held;
	static uint32_t since;
	const bool on = !gpio_get(PIN_ENC_SW);

	if (on && !down) {
		down = true;
		held = false;
		since = now_ms;
	} else if (on && !held && now_ms - since >= ENCODER_HOLD_MS) {
		held = true;
		return ENCODER_HOLD;
	} else if (!on && down) {
		down = false;
		if (!held) return ENCODER_PUSH;
	}
	return ENCODER_NONE;
}
