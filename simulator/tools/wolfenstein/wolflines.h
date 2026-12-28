/*
 * Wolfenstein 3D's view as strokes for the clock, in its picture units (0, 0 the middle, the round screen's radius
 * 1.3). Reads the game's own state after a frame (map, doors, things), so the engine needs no change. No platform code,
 * float only. The strokes have Doom's layout (../doom/doomlines.h), so its sender, its text and the tools take them.
 * Built with Intenseflow's headers, so under its licence: GPL-2.0.
 */
#pragma once

#include <stdint.h>

extern "C" {
#include "doomlines.h"
}

/* The frame the engine has just drawn (in a level), at most max shapes */
int wolflines_shapes(doomlines_shape_t *out, int max);
/* The fullest frame so far: faces, things, covered columns (what the Pico will need room for) */
extern int wolflines_most[3];
/* A wall's picture (tile; 100 a door, 101 the elevator's): lines in 64ths of a tile, y down; how many */
int wolflines_art(int tile, bool across, const int8_t (**l)[4]);
/* A weapon's frame (0 to 4), in its sprite's pixels, y down; how many lines */
int wolflines_weapon(int weapon, int frame, int8_t (*out)[4], int max);
/* The orbits for the plain walls' joints, at most; 0: none; -1 (the start): as the detail has it */
extern int wolflines_stones;
/* How far away one still sees what is on the walls: 0 near, 1 (the start) farther, still at 50 Hz, 2 farthest, down to 35 Hz */
#define WOLFLINES_DETAILS 3
extern int wolflines_detail;
