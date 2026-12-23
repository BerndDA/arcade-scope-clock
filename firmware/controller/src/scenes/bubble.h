/*
 * BUBBLE BOBBLE: level 1 of the C64 game on the shared C64 emulator (firmware/common/bubble), its picture the
 * clock's own strokes and circles, its sound on the SID board. The game isn't here: make bubble makes the state of a
 * C64 at the start of level 1 for the server (make serve), from your own disk image.
 */
#pragma once

#include <stdbool.h>

#include "mode.h"

bool bubble_there(void);
/* Level 1, with its music; as a demo it plays itself until A or B. The pad's A or up jumps, B blows a bubble */
extern const struct mode bubble_mode;
