/*
 * BUBBLE BOBBLE from a disk image: our own C64 emulator (C64_GAME_BOOT) loads the game, presses the keys its
 * screens ask for, and takes the state where level 1 begins, for bubble_game_start(). On the Mac (make bubble in
 * firmware/controller) and in the simulator; the clock gets the state.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "c64.h"

#define BUBBLE_STATE_SIZE (sizeof(struct c64_state) + 65536)

enum bubble_boot_result {
	BUBBLE_OK = 0,
	BUBBLE_NO_IMAGE,    /* not a D64 */
	BUBBLE_NO_PROGRAM,  /* no program on it that BASIC's RUN could start */
	BUBBLE_NO_LEVEL,    /* a program ran, but level 1 didn't come: another game, or one that loads more from the disk */
};

/* state: BUBBLE_STATE_SIZE bytes. Uses the C64 emulator; its sid_out() gets the sound of it all */
enum bubble_boot_result bubble_boot(const uint8_t *d64, size_t len, uint8_t *state);
