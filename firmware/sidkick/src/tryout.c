/*
 * A first look at the SIDKick pico, from its RAM: nothing is written to its flash, switched off and on it is what it
 * was. Over USB, a letter each:
 *   p  the pins: which are high, low, moving, and how fast PHI2 is
 *   d  which pins are driven from outside, and how fast. We drive none before the first w or t
 *   w  the bus: what the clock wrote since the last w
 *   t  a tone: a second on the left, one on the right, one on both
 *   s  the sound chip's speed, and whether it calculates right
 *   a  A8/IO, the way back to the clock: 3 s of bytes that count up, 1 Mbaud (the clock: @sidline); A: 3 Mbaud
 *   5  A5/A6: 3 s of 1 kHz, to see which of the two the wire is on
 *   b  the boot mode, for picotool
 */
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/structs/sio.h"
#include "hardware/uart.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"

#include "bench.h"
#include "back.h"
#include "bus.h"
#include "dac.h"
#include "pins.h"

static struct schip chip;
static uint8_t ram[0x10000];

static struct { uint32_t n[32]; struct bus_write last[24]; uint32_t all, shortest, before; } seen;
static void listen(void)
{
	struct bus_write w;
	while (bus_take(&w)) {
		if (seen.all && w.us - seen.before < seen.shortest) seen.shortest = w.us - seen.before;
		seen.before = w.us;
		seen.n[w.adr]++;
		seen.last[seen.all++ % 24] = w;
	}
}

static void pins(void)
{
	uint32_t ones = 0, zeros = 0, rises = 0, was = sio_hw->gpio_in;
	const uint32_t from = time_us_32(), all = (1u << 30) - 1;
	while (time_us_32() - from < 100000) {
		for (int i = 0; i < 100; i++) {
			const uint32_t in = sio_hw->gpio_in;
			ones |= in; zeros |= ~in;
			rises += (in & ~was) >> PIN_PHI2 & 1;
			was = in;
		}
	}
	printf("pins: high %08x, low %08x, moving %08x; PHI2 %u rises in 0.1 s\n", (unsigned)(ones & ~zeros & all), (unsigned)(zeros & ~ones & all), (unsigned)(ones & zeros & all), (unsigned)rises);
}

static uint32_t rises(uint p)
{
	uint32_t n = 0, was = 1;
	const uint32_t from = time_us_32();
	while (time_us_32() - from < 1000) for (int i = 0; i < 50; i++) { const uint32_t in = sio_hw->gpio_in >> p & 1; n += in & ~was; was = in; }
	return n;
}
/* Everything an input; what floats follows our pulls */
static void survey(void)
{
	printf("driven from outside:");
	for (uint p = 0; p < 30; p++) {
		gpio_set_pulls(p, true, false);
		sleep_us(300);
		const uint32_t up = rises(p), high = gpio_get(p);
		gpio_set_pulls(p, false, true);
		sleep_us(300);
		const uint32_t down = rises(p), low = gpio_get(p);
		gpio_disable_pulls(p);
		if (up > 3 || down > 3) printf(" %u:%u/%u kHz", p, (unsigned)up, (unsigned)down);
		else printf(" %u:%s", p, high == low ? high ? "HIGH" : "LOW" : high ? "-" : "?");
	}
	printf("\n");
}

static void bus(void)
{
	const struct bus_stats s = bus_stats();
	printf("bus: %u writes since start, %u reads, %u lost, FIFO full %u; since the last look %u, the closest two %u us apart\n",
		(unsigned)s.writes, (unsigned)s.reads, (unsigned)s.lost, (unsigned)s.late, (unsigned)seen.all, (unsigned)seen.shortest);
	for (int i = 0; i < 32; i++) if (seen.n[i]) printf(" %02x:%u", i, (unsigned)seen.n[i]);
	printf("\n");
	const uint32_t n = seen.all < 24 ? seen.all : 24;
	for (uint32_t i = seen.all - n; i != seen.all; i++) printf(" %u %02x=%02x\n", (unsigned)seen.last[i % 24].us, seen.last[i % 24].adr, seen.last[i % 24].val);
	memset(&seen, 0, sizeof seen);
	seen.shortest = UINT32_MAX;
}

