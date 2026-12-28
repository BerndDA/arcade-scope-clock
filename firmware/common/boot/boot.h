/*
 * Which program runs next: a note to the boot loader (firmware/boot) in a register that a restart keeps and a power
 * cut clears. Without a note the clock starts, or Doom while that is in the flash. The note counts once.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "programs.h"

#include "hardware/flash.h"
#include "hardware/regs/addressmap.h"
#include "hardware/structs/powman.h"
#include "hardware/watchdog.h"

#define BOOT_NOTE  powman_hw->scratch[7]
#define BOOT_TOOK  powman_hw->scratch[6]     /* us from the loader's start to the program's */
#define BOOT_FAILED powman_hw->scratch[5]    /* the loader could not fetch it, the program that asked starts again: enum boot_failed */
#define BOOT_LATE powman_hw->scratch[4]      /* its picture: refills of the beam that came late, and in the upper half the longest, us */
#define BOOT_FROM powman_hw->scratch[3]      /* the gamepad's IPv4 address while it serves its files (common/pad): the loader asks it first; 0: only the server */
#define BOOT_MAGIC 0xB0075C00u              /* the low byte: the program */

enum boot_failed { BOOT_OK, BOOT_NO_WIFI, BOOT_NO_SERVER, BOOT_NO_FILE, BOOT_TOO_LARGE };

/* As in firmware/boot/partitions.json */
#define BOOT_RECORD_AT 0x017000u            /* the loader's own: what lies in the flash, firmware/boot/src/main.c */
#define BOOT_CLOCK_AT  0x051000u
#define BOOT_KART_AT   0x200000u            /* Mario Kart, F-Zero, Super Mario World, Wolfenstein or Jack in the Dark, one at a time */
#define BOOT_DOOM_AT   0x051000u            /* over the clock and Kart, from the server */
#define BOOT_KART_END  0x3F8000u            /* also Doom's; then 16 KB free, the settings: outside the partitions */

static inline void boot_note(unsigned which) { BOOT_NOTE = BOOT_MAGIC | which; }
/* Restart into it */
static inline void boot_into(unsigned which)
{
	boot_note(which);
	watchdog_reboot(0, 0, 0);
	for (;;) __asm volatile("nop");
}
/* Is there a program? Its stack pointer and entry, or an erased flash */
static inline bool boot_has(uint32_t at)
{
	const uint32_t *v = (const uint32_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + at);
	return v[0] >> 20 == 0x200 && v[1] >> 24 == 0x10;
}
/* Which game is in Kart's place, by its cartridge's title: all these programs have the ROM 1 MB behind their start,
 * Wolfenstein and Jack in the Dark their data (engine/data.h there).
 * BOOT_NONE while one is being loaded, too: its start comes last (firmware/boot/src/load.c) */
static inline unsigned boot_game(void)
{
	const char *rom = (const char *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + BOOT_KART_AT + 0x100000u);
	if (!boot_has(BOOT_KART_AT)) return BOOT_NONE;
	return !memcmp(rom + 0xFFC0, "SUPER MARIO KART ", 17) ? BOOT_KART : !memcmp(rom + 0x7FC0, "F-ZERO  ", 8) ? BOOT_FZERO
		: !memcmp(rom + 0x7FC0, "SUPER MARIOWORLD ", 17) ? BOOT_MWORLD : !memcmp(rom, "WFL1", 4) ? BOOT_WOLF : !memcmp(rom, "JCK1", 4) ? BOOT_JACK : BOOT_NONE;
}
