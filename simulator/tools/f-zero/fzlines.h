/*
 * F-Zero's race as strokes for the clock: the track's edges, traced once from the map in the game's own RAM, its
 * barriers' lamps, and the cars. Picture units: 0, 0 the middle, a scope's 10 x 8 cm +-1.3 x +-1.04, the round
 * screen's radius 1.3. Plain C, single-precision float, no platform code: for the Pico later, as Mario Kart's.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* The same layout as Mario Kart's, GTA's and Giana's shapes, so the tools read all alike */
enum { FZ_LINE = 0, FZ_ELLIPSE = 1 };
enum { FZ_HERO = 0, FZ_OTHERS = 1, FZ_FIELD = 2, FZ_BACK = 3 };   /* BACK: dim */
struct fz_shape { uint8_t kind, mask, part; float v[4]; };
#ifndef FZ_SHAPES
#define FZ_SHAPES 1024   /* the clock's VIDEO scene takes as many a frame */
#endif

/* What is traced, in the order it is drawn */
enum { FZ_EDGE, FZ_JUMP, FZ_DASH, FZ_MINE, FZ_START, FZ_PIT, FZ_HOLE, FZ_ROUGH, FZ_ICE, FZ_KINDS };

/* The track: polylines in the map's pixels (8192 x 4096, y down). Two courses can share a map */
#ifndef FZ_LINES   /* the Pico has less room: 300 and 1800, as much as the game's own need */
#define FZ_LINES 700
#define FZ_VERTS 7000
#endif
struct fz_track {
	uint16_t n, verts;
	struct { uint16_t from, n; uint8_t kind; int16_t x0, x1, y0, y1; } line[FZ_LINES];
	float x[FZ_VERTS], y[FZ_VERTS];
};
/* ram: the console's 128 KB, $7E0000 on. False: it didn't fit */
bool fz_trace(struct fz_track *t, const uint8_t *ram);
/* The map's tile at a pixel; what the numbers mean: fzlines.c */
uint8_t fz_tile(const uint8_t *ram, int x, int y);

#define FZ_CARS 6
enum { FZ_FALCON, FZ_FOX, FZ_GOOSE, FZ_STINGRAY, FZ_DRONE };
struct fz_car { float x, y, z, turn, lean; uint8_t type; bool here; };   /* turn: radians clockwise from north; the first is the player's;
 * past the finish that one is only the camera, and the last is the car driving on */
struct fz_race {
	struct fz_car car[FZ_CARS];
	float power;              /* 0 to 1 */
	uint8_t speed[3], time[5], rank, boosts;   /* digits; the time m ss cc */
	uint8_t lap;              /* 1 to 5 */
	bool alone, over, lost;   /* PRACTICE without a rival: no place; past the finish; YOU LOST */
	uint8_t course;           /* 0 to 14: the three leagues' five each */
	bool boost;
	uint8_t glow;             /* the jets, the throttle held: 1, 2 larger, 3 a flare, 0 dark; in turn, a frame each */
	int8_t spark;             /* the power falls: at a barrier to the left -1 or right 1, 2: elsewhere */
	unsigned frame;           /* counts on, for what flickers */
	uint8_t burst;            /* frames since the car broke, 0: it didn't */
};
/* color: the 256 colours, for who drives which car */
void fz_race(struct fz_race *r, const uint8_t *ram, const uint16_t *color);
/* The pictures: fzmenus.h */
