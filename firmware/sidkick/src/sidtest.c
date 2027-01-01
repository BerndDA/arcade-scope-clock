/*
 * Is the SIDKick fast enough for the SID beside everything of ours (#33)? From its RAM, nothing is written to its flash:
 * switched off and on it is what it was. tools/sidtest.py talks to it over USB, a letter and its numbers, a line back:
 *   r MODEL STEP PARTS N, then N writes   a piece of a tune as fast as it can: us, the longest 10 ms, the samples' sums
 *   f 0|2-8   the combined waveforms' tables from the RAM, or from the flash at clk_sys / that (they lie in its own firmware 0.31)
 *   c MHZ     the clock: 150, 200, 250, 300 (with more voltage, as its own firmware has it at 300)
 *   l MODEL STEP   live: the clock's writes, to be heard; MODEL 2: off
 *   s         how that goes, since the last s
 *   b         the boot mode, for picotool; ? who it is
 */
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/structs/qmi.h"
#include "hardware/sync.h"
#include "hardware/vreg.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"

#include "bus.h"
#include "dac.h"
#include "sidbench.h"
#include "sidchip.h"

static volatile int model = 2, step = 4, was_model = 2;

/* ---- the tables: wave.cc asks here (CMakeLists.txt) */
static const uint8_t *tables[3];        /* of five, 4 KB each: 6581, 8580, low frequencies; 0: in the RAM */
extern const uint8_t *sid_tables_ram(void);
const uint8_t *__not_in_flash_func(sid_table)(const uint8_t *ram, int which, int shape) { return tables[which] ? tables[which] + 4096 * shape : ram; }

static void __no_inline_not_in_flash_func(flash_mode)(uint8_t div)
{
	const uint32_t was = save_and_disable_interrupts();
	rom_connect_internal_flash();
	rom_flash_exit_xip();
	rom_flash_select_xip_read_mode(BOOTROM_XIP_MODE_EBH_QUAD, div);
	rom_flash_flush_cache();
	restore_interrupts(was);
}
static void silent(void) { model = 2; while (was_model != 2) tight_loop_contents(); }
static void from_flash(int div)
{
	static const uint32_t there[3] = { 0x10040000, 0x1005e000, 0x10045000 };
	const int was = model;
	if (div && (div < 2 || div > 8 || clock_get_hz(clk_sys) / (uint32_t)div > 80000000)) { printf("f too fast for it\n"); return; }
	silent();
	memset(tables, 0, sizeof tables);
	if (div) {
		flash_mode((uint8_t)div);
		for (int i = 0; i < 3; i++) if (memcmp((const void *)there[i], sid_tables_ram() + 20480 * i, 20480)) { printf("f the tables aren't at %08x\n", (unsigned)there[i]); model = was; return; }
		for (int i = 0; i < 3; i++) tables[i] = (const uint8_t *)there[i];
		rom_flash_flush_cache();
		uint32_t x = 0;
		const uint32_t b = time_us_32();
		for (uint32_t i = 0; i < 61440; i += 8) x += *(const volatile uint32_t *)(0x10040000 + i);
		printf("f flash, clk_sys / %d: 60 KB in %u us (%u)\n", div, (unsigned)(time_us_32() - b), (unsigned)x);
	} else printf("f RAM\n");
	model = was;
}

/* ---- live, on core 1 */
#define LAG 400         /* us behind the writes */
static volatile uint32_t steps, busy, late, behind, loudest;
static uint32_t hz256;  /* samples a second * 256, as the divider makes them */

static void __not_in_flash_func(live)(void)
{
	struct bus_write w;
	for (;;) {
		while (model == 2) { was_model = 2; while (bus_take(&w)) { } }
		was_model = model;
		sidchip_start(model == 1);
		bool have = false;
		const uint32_t start = time_us_32() - LAG;
		uint32_t at = start, n = 0, to = start, from = dac_played() + 60;
		uint64_t due = 0;
		const uint64_t each = (1000000ull << 40) / hz256;        /* us << 32 */
		while (model == was_model) {
			due += each;
			to = start + (uint32_t)(due >> 32);
			while ((int32_t)(time_us_32() - LAG - to) < 0) { }
			const uint32_t a = time_us_32();
			while (at != to) {
				while (have || bus_take(&w)) {
					have = true;
					if ((int32_t)(w.us - at) > 0) break;
					if (w.adr <= 0x18) sidchip_write(w.adr, w.val);
					have = false;
				}
				uint32_t t = at + (uint32_t)step;
				if ((int32_t)(t - to) > 0) t = to;
				if (have && (int32_t)(t - w.us) > 0) t = w.us;
				sidchip_run((int)(t - at));
				at = t;
				steps++;
			}
			const int32_t s = sidchip_sample() * 196 / 210, m = s < 0 ? -s : s;
			if ((uint32_t)m > loudest) loudest = (uint32_t)m;
			if ((int32_t)(from + n - dac_played()) <= 0) { late++; from = dac_played() + 60 - n; }
			dac_put(from + n++, (int16_t)s, (int16_t)s);
			const uint32_t b = time_us_32(), lag = b - LAG - to;
			busy += b - a;
			if (lag > behind) behind = lag;
		}
		for (uint32_t i = 0; i < DAC_RING; i++) dac_put(i, 0, 0);
	}
}
static void rate(void)
{
	const uint32_t clk = clock_get_hz(clk_sys), div = (uint32_t)(((uint64_t)clk * 256 + 44100 * 32) / (44100 * 64));
	hz256 = (uint32_t)((uint64_t)clk * 1024 / div);
	dac_rate(44100, 0);
}

