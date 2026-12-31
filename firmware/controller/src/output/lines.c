/* See lines.h */
#include "lines.h"

#ifdef SID_KICK_SOCKET
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/structs/pads_bank0.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "beam.h"
#include "settings.h"
#include "sid_bus.h"

#define PIN_PHI2 20
/* GP2-GP8, GP16-GP19: the circle generator (beam.h); GP20-GP22, GP26-GP28: the SID board (sid_bus.c) */
#define LINES (0x7Fu << 2 | 0xFu << 16 | 0x7u << 20 | 0x7u << 26)
#define POLL_US 100000
#define SURE 3          /* so many looks in a row: its supply has settled */

static bool on = true, wifi_ok;
static unsigned seen;
static uint32_t looked;

/* The inputs off, too: an RP2350 (erratum E9) feeds a floating pin whose input is on */
static void pads(bool enable)
{
	for (uint p = 0; p < 30; p++)
		if (LINES >> p & 1)
			hw_write_masked(&pads_bank0_hw->io[p], enable ? PADS_BANK0_GPIO0_IE_BITS : PADS_BANK0_GPIO0_OD_BITS,
			                PADS_BANK0_GPIO0_IE_BITS | PADS_BANK0_GPIO0_OD_BITS);
}

/* GP1, its input on only for the look (E9 again) */
static bool high(void)
{
	gpio_set_input_enabled(SID_BUS_BACK, true);
	busy_wait_us(1);
	const bool is = gpio_get(SID_BUS_BACK);
	gpio_set_input_enabled(SID_BUS_BACK, false);
	return is;
}

/* The SIDKick's pull-up, 0.25 ms. Only while PHI2 stands: a low A8 is a second SID's select to it */
static bool pulled_up(void)
{
	gpio_init(SID_BUS_BACK);
	gpio_set_input_enabled(SID_BUS_BACK, false);
	gpio_pull_down(SID_BUS_BACK);
	busy_wait_us(200);
	gpio_disable_pulls(SID_BUS_BACK);
	busy_wait_us(50);
	return high();
}

/* The SNES' sound chip or the updater: 20 ms of PHI2, 1 MHz by hand; high against our pull-down, but for the bytes it sends */
static bool driven(void)
{
	const uint32_t half = clock_get_hz(clk_sys) / 2000000;
	const gpio_function_t was = gpio_get_function(PIN_PHI2);
	unsigned n = 0;

	gpio_pull_down(SID_BUS_BACK);
	gpio_init(PIN_PHI2);
	gpio_set_dir(PIN_PHI2, GPIO_OUT);
	for (int ms = 0; ms < 20; ms++) {
		for (int i = 0; i < 1000; i++) {
			gpio_put(PIN_PHI2, 1);
			busy_wait_at_least_cycles(half);
			gpio_put(PIN_PHI2, 0);
			busy_wait_at_least_cycles(half);
		}
		if (ms >= 10) n += high();
	}
	gpio_set_dir(PIN_PHI2, GPIO_IN);
	gpio_set_function(PIN_PHI2, was);
	if (!on) pads(false);           /* (that had switched its pad on) */
	return n >= 7;
}

static void back_wire(void)             /* as sid_bus_init has it, high before PHI2 runs */
{
	gpio_pull_up(SID_BUS_BACK);
	gpio_set_function(SID_BUS_BACK, GPIO_FUNC_UART);
	busy_wait_us(20);
}

static void lines_on(const char *why)
{
	if (on) return;
	back_wire();
	on = true;
	pads(true);
	beam_rest(false);
	sid_bus_mute(true);
	sid_bus_mute(settings.sound_off);       /* the SIDKick started anew, with what it missed */
	printf("lines: on, %s\n", why);
}

static bool vbus(void) { return !wifi_ok || cyw43_arch_gpio_get(CYW43_WL_GPIO_VBUS_PIN); }

void lines_look(void)
{
	on = pulled_up() || driven();
}

void lines_start(void)
{
	if (on) return;
	sid_bus_mute(true);
	beam_rest(true);
	pads(false);
	gpio_init(SID_BUS_BACK);
	gpio_set_input_enabled(SID_BUS_BACK, false);
}

void lines_usb(bool wifi)
{
	wifi_ok = wifi;
	if (on) return;
	if (!wifi) lines_on("no Wi-Fi chip to ask for USB");    /* rather tones than no clock */
	else if (!vbus()) lines_on("no USB, so the power board is on");
}

void lines_poll(void)
{
	static bool said;

	if (on || time_us_32() - looked < POLL_US) return;
	looked = time_us_32();
	if (!said) printf("lines: off, no power at the SIDKick: no picture on the scope and no sound until it has. @sidpower on: on all the same\n");
	said = true;
	if (!vbus()) { lines_on("no USB, so the power board is on"); return; }
	seen = pulled_up() ? seen + 1 : 0;
	if (seen >= SURE) lines_on("the SIDKick has power");
}

void lines_command(const char *s)
{
	if (!strcmp(s, "on")) {
		if (on) printf("lines: on already\n");
		lines_on("as you say");
		return;
	}
	if (on) {
		if (!sid_bus_up()) { printf("sidpower: the SIDKick is starting: again in a moment\n"); return; }
		sid_bus_mute(true);
		on = false;
		beam_rest(true);
		pads(false);
		seen = 0;
		gpio_init(SID_BUS_BACK);
		gpio_set_input_enabled(SID_BUS_BACK, false);
		sleep_ms(1000);                 /* what they had fed runs off */
	}
	const bool up = pulled_up(), says = !up && driven();
	printf("sidpower: %s\n", up ? "the SIDKick has power" : says ? "the SIDKick has power (by PHI2: the SNES' sound chip or the updater)" :
	       "no power at the SIDKick, or no wire to GP1: the lines stay off until it has (@sidpower on: on all the same)");
	if (up || says) lines_on("the SIDKick has power");
}
#endif
