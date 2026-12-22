/*
 * THRUST from a disk image, as ../boulder/boulder_boot.h: our own C64 emulator with the C64's two ROMs is switched
 * on, loads the game, and gives the state at its title, for thrust_game_start(). On the Mac (make thrust in
 * firmware/controller); the clock gets the state. Only the way there needs the ROMs, so they don't go along.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "c64.h"

#define THRUST_STATE_SIZE (sizeof(struct c64_state) + 65536)

enum thrust_boot_result {
	THRUST_OK = 0,
	THRUST_NO_ROMS,      /* the ROMs don't start a C64 */
	THRUST_NO_IMAGE,     /* not a D64 */
	THRUST_NO_GAME,      /* none of its programs got to Thrust's title */
};

/* roms: BASIC's 8 KB, then the KERNAL's. state: THRUST_STATE_SIZE bytes. Uses the C64 emulator; its sid_out()
   gets the sound of it all */
enum thrust_boot_result thrust_boot(const uint8_t *d64, size_t len, const uint8_t *roms, uint8_t *state);
