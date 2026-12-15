/*
 * SID bridge: a second Pico 2 W stands in for the SID board. It takes the
 * controller's SID bus from J4 (the two 74HC595s' SCK, SER, RCLK and CS#, as
 * firmware/controller/src/sid_bus.c drives them) and plays each write on a
 * SIDKick pico wired to its own pins (the controller's SID_BUS_PARALLEL
 * wiring, the same sid_bus.c).
 *
 * In from the controller's J4 (3.3 V, straight from its Pico):
 *   GP2 SCK (J4 pin 11), GP3 SER (pin 12), GP4 RCLK (pin 13), GP5 CS# (pin 8), GND (pin 10).
 *
 * The word, as the SID board's 595s hold it: bit 15 the SIDKick's command
 * mark (spare on the SID board), 14 AMP_EN, 13 RES#, 12-8 the register,
 * 7-0 the value.
 * - Core 1 watches the bus: the PIO shifts SER in at each SCK edge; at
 *   RCLK's rising edge core 1 has it push the word; at CS#'s falling edge it
 *   queues a write of the latched word, and when RES# goes low a reset.
 *   It never waits on anything else, so no edge is missed (a write comes
 *   every 4 us at the most).
 * - Core 0 takes the queue and sends each to the SIDKick (sid_bus.c: about
 *   2 us a write; a reset writes every register).
 * The controller times the writes; the bridge adds a few microseconds.
 * The controller is built with SID_BUS=BRIDGE: its SIDKick commands (chip,
 * DAC mode) carry bit 15, and it plays the tunes for the SIDKick's PHI2.
 */
#include <stdio.h>

#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "sid_bus.h"
#include "sr595.pio.h"

#define PIN_SCK  sr595_SCK_PIN   /* 2, in sr595.pio */
#define PIN_SER  3
#define PIN_RCLK 4
#define PIN_CS   5

#define W_CMD   (1u << 15)
#define W_RES_N (1u << 13)

/* Events from core 1 to core 0: a word to write, or RESET */
#define RESET 0xFFFFFFFFu
#define QSIZE 4096
static volatile uint32_t ev[QSIZE];
static volatile uint32_t ev_head, ev_tail;   /* head: core 0 reads; tail: core 1 writes */
static volatile uint32_t lost, words, resets;
static volatile uint32_t rclks, css, last_word;
#define FREE_PINS 0x000F01FCu   /* GP2-8, GP16-19: the ones the SIDKick's bus leaves */
static volatile uint32_t edges[32];   /* per free pin, for the log: which wire arrives where */   /* the raw edges and the last latched word, for the log */

static PIO const pio = pio0;
static uint sm;

static void __not_in_flash_func(put)(uint32_t e)
{
	uint32_t t = ev_tail;
	if (t - ev_head >= QSIZE) {
		lost++;
		return;
	}
	ev[t % QSIZE] = e;
	__dmb();
	ev_tail = t + 1;
}

/* Core 1: the bus, nothing else */
static void __not_in_flash_func(watch)(void)
{
	const uint32_t rclk = 1u << PIN_RCLK, cs = 1u << PIN_CS;
	uint32_t prev = gpio_get_all(), latched = 0;
	bool res = false;   /* RES# low seen: the reset is queued once */

	for (;;) {
		uint32_t g = gpio_get_all();
		if ((g & rclk) && !(prev & rclk)) {   /* the 595s latch */
			pio_sm_exec(pio, sm, pio_encode_push(false, false));
			while (pio_sm_is_rx_fifo_empty(pio, sm)) tight_loop_contents();
			latched = pio_sm_get(pio, sm) & 0xFFFF;
			last_word = latched;
			rclks++;
			if (!(latched & W_RES_N)) {
				if (!res) {
					put(RESET);
					resets++;
				}
				res = true;
			} else {
				res = false;
			}
		}
		uint32_t x = (g ^ prev) & FREE_PINS;
		while (x) {
			int b = __builtin_ctz(x);
			edges[b]++;
			x &= x - 1;
		}
		if (!(g & cs) && (prev & cs)) css++;
		if (!(g & cs) && (prev & cs) && (latched & W_RES_N)) {   /* a write */
			put(latched);
			words++;
		}
		prev = g;
	}
}

int main(void)
{
	stdio_init_all();
	sid_bus_init();   /* PHI2 and the SIDKick's pins; all its registers 0 */

	for (uint b = 0; b < 32; b++)   /* the free pins as inputs, for the edge counts */
		if (FREE_PINS >> b & 1) {
			gpio_init(b);
			gpio_pull_down(b);
		}
	gpio_init(PIN_SCK);
	gpio_init(PIN_SER);
	gpio_init(PIN_RCLK);
	gpio_init(PIN_CS);
	gpio_pull_down(PIN_SCK);
	gpio_pull_down(PIN_SER);
	gpio_pull_up(PIN_RCLK);   /* the controller holds RCLK high between words */
	gpio_pull_up(PIN_CS);
	sm = (uint)pio_claim_unused_sm(pio, true);
	sr595_program_init(pio, sm, (uint)pio_add_program(pio, &sr595_program), PIN_SER);
	multicore_launch_core1(watch);

	uint32_t last = 0, sent = 0;
	for (;;) {
		while (ev_head != ev_tail) {
			uint32_t e = ev[ev_head % QSIZE];
			__dmb();
			ev_head++;
			if (e == RESET) {
				sid_bus_flush();   /* every register 0, out of the DAC mode */
				continue;
			}
			uint8_t reg = (uint8_t)((e >> 8) & 0x1F), val = (uint8_t)e;
			if (e & W_CMD) reg |= SID_BUS_CMD;   /* a SIDKick command ($1D-$1F) */
			sid_bus_queue(time_us_32(), reg, val);   /* at once; sid_bus.c drops $19+ without the mark */
			sent++;
		}
		uint32_t now = to_ms_since_boot(get_absolute_time());
		if (now - last >= 5000) {
			struct sid_bus_stats st;
			sid_bus_get_stats(&st, true);
			printf("sid-bridge: %lu words, %lu resets, %lu lost (queue full); SIDKick: %lu writes, %lu dropped;"
			       " bus: %lu RCLK, %lu CS#, last %04lx\n",
			       (unsigned long)words, (unsigned long)resets, (unsigned long)lost, (unsigned long)st.writes,
			       (unsigned long)st.dropped, (unsigned long)rclks, (unsigned long)css, (unsigned long)last_word);
			printf("  edges:");
			for (int b = 0; b < 32; b++)
				if (FREE_PINS >> b & 1) printf(" GP%d %lu", b, (unsigned long)edges[b]);
			printf("\n");
			last = now;
		}
	}
}
