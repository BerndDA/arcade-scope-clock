/*
 * FROGGER: the C64 game on the shared C64 emulator (firmware/common/frogger), its picture the clock's own strokes and
 * circles, its sound on the SID board. Neither the game nor the C64's ROMs it needs are here: make frogger puts the
 * state of a C64 at the start of a game into the flash, from your own disk image and your VICE's ROMs.
 */
#pragma once

#include <stdbool.h>

#include "mode.h"

bool frogger_there(void);
/* A game; as a demo it plays itself until A or B. A press is a hop; A and B hop up, too. The emulator's RAM is the
   game's until it is left */
extern const struct mode frogger_mode;
