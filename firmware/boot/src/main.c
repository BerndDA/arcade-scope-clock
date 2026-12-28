/*
 * The boot loader: starts the clock, Kart, F-Zero, Super Mario World, Wolfenstein, Jack in the Dark or Doom, as the last program noted (../common/boot/boot.h). The boot ROM maps
 * a partition to the start of the flash, so every program is linked to 0x10000000 as if it were alone. Runs from RAM.
 *
 * The clock and Kart lie side by side; Doom takes the room of both. What isn't there comes from the clock's server
 * (load.c). The record says what is there: erased, the clock and Kart as USB put them; else its first page names what
 * was begun, and its second page, written after the last check, says that it is whole. So a power cut while loading
 * goes on with it. Kart's place has one of the four games (boot_game()); another one is loaded there when it is wanted,
 * without the record: until it is whole there is none, and the clock starts. Nothing that starts: the USB drive (BOOTSEL).
 */
#include "boot.h"
#include "load.h"
#include "show.h"

#include "hardware/gpio.h"
#include "hardware/timer.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"

#define NOTHING 0xFFu
#define PIN_BLANK 6              /* the beam: low is dark (controller/src/output/beam.h) */

static uint8_t __attribute__((aligned(4))) work[4096];
static const uint32_t *const record = (const uint32_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + BOOT_RECORD_AT);

static void start(uint32_t at, uint32_t end)
{
	BOOT_TOOK = time_us_32();
	if (boot_has(at)) rom_chain_image(work, sizeof work, XIP_BASE + at, end - at);   /* returns only if it fails */
}

/* The clock and Kart are one: BOOT_CLOCK */
static unsigned set_of(unsigned program) { return program == BOOT_DOOM ? BOOT_DOOM : BOOT_CLOCK; }

int main(void)
{
	const uint32_t note = BOOT_NOTE;
	const bool noted = note >> 8 == BOOT_MAGIC >> 8 && (note & 255) <= BOOT_JACK;
	unsigned there = NOTHING, begun = NOTHING;

	BOOT_NOTE = 0;
	if (record[0] >> 8 == BOOT_MAGIC >> 8) {
		if (record[64] == 0) there = record[0] & 255;
		else begun = record[0] & 255;
	} else if (boot_has(BOOT_CLOCK_AT)) there = BOOT_CLOCK;

	const unsigned want = begun != NOTHING ? (noted && set_of(note & 255) == begun ? note & 255 : begun) : noted ? note & 255 : there;
	if (want == NOTHING) rom_reset_usb_boot(0, 0);
	if (there == set_of(want)) {
		const bool game = want == BOOT_KART || want == BOOT_FZERO || want == BOOT_MWORLD || want == BOOT_WOLF || want == BOOT_JACK;
		if (game && boot_game() == want) start(BOOT_KART_AT, BOOT_KART_END);
		if (want == BOOT_DOOM) start(BOOT_DOOM_AT, BOOT_KART_END);
		if (!game || boot_game() == want) {     /* (a game that is there and doesn't start isn't loaded again and again) */
			start(BOOT_CLOCK_AT, BOOT_KART_AT);
			rom_reset_usb_boot(0, 0);
		}
	}
	gpio_init(PIN_BLANK);
	gpio_put(PIN_BLANK, 0);
	gpio_set_dir(PIN_BLANK, GPIO_OUT);
	const enum boot_failed why = load(there == set_of(want) ? want : set_of(want), there == NOTHING);   /* returns only before it erased anything, or done */
	show_end();
	BOOT_FAILED = why;
	boot_into(why ? there : want);          /* started anew: the radio off */
}
