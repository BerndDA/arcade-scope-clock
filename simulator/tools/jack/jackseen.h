/*
 * The polygons, lines and balls of a frame as the engine projects them, and which of them is seen at each point: for
 * jacklines.cpp. On the Mac (jacksys.cpp) and on the Pico (firmware/jack): so only what looks this way is kept, and the
 * depth is that of a few rows at a time. No engine, no SDL. Float only. GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stdint.h>

/* What a frame spends its time in, on the Pico in RAM */
#ifdef JACK_RAM
#define JACK_HOT __attribute__((noinline, section(".time_critical.jack")))
#else
#define JACK_HOT
#endif

/* The buffer: the game's 320 x 200, this many times finer */
#ifndef JACK_FINE
#define JACK_FINE 2
#endif
#define JACK_W (320 * JACK_FINE)
#define JACK_H (200 * JACK_FINE)
/* What a frame may have (over the film: 1167 with 3527 points, 16 bodies); the rest is left out */
#define JACK_PRIMS 1400
#define JACK_POINTS 4200
#define JACK_BODIES 60

enum { JACK_LINE, JACK_POLY, JACK_BALL };
struct jack_point { float x, y, z; };           /* the game's pixels; z: from the eye, larger is farther */
struct jack_prim {
    uint8_t kind, color, material, n;
    uint16_t first;                             /* its n points in jack_points */
    bool seen;                                  /* after jack_see(): false: it is nowhere in jack_ids */
    float size;                                 /* a ball's radius */
};
struct jack_body { int from, to; float top, bottom; };  /* a figure or thing: its primitives; how high it is, its back too */

extern jack_prim jack_prims[JACK_PRIMS];
extern jack_point jack_points[JACK_POINTS];
extern jack_body jack_bodies[JACK_BODIES];
extern int jack_n_prims, jack_n_points, jack_n_bodies, jack_lost;       /* lost: left out since the start */
/* A primitive's number + 1 at each point, 0: the background, or what hides behind it. After jack_see() */
extern uint16_t jack_ids[JACK_H][JACK_W];

void jack_new(void);                            /* a new frame */
void jack_poly(const float *p, int n, int color, int material);
/* The same for firmware/jack: its corners' numbers among points; false: not drawn, one is nearer than the engine allows */
bool jack_face(const float (*points)[3], const uint8_t *corner, int n, int color, int material);
/* Whether all of a figure is beside the picture or behind walls: its points, those nearer than that left out; the size of
   its largest ball, in the game's units, times the lens */
bool jack_hidden(const float (*points)[3], int n, float ball);
void jack_line(const float *p, int color);
void jack_ball(const float *p, int color, int material, float size);
void jack_body_end(void);
extern float jack_nearer;                       /* what comes next is this many times as far as it says, usually 1 */
/* For a flight (jackfly.cpp): what only hides, from either side, coarser and apart from the bodies: a convex polygon, n at
   most 8. After jack_new(), before jack_see() */
void jack_wall(const jack_point *p, int n);
void jack_walls_again(void);                    /* instead of them all: those of the frame before */
/* What stands before the bodies so far, between l, t and r, b (the game's pixels). mask: its first row, how many, for
   each and one more where its runs begin, then the runs: from x to before x */
void jack_hide(const uint16_t *mask, int l, int t, int r, int b);
void jack_see(void);                            /* all this into jack_ids, once a frame */
/* After it, for a flight: whether a point at 1 / z = w is seen, walls and bodies considered, a little behind them, too */
bool jack_open(float x, float y, float w);
