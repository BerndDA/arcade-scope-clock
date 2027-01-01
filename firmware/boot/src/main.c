/*
 * The boot loader: starts the clock or another program, as the last one noted, by its name (../common/boot/boot.h). The
 * boot ROM maps a partition to the start of the flash, so every program is linked to 0x10000000 as if it were alone.
 * Runs from RAM.
 *
 * The clock and a game lie side by side; what is too large for the game's place (Doom) takes the room of both. What isn't
 * there comes from the clock's server (load.c). The record says what is there: erased, the clock and a game as USB put
 * them; else its first page names what was begun, and its second page, written after the last check, says that it is
 * whole. So a power cut while loading goes on with it. A game in its place tells its name itself (boot_game()); another
 * one is loaded there when it is wanted, without the record: until it is whole there is none, and the clock starts.
 * Nothing that starts: the USB drive (BOOTSEL).
 */
#include "boot.h"
#include "load.h"
#include "show.h"

#include "hardware/gpio.h"
#include "hardware/timer.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"

#define PIN_BLANK 6              /* the beam: low is dark (controller/src/output/beam.h) */

static uint8_t __attribute__((aligned(4))) work[4096];
static const uint32_t *const record = (const uint32_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + BOOT_RECORD_AT);

static void start(uint32_t at, uint32_t end)
{
	BOOT_TOOK = time_us_32();
	if (boot_has(at)) rom_chain_image(work, sizeof work, XIP_BASE + at, end - at);   /* returns only if it fails */
}
static bool same(const char *a, const char *b) { return !strcmp(a, b); }

/* Of a number and two words of a name, in the note and in the record: "" if it doesn't say. Doom's had only the number once */
static void called(char name[BOOT_NAME], unsigned number, uint32_t a, uint32_t b)
{
	memcpy(name, &a, 4);
	memcpy(name + 4, &b, 4);
	name[8] = 0;
	if (number == BOOT_CLOCK) strcpy(name, "CLOCK");
	else if ((uint8_t)name[0] == 0xFF) name[0] = 0;
	if (!name[0] && number == BOOT_WHOLE) strcpy(name, "DOOM");
}

int main(void)
{
	const uint32_t note = BOOT_NOTE, a = BOOT_CALLED(0), b = BOOT_CALLED(1);
	char there[BOOT_NAME] = "", want[BOOT_NAME] = "", game[BOOT_NAME];
	bool whole = false;

	BOOT_NOTE = BOOT_CALLED(0) = BOOT_CALLED(1) = 0;
	if (record[0] >> 8 == BOOT_MAGIC >> 8) {
		called(want, record[0] & 255, record[1], record[2]);
		whole = record[64] == 0;
		if (whole) strcpy(there, want);         /* else it is begun, and goes on, whatever is noted */
	} else if (boot_has(BOOT_CLOCK_AT)) {           /* by its own name: the power may have gone just after the record of what lay over both was erased */
		program_name((const uint8_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + BOOT_CLOCK_AT), BOOT_KART_END - BOOT_CLOCK_AT, there);
		strcpy(want, there);
	}
	boot_game(game);
	if (there[0] && note >> 8 == BOOT_MAGIC >> 8 && (note & 255) <= BOOT_GAME) {
		called(want, note & 255, a, b);
		if (!want[0]) strcpy(want, game[0] ? game : "CLOCK");
	}
	if (!want[0]) rom_reset_usb_boot(0, 0);
	const bool both = same(there, "CLOCK");         /* the clock and a game's place, else one for all */
	if (same(there, want)) {
		start(BOOT_CLOCK_AT, both ? BOOT_KART_AT : BOOT_KART_END);
		rom_reset_usb_boot(0, 0);
	}
	if (both && same(game, want)) {                 /* (one that is there and doesn't start isn't loaded again and again) */
		start(BOOT_KART_AT, BOOT_KART_END);
		start(BOOT_CLOCK_AT, BOOT_KART_AT);
		rom_reset_usb_boot(0, 0);
	}
	gpio_init(PIN_BLANK);
	gpio_put(PIN_BLANK, 0);
	gpio_set_dir(PIN_BLANK, GPIO_OUT);
	const enum boot_failed why = load(there[0] && !both ? "CLOCK" : want, !there[0]);   /* from Doom to another: the clock comes first. Returns only before it erased anything, or done */
	show_end();
	BOOT_FAILED = why;
	if (why) boot_again();                  /* what is there; started anew: the radio off */
	boot_into_name(want);
}
