/*
 * BOULDER DASH from a disk image: our own C64 emulator (C64_GAME_BOOT) with the C64's two ROMs is switched on, loads
 * the game, and gives the state at its title, for boulder_game_start(). On the Mac (make boulder in
 * firmware/controller); the clock gets the state. Only the way there needs the ROMs, so they don't go along.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "c64.h"

#define BOULDER_STATE_SIZE (sizeof(struct c64_state) + 65536)

enum boulder_boot_result {
	BOULDER_OK = 0,
	BOULDER_NO_ROMS,     /* the ROMs don't start a C64 */
	BOULDER_NO_IMAGE,    /* not a D64 */
	BOULDER_NO_GAME,     /* none of its programs got to Boulder Dash's title */
};

/* roms: BASIC's 8 KB, then the KERNAL's. state: BOULDER_STATE_SIZE bytes. Uses the C64 emulator; its sid_out()
   gets the sound of it all */
enum boulder_boot_result boulder_boot(const uint8_t *d64, size_t len, const uint8_t *roms, uint8_t *state);
