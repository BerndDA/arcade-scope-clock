/*
 * GIANA SISTERS from a disk image: our own C64 emulator (C64_GAME_BOOT) loads the game, takes the state at its
 * title for giana_game_start(), and runs on to stage 1, to see that it does. On the Mac (make giana in
 * firmware/controller) and in the simulator; the clock gets the state.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "c64.h"

#define GIANA_STATE_SIZE (sizeof(struct c64_state) + 65536)

enum giana_boot_result {
	GIANA_OK = 0,
	GIANA_NO_IMAGE,    /* not a D64 */
	GIANA_NO_PROGRAM,  /* no program on it that BASIC's RUN could start */
	GIANA_NO_STAGE,    /* a program ran, but stage 1 didn't come: another game, or one that loads more from the disk */
};

/* state: GIANA_STATE_SIZE bytes. Uses the C64 emulator; its sid_out() gets the sound of it all */
enum giana_boot_result giana_boot(const uint8_t *d64, size_t len, uint8_t *state);
