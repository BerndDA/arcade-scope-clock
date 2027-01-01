/*
 * Which program runs next: a note to the boot loader (firmware/boot) in registers that a restart keeps and a power
 * cut clears, with its name (programs.h). Without a note the clock starts, or Doom while that is in the flash. The note
 * counts once.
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
#define BOOT_CALLED(i) powman_hw->scratch[1 + (i)]   /* two: the noted program's name */
#define BOOT_VOLUME powman_hw->scratch[0]    /* how loud the clock was, for a game: boot_volume */
#define BOOT_MAGIC 0xB0075C00u              /* the low byte: BOOT_CLOCK, BOOT_GAME, ... */

enum boot_failed { BOOT_OK, BOOT_NO_WIFI, BOOT_NO_SERVER, BOOT_NO_FILE, BOOT_TOO_LARGE };

/* As in firmware/boot/partitions.json */
#define BOOT_RECORD_AT 0x017000u            /* the loader's own: what lies in the flash, firmware/boot/src/main.c */
#define BOOT_CLOCK_AT  0x051000u
#define BOOT_KART_AT   0x200000u            /* the games' place, Mario Kart's at first: one at a time */
#define BOOT_KART_END  0x3F8000u            /* what is too large for that (Doom) goes from the clock to here; then 16 KB free, the settings: outside the partitions */

/* BOOT_CLOCK, or BOOT_GAME: the one that lies there */
static inline void boot_note(unsigned which)
{
	BOOT_CALLED(0) = BOOT_CALLED(1) = 0;
	BOOT_NOTE = BOOT_MAGIC | which;
}
static inline void __attribute__((noreturn)) boot_again(void)
{
	watchdog_reboot(0, 0, 0);
	for (;;) __asm volatile("nop");
}
/* The clock's volume (sid_bus.h), for the games: from the clock's first start on until a power cut; else the loudest */
#define BOOT_LOUD 0x564F4C00u
static inline void boot_set_volume(int v) { BOOT_VOLUME = BOOT_LOUD | (uint32_t)v; }
static inline int boot_volume(int loudest)
{
	const uint32_t v = BOOT_VOLUME;
	return (v & ~0xFFu) == BOOT_LOUD && (int)(v & 0xFF) < loudest ? (int)(v & 0xFF) : loudest;
}
/* Restart into it */
static inline void boot_into(unsigned which)
{
	boot_note(which);
	boot_again();
}
static inline void boot_into_name(const char *name)
{
	uint32_t w[2] = {0, 0};
	for (int i = 0; i < 8 && name[i]; i++) w[i / 4] |= (uint32_t)(uint8_t)name[i] << i % 4 * 8;
	boot_note(BOOT_GAME);
	BOOT_CALLED(0) = w[0];
	BOOT_CALLED(1) = w[1];
	boot_again();
}
/* Is there a program? Its stack pointer and entry, or an erased flash */
static inline bool boot_has(uint32_t at)
{
	const uint32_t *v = (const uint32_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + at);
	return v[0] >> 20 == 0x200 && v[1] >> 24 == 0x10;
}
/* Which game is in Kart's place. False while one is being loaded, too: its start comes last (firmware/boot/src/load.c) */
static inline bool boot_game(char name[BOOT_NAME])
{
	name[0] = 0;
	if (boot_has(BOOT_KART_AT)) program_name((const uint8_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + BOOT_KART_AT), BOOT_KART_END - BOOT_KART_AT, name);
	return name[0];
}
