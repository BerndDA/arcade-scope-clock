/*
 * A C64's screen as it is, for a game that isn't drawn as strokes: 320 x 200 dots as 200 lines for the controller's
 * vfill.c, as GAME BOY's picture (../gameboy/gbraster.c). With C64_GAME: from c64_on_line(), a line at a time, so
 * what a program changes under the beam (scrolling, colours, sprites used twice) comes out right.
 *
 * All of the VIC-II's modes, sprites with their priorities, the border over what is scrolled. Not there: anything in
 * the border (no line outside the 200), the character generator in the ROM (such characters come out as what is in
 * the RAM there), and changes within a line.
 */
#pragma once

#include <stdint.h>

#define C64PIC_W 320
#define C64PIC_H 200
#define C64PIC_DOTS (C64PIC_W + 8)       /* a line's, with room for what is scrolled out on the right */
#define C64PIC_TOP 51                  /* the raster line of the first */
#define C64PIC_STEPS 512               /* of a beam's turn: to the right and back */
#define C64PIC_ROW (C64PIC_STEPS / 8)
#define C64PIC_BYTES (C64PIC_H * C64PIC_ROW)
#define C64PIC_ASPECT 1.498f           /* width : height, a PAL dot being 0.936 as wide as high */

struct c64pic_tables {
	uint32_t lit[8][16][C64PIC_STEPS / 32];     /* the steps lit for a colour, by the threshold's phase */
	/* The steps whose middle is on dot x, on the way to the right and back: first, one after the last. Often none
	 * on one of the ways: a step is up to two dots long. Up to STEPS + a few */
	uint16_t right[C64PIC_W][2], left[C64PIC_W][2];
};

/* phase: how far the beam is off, in degrees, as gbr_init's */
void c64pic_init(struct c64pic_tables *t, float phase);
/* Raster line C64PIC_TOP + y as it is now, a colour (0..15) a dot; from c64_on_line(). ram: c64_reset()'s */
void c64pic_dots(const uint8_t *ram, int y, uint8_t dots[C64PIC_DOTS]);
/* These dots as steps: C64PIC_ROW bytes. A step shows the dot at its middle; the two ways'
   steps are between each other's, and a dot they both miss gets one all the same */
void c64pic_line(const struct c64pic_tables *t, const uint8_t dots[C64PIC_W], int y, unsigned frame, uint32_t *bits);
