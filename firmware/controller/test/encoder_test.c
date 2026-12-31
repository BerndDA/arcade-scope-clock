/* The encoder's clicks and its switch, with a bouncing one (make check) */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* The SDK's part of it */
typedef unsigned uint;
static uint32_t pins = ~0u;
static void (*handler)(void);
enum { GPIO_IRQ_EDGE_FALL = 4, GPIO_IRQ_EDGE_RISE = 8, IO_IRQ_BANK0 = 21 };
#define __not_in_flash_func(f) f
static bool gpio_get(uint p) { return pins >> p & 1; }
static void gpio_init(uint p) { (void)p; }
static void gpio_pull_up(uint p) { (void)p; }
static void gpio_acknowledge_irq(uint p, uint32_t e) { (void)p; (void)e; }
static void gpio_add_raw_irq_handler_masked(uint32_t m, void (*h)(void)) { (void)m; handler = h; }
static void gpio_set_irq_enabled(uint p, uint32_t e, bool on) { (void)p; (void)e; (void)on; }
static void irq_set_enabled(uint n, bool on) { (void)n; (void)on; }
static void busy_wait_us(uint32_t us) { (void)us; }
static uint32_t save_and_disable_interrupts(void) { return 0; }
static void restore_interrupts(uint32_t s) { (void)s; }
/* (their headers: empty, test/encoder_sdk) */
#include "../src/system/encoder.c"

static int bad;
static void set(uint pin, bool on)
{
	pins = (pins & ~(1u << pin)) | (uint32_t)on << pin;
	handler();
}
static void contact(uint pin, bool on, int bounces)
{
	for (int i = 0; i < bounces; i++) { set(pin, on); set(pin, !on); }
	set(pin, on);
}
/* Clockwise: CLK closes first */
static void click(int dir, int bounces)
{
	const uint a = dir > 0 ? PIN_ENC_A : PIN_ENC_B, b = dir > 0 ? PIN_ENC_B : PIN_ENC_A;
	contact(a, false, bounces); contact(b, false, bounces); contact(a, true, bounces); contact(b, true, bounces);
}
static void is(int got, int want, const char *what) { if (got != want) { printf("encoder: %s: %d, not %d\n", what, got, want); bad++; } }

int main(void)
{
	encoder_init();
	is(encoder_turned(), 0, "at rest");
	for (int bounces = 0; bounces < 4; bounces++) {
		for (int i = 0; i < 5; i++) click(1, bounces);
		is(encoder_turned(), 5, "clockwise");
		is(encoder_turned(), 0, "taken");
		for (int i = 0; i < 3; i++) click(-1, bounces);
		is(encoder_turned(), -3, "anticlockwise");
	}
	/* half a click and back is none */
	set(PIN_ENC_A, false); set(PIN_ENC_B, false); set(PIN_ENC_B, true); set(PIN_ENC_A, true);
	is(encoder_turned(), 0, "half a click");
	/* the interrupt came late once, both changed: still one click */
	set(PIN_ENC_A, false); pins &= ~(1u << PIN_ENC_B); pins |= 1u << PIN_ENC_A; handler(); set(PIN_ENC_B, true);
	is(encoder_turned(), 1, "a step missed");

	/* the switch */
	const uint32_t sw = 1u << PIN_ENC_SW;
	uint32_t t = 0xFFFFFF00u;   /* over the counter's end, too */
	is(encoder_button(t), ENCODER_NONE, "open");
	pins &= ~sw;
	is(encoder_button(t += 20), ENCODER_NONE, "down");
	is(encoder_button(t += 100), ENCODER_NONE, "still down");
	pins |= sw;
	is(encoder_button(t += 20), ENCODER_PUSH, "up");
	is(encoder_button(t += 20), ENCODER_NONE, "after it");
	pins &= ~sw;
	int holds = 0, others = 0;
	for (int i = 0; i < 100; i++) { const enum encoder_event e = encoder_button(t += 20); holds += e == ENCODER_HOLD; others += e == ENCODER_PUSH; }
	pins |= sw;
	is(holds, 1, "held");
	is(others, 0, "held, pushes");
	is(encoder_button(t += 20), ENCODER_NONE, "let go after it");
	if (!bad) printf("encoder_test: ok\n");
	return bad != 0;
}
