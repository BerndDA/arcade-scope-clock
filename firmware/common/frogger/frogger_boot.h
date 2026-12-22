/*
 * FROGGER from a disk image: our own C64 emulator (C64_GAME_BOOT) with the C64's two ROMs is switched on, loads the
 * game, and gives the state where a game begins, for frogger_game_start(). On the Mac (make frogger in
 * firmware/controller); the clock gets the state. The game is compiled BASIC, so it calls the ROMs' routines: they
 * go along in the state.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "c64.h"

/* The state, the 64 KB of RAM, BASIC's and the KERNAL's ROM */
#define FROGGER_STATE_SIZE (sizeof(struct c64_state) + 65536 + C64_ROMS_SIZE)

enum frogger_boot_result {
	FROGGER_OK = 0,
	FROGGER_NO_ROMS,     /* the ROMs don't start a C64 */
	FROGGER_NO_IMAGE,    /* not a D64 */
	FROGGER_NO_GAME,     /* none of its programs got to Frogger's playfield */
};

/* roms: BASIC's 8 KB, then the KERNAL's. state: FROGGER_STATE_SIZE bytes. Uses the C64 emulator; its sid_out()
   gets the sound of it all */
enum frogger_boot_result frogger_boot(const uint8_t *d64, size_t len, const uint8_t *roms, uint8_t *state);
