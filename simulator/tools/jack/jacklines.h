/*
 * Jack in the Dark's screen as strokes for the clock, in its picture units (0, 0 the middle, the round screen's radius
 * 1.3): figures and things from their polygons, the room behind them traced from its picture, texts in the clock's
 * font. The strokes have Doom's layout (../doom/doomlines.h), so its sender, its text and the tools take them.
 * Reads the frame from jackseen.h, the room from jackroom.h. Float only. GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stdint.h>

extern "C" {
#include "doomlines.h"
}

/* The frame the engine has just drawn, at most max shapes */
int jacklines_shapes(doomlines_shape_t *out, int max);
/* On the Pico there is no layer of pixels to see it: texts between these corners are gone */
void jacklines_wipe(int x1, int y1, int x2, int y2);
/* A row of a menu, x its middle, in the game's pixels */
void jacklines_option(int x, int y, const char *s, bool chosen);
