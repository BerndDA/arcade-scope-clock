/*
 * The SID test, see sidtest.h. A list of steps, each at its time after the
 * start; the frame loop sends a step's writes when its time comes and names
 * it on the console. The frequencies are for the PHI2 we generate.
 */
#include "sidtest.h"

#include <stdio.h>

#include "c64.h"
#include "digi_play.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include "sid_bus.h"
#include "sound.h"
#include "viewer.h"

#define V1 0x00   /* the voices' first registers */
#define V2 0x07
#define V3 0x0E

enum { NOTE, OFF, VOL, END };

struct step {
	uint16_t at_ms;
	uint8_t kind, voice, wave;
	uint16_t freq;   /* NOTE: the register value; VOL: the volume */
	const char *say;
};

/* 440 Hz at our PHI2 (7382 at 1 MHz, 7480 at the SIDKick's 986.8 kHz) */
#define A4 ((uint16_t)((440ull * 16777216u + C64_OUT_CLOCK_HZ / 2) / C64_OUT_CLOCK_HZ))
#define TRI 0x10
#define SAW 0x20

static const struct step steps[] = {
	{0, VOL, 0, 0, 15, "sidtest 1/3 voices, 440 Hz each (address lines)"},
	{100, NOTE, V1, TRI, A4, "  voice 1 ($D400-$D406)"},
	{900, OFF, V1, TRI, 0, NULL},
	{1100, NOTE, V2, TRI, A4, "  voice 2 ($D407-$D40D)"},
	{1900, OFF, V2, TRI, 0, NULL},
	{2100, NOTE, V3, TRI, A4, "  voice 3 ($D40E-$D414)"},
	{2900, OFF, V3, TRI, 0, NULL},
	{3400, NOTE, V1, SAW, 0x0100, "sidtest 2/3 data bits, sawtooth, one octave up each step\n  D0   15 Hz (a buzz)"},
	{4000, OFF, V1, SAW, 0, NULL},
	{4150, NOTE, V1, SAW, 0x0200, "  D1   30 Hz"},
	{4750, OFF, V1, SAW, 0, NULL},
	{4900, NOTE, V1, SAW, 0x0400, "  D2   60 Hz"},
	{5500, OFF, V1, SAW, 0, NULL},
	{5650, NOTE, V1, SAW, 0x0800, "  D3  120 Hz"},
	{6250, OFF, V1, SAW, 0, NULL},
	{6400, NOTE, V1, SAW, 0x1000, "  D4  240 Hz"},
	{7000, OFF, V1, SAW, 0, NULL},
	{7150, NOTE, V1, SAW, 0x2000, "  D5  480 Hz"},
	{7750, OFF, V1, SAW, 0, NULL},
	{7900, NOTE, V1, SAW, 0x4000, "  D6  960 Hz"},
	{8500, OFF, V1, SAW, 0, NULL},
	{8650, NOTE, V1, SAW, 0x8000, "  D7 1930 Hz"},
	{9250, OFF, V1, SAW, 0, NULL},
	{9750, NOTE, V1, TRI, A4, "sidtest 3/3 volume 15 down to 0, a 440 Hz triangle ($D418: D0-D3)"},
	{10000, VOL, 0, 0, 14, NULL}, {10250, VOL, 0, 0, 13, NULL}, {10500, VOL, 0, 0, 12, NULL},
	{10750, VOL, 0, 0, 11, NULL}, {11000, VOL, 0, 0, 10, NULL}, {11250, VOL, 0, 0, 9, NULL},
	{11500, VOL, 0, 0, 8, NULL}, {11750, VOL, 0, 0, 7, NULL}, {12000, VOL, 0, 0, 6, NULL},
	{12250, VOL, 0, 0, 5, NULL}, {12500, VOL, 0, 0, 4, NULL}, {12750, VOL, 0, 0, 3, NULL},
	{13000, VOL, 0, 0, 2, NULL}, {13250, VOL, 0, 0, 1, NULL}, {13500, VOL, 0, 0, 0, NULL},
	{13750, OFF, V1, TRI, 0, NULL},
	{14000, END, 0, 0, 0,
	 "sidtest: done. Nothing at all: power, PHI2, CS#, R/W or D0 (gate).\n"
	 "  Only 2/3 silent: D5 (sawtooth). Only 1/3 and 3/3 silent: D4 (triangle).\n"
	 "  A silent or wrong step in 2/3: that data bit. A missing voice in 1/3: an address line."},
};
#define NSTEPS (sizeof steps / sizeof steps[0])

