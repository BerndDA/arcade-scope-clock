/*
 * BOULDER DASH: the C64 game on the shared C64 emulator (firmware/common/boulder), its picture the clock's own strokes
 * and circles, its sound on the SID board. The game isn't here: make boulder puts the state of a C64 at its title
 * into the flash, from your own disk image.
 */
#pragma once

#include <stdbool.h>

#include "mode.h"

bool boulder_there(void);
/* The title, with its music; as a demo the game shows its own until A or B. The d-pad digs, A grabs without a step,
   B for a second gives up a life, VOLUME zooms in, twice, and out again. The emulator's RAM is the
   game's until it is left */
extern const struct mode boulder_mode;
