/*
 * GIANA SISTERS: the C64 game itself on the shared C64 emulator (firmware/common/c64, C64_GAME), its
 * picture as lines and circles (VICE's video/scopegame.c, in the submodule), its sound on the SID board.
 * The game isn't here: make giana puts the state of a C64 that has loaded it into the flash, from your
 * own disk image.
 */
#pragma once

#include <stdbool.h>

#include "mode.h"

bool giana_there(void);
/* The title, with its music; A or B starts the game. As a demo, after the title it plays itself, until A or B. The pad's A or up jumps, B fires. The emulator's RAM is the
   game's until it is left */
extern const struct mode giana_mode;
