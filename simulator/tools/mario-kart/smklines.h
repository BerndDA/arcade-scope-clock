/*
 * Super Mario Kart's race as strokes for the clock: the track's edges, traced once from the map in the game's own
 * RAM, seen through the game's own camera, and the karts. Picture units: 0, 0 the middle, the round screen's
 * radius 1.3. Plain C, single-precision float, no platform code: for the Pico later.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* The same layout as GTA's and Giana's shapes, so the tools read all alike */
enum { SMK_LINE = 0, SMK_ELLIPSE = 1 };
enum { SMK_HERO = 0, SMK_OTHERS = 1, SMK_FIELD = 2, SMK_BACK = 3 };   /* BACK: dim */
struct smk_shape { uint8_t kind, mask, part; float v[4]; };
#define SMK_SHAPES 1024   /* the clock's VIDEO scene takes as many a frame */

/* The track: polylines in the map's pixels (1024 a side, y down). dim: the edge of what can be driven on at all
 * (walls, the end of the world); else the road's edge */
#ifndef SMK_VERTS   /* (the Pico's are smaller: firmware/kart) */
#define SMK_LINES 400
#define SMK_VERTS 4000
#endif
struct smk_track {
	uint16_t n, verts;
	struct { uint16_t from, n; uint8_t kind; } line[SMK_LINES];
	float x[SMK_VERTS], y[SMK_VERTS];
	uint8_t small[(SMK_VERTS + 7) / 8];     /* the points the small map takes, a bit each; a line without its first one isn't on it */
	uint8_t by_hand;                        /* or its map drawn by hand (smk_map_by_hand): which, from 1 */
};
/* PANEL and its GLYPH: an item panel's frame and question mark; COIN: one point; MARK: other things on the road
 * (arrows, jumps, oil); PAINT: white lines on it */
enum { SMK_ROAD, SMK_PANEL, SMK_COIN, SMK_GLYPH, SMK_WALL, SMK_MARK, SMK_PAINT, SMK_START };   /* drawn in this order */
/* map: 128 x 128 tiles (RAM $7F0000); surface: what each of the 256 tiles is to the karts (RAM $7E0B00).
 * vram: the tiles' pixels (mode 7: the high bytes); color: the 256 colours, for what is white on the road (both or
 * neither NULL). False: it didn't fit */
bool smk_trace(struct smk_track *t, const uint8_t *map, const uint8_t *surface, const uint16_t *vram, const uint16_t *color);

/* After it: the small map of the game's track of that number ($7E0124), where there is one by hand (smklines.c) */
void smk_map_by_hand(struct smk_track *t, int number);

/* The surfaces guessed from the tiles' colours, for the choice of a course: the game has them only in a race */
void smk_guess(uint8_t surface[256], const uint8_t *map, const uint16_t *vram, const uint16_t *color);

/* The camera as the game gives it to its maths chip (smk.h, struct smk_camera's in) */
struct smk_view { float ex, ey, ez, nx, ny, nz, hx, hy, vx, vy, vz, les; };
void smk_look(struct smk_view *v, const int16_t in[7]);

struct smk_kart { float x, y, z, turn; uint8_t driver; bool hero; };   /* turn: radians clockwise from north; driver: smkdrivers.h, or
 * a pipe, or SMK_THROWN + an item's number */
#define SMK_PIPE 0x80
#define SMK_THROWN 0x40
#define SMK_KARTS 16
/* The eight karts from the game's RAM ($7E0000 on), the pipes near the player and what was thrown, returns how many; the hero: the
 * kart the camera looks at */
int smk_karts(struct smk_kart k[SMK_KARTS], const uint8_t *ram, const int16_t in[7]);
/* What the game writes on its picture: the item in the box (smkdrivers.h; -1: empty), the place 1 to 8, the lap 1 to 5 */
struct smk_status { int8_t item; uint8_t place, lap; };
void smk_status(struct smk_status *s, const struct smk_kart *karts, const uint8_t *ram);
/* For a track traced beforehand: the map and the surfaces (as for smk_trace) as they are now, so that coins and panels
 * that were taken aren't drawn. NULL: all of them are there */
void smk_live(const uint8_t *map, const uint8_t *surface);
/* status: NULL, none. wide: for a scope's 10 x 8 cm (+-1.3 x +-1.04) instead of the round screen */
int smk_draw(const struct smk_track *t, const struct smk_view *v, const struct smk_kart *karts, int n,
             const struct smk_status *status, bool wide, struct smk_shape *out, int max);

/* For the other scenes (smkmenus.c): a picture by hand, +-x, +-y large, its shapes into out; smk_end: how many.
 * What comes first hides what comes later: a kart by itself, else by smk_hide */
void smk_begin(struct smk_shape *out, int max, float x, float y);
int smk_end(void);
void smk_line(float x1, float y1, float x2, float y2, int part);
void smk_ellipse(float cx, float cy, float rx, float ry, uint8_t mask, int part);
void smk_strokes(const int8_t *q, float cx, float cy, float h, float flip, int part);   /* smkdrivers.h's; 0, 0 at cx, cy */
void smk_hide(float x0, float x1, float y0, float y1);
/* A kart with its driver standing at x, y, about 32 units large; turn: 0 from behind, a quarter (radians): to the right */
void smk_kart_at(float x, float y, float unit, float turn, int driver, int part);
/* The next smk_draw leaves this rectangle free: a menu comes there */
void smk_cover(float x0, float x1, float y0, float y1);
