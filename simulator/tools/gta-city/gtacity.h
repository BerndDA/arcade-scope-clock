/*
 * GTA 1's city as lines for the clock: the map from a .CMP file, seen from a camera, as strokes in the
 * clock's picture units (0, 0 the middle, the round screen's radius 1.3). Plain C, no platform code: the
 * same file is to go into the patched DOSBox that sends the shapes, as scopegame.c went into VICE.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#define GTACITY_N 256           /* blocks a side */

/* What each block column is, from the map file */
enum { GTACITY_K_AIR, GTACITY_K_WATER, GTACITY_K_ROAD, GTACITY_K_PAVEMENT, GTACITY_K_FIELD, GTACITY_K_BUILDING };

typedef struct gtacity_map_s {
    uint8_t kind[GTACITY_N][GTACITY_N];     /* [y][x]: what is at street level (or under a roof) */
    uint8_t roof[GTACITY_N][GTACITY_N];     /* the highest building block's top, in blocks above the street; 0: none */
    uint8_t floor[GTACITY_N][GTACITY_N];    /* the surface one drives or walks on, blocks above the street: a bridge's > 0 */
    uint8_t slope[GTACITY_N][GTACITY_N];    /* the surface's slope, GTA's number (0: flat) */
    uint8_t lanes[GTACITY_N][GTACITY_N];    /* a road's traffic: bit 0 up (-y), 1 down, 2 left (-x), 3 right */
    uint8_t over[GTACITY_N][GTACITY_N];     /* an overhead lid (the elevated railway's girders), blocks above the street; 0: none */
    uint8_t lid[GTACITY_N][GTACITY_N];      /* the surface's texture (its lid, or the lid below it) and its quarter turns */
    uint8_t turn[GTACITY_N][GTACITY_N];
    uint8_t lined[GTACITY_N][GTACITY_N];    /* after gtacity_style(): the sides whose texture has a yellow line, the bits as lanes */
    uint8_t styled;                         /* lined is known */
} gtacity_map_t;

/* Where the camera is: x, y in blocks (y down, as in the map), its height above the street in blocks,
   picture units per block at street level, and where it looks: the direction at the top of the picture,
   in radians clockwise from the map's top (0: as the map); t, seconds, moves the water */
typedef struct gtacity_view_s {
    float x, y, height, scale, angle, t;
} gtacity_view_t;

/* The same layout as VICE's scopegame_shape_t, so the tools read both alike */
enum { GTACITY_LINE = 0, GTACITY_ELLIPSE = 1 };
enum { GTACITY_HERO = 0, GTACITY_OTHERS = 1, GTACITY_FIELD = 2, GTACITY_BACK = 3 };
typedef struct gtacity_shape_s {
    uint8_t kind, mask, part;
    float v[4];
} gtacity_shape_t;

#define GTACITY_MAX 1024        /* the clock's VIDEO scene takes as many a frame */
#define GTACITY_WALLS 1         /* flag: the corners of the buildings, roof to street, dim */
#define GTACITY_MIDDLES 2       /* flag: the road markings (or without a style, the roads' middles), dim */
#define GTACITY_HIDDEN 4        /* flag: leave out what the buildings hide */
#define GTACITY_WATER 8         /* flag: waves on the water, dim */
#define GTACITY_BASES 16        /* flag: where the buildings' walls meet the street (or a lower roof), dim */

/* What moves: a car by its outline (corners 0 and 1 its front, 0 - 2 and 1 - 3 its sides), the player on foot by
   its place (x[0], y[0]). Blocks; h above the street */
enum { GTACITY_CAR, GTACITY_PLAYER_CAR, GTACITY_PLAYER };
typedef struct gtacity_thing_s {
    float x[4], y[4], h;
    uint8_t kind;
} gtacity_thing_t;

/* 0, or -1: not a GTA 1 map */
int gtacity_load(gtacity_map_t *m, const uint8_t *cmp, size_t len);
/* The style file (8-bit, .GRY) the map is drawn with, for the road markings: 0, or -1 if it isn't one. Without
   it the roads' middles come from the lanes' directions */
int gtacity_style(gtacity_map_t *m, const uint8_t *gry, size_t len);
/* The picture's shapes, at most max: with more, the least needed are left out (waves, then road markings, then
   the walls' corners and feet) */
int gtacity_shapes(const gtacity_map_t *m, const gtacity_view_t *v, int flags, gtacity_shape_t *out, int max);
/* The things seen from the same camera, at most max shapes: before the city, which gets the rest */
int gtacity_things(const gtacity_view_t *v, const gtacity_thing_t *t, int n, gtacity_shape_t *out, int max);
/* How many shapes the last picture had before any were left out */
int gtacity_wanted(void);
