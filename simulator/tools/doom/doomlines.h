/*
 * Doom's view as strokes for the clock, in its picture units (0, 0 the middle, the round screen's radius 1.3).
 * Reads what Doom's own renderer leaves behind after a frame (its visible wall pieces, front to back, and its
 * sprites), so the engine needs no change. Plain C, no platform code, float only.
 * Built with Doom's headers, so it is under Doom's licence: GPL-2.0-or-later.
 */
#pragma once

#include <stdint.h>

/* 0: for the round screen. 1: for a scope's, 10 x 8 cm: 1.3 to the sides, 1.04 up and down, nothing cut off */
extern int doomlines_wide;
#define DOOMLINES_HIGH 1.04f
/* -1; on the Pico the speaker, 0 off or 1 on: in the options instead of the graphic detail */
extern int doomlines_speaker;

/* The same layout as VICE's scopegame_shape_t and gtacity_shape_t, so the tools read them alike */
enum { DOOMLINES_LINE = 0, DOOMLINES_ELLIPSE = 1 };
enum { DOOMLINES_OWN = 0, DOOMLINES_THINGS = 1, DOOMLINES_WALLS = 2, DOOMLINES_DIM = 3 };
typedef struct doomlines_shape_s {
    uint8_t kind, mask, part, light;        /* light: of a bright one, in 16ths (doomlines_light) */
    float v[4];
} doomlines_shape_t;

#define DOOMLINES_MAX 1024      /* the clock's VIDEO scene takes as many a frame */

/* The frame Doom has just drawn (in a level, not the automap), at most max shapes */
int doomlines_shapes(doomlines_shape_t *out, int max);
/* Whatever Doom shows now: a level, its end, the title or a menu as strokes (doomscreen.c). -1: something else (the
   help and credits), for which there are no strokes (built with DOOMLINES_DIRECT, for the Pico: never) */
int doomlines_frame(doomlines_shape_t *out, int max);
/* How many the last frame had before any were left out */
int doomlines_wanted(void);

/* What doomlines_put gives its shapes: 16, less for walls farther away */
extern uint8_t doomlines_light;

/* For doomscreen.c: a picture's parts */
void doomlines_begin(doomlines_shape_t *out, int max);
void doomlines_put(int kind, int mask, int part, float a, float b, float c, float d);
int doomlines_count(void);
/* The clock's own font (doomtext.c): the left end at x, the letters' foot at y, their height h */
void doomlines_text(const char *s, float x, float y, float h, int part);
float doomlines_text_width(const char *s, float h);
/* A character as lines (x1 y1 x2 y2, y up, 2 high), its arcs as chords: how many; *w its width */
int doomlines_letter(char c, float v[][4], int max, float *w);
/* The automap (doommap.c) */
void doomlines_map(void);
/* The key a line asks for, 'B', 'R' or 'Y', or 0 */
char doomlines_key(int special);