static void stats(void)
{
	static uint32_t from, b0, s0, w0;
	const uint32_t now = time_us_32(), t = now - from, b = busy - b0, n = steps - s0;
	const struct bus_stats u = bus_stats();
	printf("s model %d, steps of %d, %u MHz | %u writes, lost %u, FIFO full %u | core 1 busy %u.%u %%, %u cycles of its own a step, late %u, behind %u us at most | loudest %u\n",
		model, step, (unsigned)(clock_get_hz(clk_sys) / 1000000), (unsigned)(u.writes - w0), (unsigned)u.lost, (unsigned)u.late,
		(unsigned)((uint64_t)b * 1000 / t / 10), (unsigned)((uint64_t)b * 1000 / t % 10), (unsigned)(n ? (uint64_t)b * (clock_get_hz(clk_sys) / 1000000) / n : 0), (unsigned)late, (unsigned)behind, (unsigned)loudest);
	from = now; b0 += b; s0 += n; w0 = u.writes;
	behind = loudest = 0;
}

/* ---- the keys */
static int number(void)
{
	int c, v = 0;
	while ((c = getchar()) == ' ') { }
	for (; c >= '0' && c <= '9'; c = getchar()) v = v * 10 + c - '0';
	return v;
}

#define WRITES 30000
#define PARTS 1000
static struct sidbench_write writes[WRITES];
static int32_t sums[PARTS];
static void run(void)
{
	const int is8580 = number(), by = number(), parts = number(), n = number();
	if (by < 1 || by > 8 || parts < 1 || parts > PARTS || n < 0 || n > WRITES) { printf("r no\n"); return; }
	uint8_t *to = (uint8_t *)writes;
	for (int i = 0; i < n * 4; i++) {
		const int c = getchar_timeout_us(1000000);
		if (c < 0) { printf("r only %d bytes\n", i); return; }
		to[i] = (uint8_t)c;
	}
	const int was = model;
	silent();
	rom_flash_flush_cache();
	const uint32_t a = time_us_32(), most = sidbench(writes, n, parts, is8580, by, sums, time_us_32), us = time_us_32() - a;
	model = was;
	printf("r %u %u", (unsigned)us, (unsigned)most);
	for (int i = 0; i < parts; i++) printf(" %d", (int)sums[i]);
	printf("\n");
}

static void speed(int mhz)
{
	if (mhz != 150 && mhz != 200 && mhz != 250 && mhz != 300) { printf("c no\n"); return; }
	const int was = model;
	silent();
	memset(tables, 0, sizeof tables);       /* the flash's divider was for the clock before */
	const enum vreg_voltage volts = mhz > 200 ? VREG_VOLTAGE_1_30 : mhz > 150 ? VREG_VOLTAGE_1_20 : VREG_VOLTAGE_1_10;
	const bool up = volts > vreg_get_voltage();
	if (up) { vreg_set_voltage(volts); sleep_ms(5); }
	set_sys_clock_khz((uint32_t)mhz * 1000, true);
	if (!up) { sleep_ms(1); vreg_set_voltage(volts); }
	bus_clock();
	rate();
	model = was;
	printf("c %u MHz, tables from the RAM\n", (unsigned)(clock_get_hz(clk_sys) / 1000000));
}

int main(void)
{
	for (uint p = 0; p < 30; p++) { gpio_init(p); gpio_disable_pulls(p); }
	stdio_init_all();
	bus_start();
	dac_start();
	rate();
	multicore_launch_core1(live);
	for (;;) {
		const int c = getchar_timeout_us(1000);
		if (c == 'r') run();
		if (c == 'f') from_flash(number());
		if (c == 'c') speed(number());
		if (c == 'l') { const int m = number(), by = number(); silent(); step = by < 1 || by > 8 ? 4 : by; model = m > 2 ? 2 : m; printf("l %d %d\n", model, step); }
		if (c == 's') stats();
		if (c == 'b') reset_usb_boot(0, 0);
		if (c == '?') {
			char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
			pico_get_unique_board_id_string(id, sizeof id);
			printf("? SIDKick sidtest %s, %u MHz, from the RAM\n", id, (unsigned)(clock_get_hz(clk_sys) / 1000000));
		}
	}
}