static bool on;
static uint32_t t0;
static unsigned next;

bool sidtest_running(void) { return on; }

static void write(uint8_t reg, uint8_t val)
{
	uint32_t now = time_us_32();

	sid_bus_queue(now, reg, val);
	viewer_sid(now, reg, val, C64_OUT_CLOCK_HZ);
}

void sidtest_stop(void)
{
	if (!on) return;
	on = false;
	sid_bus_flush();   /* every register 0 */
	viewer_sid_reset();
	sound_resume();
}

void sidtest_command(void)
{
	if (on) {
		sidtest_stop();
		printf("sidtest: stopped\n");
		return;
	}
	digi_stop();
	sound_pause();
	sid_bus_flush();
	viewer_sid_reset();
	for (uint8_t v = V1; v <= V3; v += 7) {
		write(v + 5, 0x00);   /* attack, decay: 2 ms */
		write(v + 6, 0xF0);   /* sustain full, release 6 ms */
	}
	t0 = time_us_32();
	next = 0;
	on = true;
}

void sidtest_update(void)
{
	if (!on) return;
	uint32_t ms = (time_us_32() - t0) / 1000u;

	while (on && next < NSTEPS && steps[next].at_ms <= ms) {
		const struct step *s = &steps[next++];
		if (s->say) printf("%s\n", s->say);
		switch (s->kind) {
		case NOTE:
			write(s->voice, (uint8_t)s->freq);
			write(s->voice + 1, (uint8_t)(s->freq >> 8));
			write(s->voice + 4, s->wave | 1);   /* gate on */
			break;
		case OFF:
			write(s->voice + 4, s->wave);        /* gate off: release */
			break;
		case VOL:
			write(0x18, (uint8_t)s->freq);
			break;
		default:
			sidtest_stop();
		}
	}
}

void sidline_command(unsigned baud)
{
#ifdef SID_BUS_PARALLEL
	(void)baud;
	printf("sidline: GP1 is a data line here\n");
#else
	uint32_t edges = 0, bytes = 0, wrong = 0, broken = 0, overrun = 0;
	bool was = gpio_get(SID_BUS_BACK);
	int last = -1;

	const uint32_t a = time_us_32();
	while (time_us_32() - a < 100000) {
		const bool is = gpio_get(SID_BUS_BACK);
		edges += is != was;
		was = is;
	}
	const unsigned real = uart_init(uart0, baud ? baud : 1000000);
	gpio_set_function(SID_BUS_BACK, GPIO_FUNC_UART);
	gpio_pull_up(SID_BUS_BACK);
	const uint32_t b = time_us_32();
	while (time_us_32() - b < 1000000) {
		if (!uart_is_readable(uart0)) continue;
		const uint32_t dr = uart_get_hw(uart0)->dr;
		if (dr & UART_UARTDR_OE_BITS) { overrun++; last = -1; }   /* bytes are missing before the next */
		if (dr & (UART_UARTDR_FE_BITS | UART_UARTDR_BE_BITS)) { broken++; last = -1; continue; }
		const int c = (int)(dr & 0xFF);
		if (last >= 0 && c != ((last + 1) & 0xFF)) wrong++;
		last = c;
		bytes++;
	}
	uart_init(uart0, SBACK_BAUD);           /* as sid_bus.c has it */
	printf("sidline: at first %lu changes in 0.1 s, then %s; at %u baud %lu bytes in 1 s, %lu out of order, %lu broken, %lu times too fast for us\n",
	       (unsigned long)edges, was ? "high" : "low", real, (unsigned long)bytes, (unsigned long)wrong, (unsigned long)broken, (unsigned long)overrun);
#endif
}
