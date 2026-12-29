/*
 * Jack in the Dark's screen as strokes for the clock, in its picture units (0, 0 the middle, the round screen's radius
 * 1.3): figures and things from their polygons, the room behind them traced from its picture, texts in the clock's
 * font. The strokes have Doom's layout (../doom/doomlines.h), so its sender, its text and the tools take them.
 * Reads the frame from jacksys.h. Float only. GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stdint.h>

extern "C" {
#include "doomlines.h"
}

/* The frame the engine has just drawn, at most max shapes */
int jacklines_shapes(doomlines_shape_t *out, int max);
/* The orbits for a room's lines, at most */
extern int jacklines_room;
