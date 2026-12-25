/*
 * Super Mario World as strokes for the clock: the level from the game's own map and its physics' slopes, the scenery
 * and the figures followed from their black outlines, the hero drawn by hand. Picture units: 0, 0 the middle, a
 * scope's 10 x 8 cm +-1.3 x +-1.04, the round screen's radius 1.3. Plain C, single-precision float, no platform
 * code: for the Pico later, as Mario Kart's and F-Zero's.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* The same layout as Mario Kart's and F-Zero's shapes, so the tools read all alike */
enum { SMW_LINE = 0, SMW_ELLIPSE = 1 };
enum { SMW_HERO = 0, SMW_OTHERS = 1, SMW_FIELD = 2, SMW_BACK = 3 };   /* BACK: dim */
struct smw_shape { uint8_t kind, mask, part; float v[4]; };
#ifndef SMW_SHAPES
#define SMW_SHAPES 1024   /* the clock's VIDEO scene takes as many a frame */
#endif

/* The console: its cartridge (512 KB), its 128 KB of RAM, the picture chip's memory and its 256 colours */
struct smw_src { const uint8_t *rom, *ram; const uint16_t *vram, *color; };

bool smw_in_level(const uint8_t *ram);      /* one plays: the pad's buttons mean something else than in a menu */
/* The picture, whatever the game shows; every frame, as it keeps what it traced. Returns how many shapes */
int smw_picture(const struct smw_src *src, unsigned frame, bool wide, struct smw_shape *out, int max);