/* 500 Hz, -12 dB, its ends soft */
static void tone(void)
{
	static const int16_t quarter[17] = { 0, 98, 195, 290, 383, 471, 556, 634, 707, 773, 831, 882, 924, 957, 981, 995, 1000 };
	uint32_t at = dac_played() + 200;
	for (uint32_t i = 0; i < 96000; i++, at++) {
		while ((int32_t)(at - dac_played()) > 600) listen();
		const uint32_t part = i / 32000, k = i % 32000, p = i % 64, q = p % 32;
		const uint32_t edge = k < 32000 - k ? k : 32000 - k, soft = edge < 640 ? edge : 640;
		const int32_t s = (p < 32 ? 1 : -1) * quarter[q <= 16 ? q : 32 - q] * 8 * (int32_t)soft / 640;
		dac_put(at, part != 1 ? (int16_t)s : 0, part != 0 ? (int16_t)s : 0);
	}
	const uint32_t end = at;
	for (uint32_t i = 0; i < DAC_RING - 700; i++) dac_put(end + i, 0, 0);
	while ((int32_t)(end + 100 - dac_played()) > 0) listen();
	for (uint32_t i = 0; i < DAC_RING; i++) dac_put(i, 0, 0);
	printf("tone: done\n");
}

static void speed(void)
{
	bench_start(&chip, ram);
	uint32_t sum = 2166136261u, most = 0;
	const uint32_t a = time_us_32();
	for (int i = 0; i < 1000; i++) {
		const uint32_t b = time_us_32();
		sum = bench_run(&chip, sum, 32);
		const uint32_t took = time_us_32() - b;
		if (took > most) most = took;
	}
	const uint32_t us = time_us_32() - a;
	listen();
	printf("speed: a second of sound in %u us, 1 ms of it at most in %u us; checksum %08x\n", (unsigned)us, (unsigned)most, (unsigned)sum);
}

static void back(uint pin, uint baud)
{
	uint32_t sent = 0;
	const uint32_t from = time_us_32();

	gpio_pull_up(pin);
	sleep_us(100);
	const bool high = gpio_get(pin);
	if (!back_phi2()) { printf("back: no PHI2, the clock is off: nothing sent\n"); gpio_disable_pulls(pin); return; }
	if (baud) {
		baud = uart_init(uart1, baud);
		gpio_set_function(pin, GPIO_FUNC_UART);
	} else {
		gpio_put(pin, 1);
		gpio_set_dir(pin, GPIO_OUT);
	}
	bool there = true;
	while (time_us_32() - from < 3000000 && (there = back_phi2())) {
		if (baud) for (int i = 0; i < 16; i++) uart_putc_raw(uart1, (char)sent++);
		else { gpio_put(pin, sent++ & 1); sleep_us(500); }
	}
	gpio_init(pin);         /* an input again */
	if (baud) uart_deinit(uart1);
	gpio_disable_pulls(pin);
	printf("back: pin %u was %s; %u %s%s\n", pin, high ? "high" : "LOW", (unsigned)sent, baud ? "bytes sent" : "changes", there ? "" : "; PHI2 stopped");
}

int main(void)
{
	seen.shortest = UINT32_MAX;
	for (uint p = 0; p < 30; p++) { gpio_init(p); gpio_disable_pulls(p); }
	bool on_bus = false, on_dac = false;
	stdio_init_all();
	for (;;) {
		listen();
		const int c = getchar_timeout_us(0);
		if (c == 'p') pins();
		if (c == 'd') survey();
		if (c == 'w') { if (!on_bus) bus_start(); on_bus = true; bus(); }
		if (c == 't') { if (!on_dac) dac_start(); on_dac = true; tone(); }
		if (c == 's') speed();
		if (c == 'a') back(PIN_A8, 1000000);
		if (c == 'A') back(PIN_A8, 3000000);
		if (c == '5') back(PIN_A5, 0);
		if (c == 'b') reset_usb_boot(0, 0);
		if (c == '?') {
			char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
			pico_get_unique_board_id_string(id, sizeof id);
			printf("SIDKick tryout %s, %u MHz, from the RAM\n", id, (unsigned)(clock_get_hz(clk_sys) / 1000000));
		}
	}
}
