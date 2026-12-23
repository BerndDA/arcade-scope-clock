/*
 * Super Mario Kart's other scenes as strokes: the title, the choices, the results and the winners, with the race's
 * karts and drivers; and what the game writes over a race. Drawn anew, not traced: only what is chosen, what is
 * written and who is where is read, from the game's RAM, its sprites and its text layer. Plain C, float only.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "smklines.h"

/* What is read from the SNES' picture chip, beside its video RAM (smkppu.h fills it) */
struct smk_ppu {
	uint16_t oam[256];   /* 128 sprites: x | y << 8, tile | attributes << 8 */
	uint8_t high[32];    /* two bits each: x' ninth, large */
	struct { uint16_t x, y, map, tiles; uint8_t wide, high; } bg[4];
	uint16_t obj[2];
	uint8_t size, mode, bright;
};

/* The game's letters are recognised by their pixels, taken from the title's: call it every frame, it looks once */
void smk_learn(const uint8_t *ram, const uint16_t *vram, const struct smk_ppu *p);
/* The letters learned, to keep them; put: given back */
#define SMK_FONT (43 * 16)
void smk_font(uint16_t *f, bool put);
/* RAM $36: the screen. A race has its own strokes (smk_draw) */
static inline bool smk_is_race(const uint8_t *ram) { return ram[0x36] == 2; }
/* A scene that isn't a race; t: frames since it came; track: the one in the video RAM, for the choice of a course */
int smk_menu(const uint8_t *ram, const struct smk_ppu *p, const uint16_t *vram, const struct smk_track *track,
             unsigned t, bool wide, struct smk_shape *out, int max);
/* What is written over a race: call it before smk_draw, which leaves room for it, then smk_over_end appends it */
void smk_over(const uint8_t *ram, const struct smk_ppu *p, const uint16_t *vram, unsigned t, bool wide);
int smk_over_end(struct smk_shape *out, int n, int max);
/* The scene between two screens by itself: the hero drives by, SMK_PASS frames from edge to edge */
#define SMK_PASS 110
int smk_between(const uint8_t *ram, unsigned t, bool wide, struct smk_shape *out, int max);
