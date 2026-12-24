/* What F-Zero's picture chip was told, line by line: LakeSnes' ppu.c, unchanged, is compiled with its ppu_runLine
 * renamed (build.js), and ppu1.c takes its place */
#pragma once

#include <stdint.h>

struct fz_line { int16_t m[8]; uint8_t mode, bright; };   /* mode 7: a b c d, the centre x y, the scroll h v */
extern struct fz_line fz_lines[240];

/* What the words are read from, laid out by us (for fz_host's files, and the same for the Pico later) */
#include "ppu.h"
struct fz_ppu {
	uint16_t oam[256];   /* 128 sprites: x | y << 8, tile | attributes << 8 */
	uint8_t high[32];    /* two bits each: x' ninth, large */
	struct { uint16_t x, y, map, tiles; uint8_t wide, high; } bg[4];
	uint8_t mode, bright;
};
void fz_ppu(struct fz_ppu *p, const Ppu *u);
