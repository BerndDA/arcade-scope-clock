/*
 * A video frame as the two streams the PIO state machines read, as stream.h for the display
 * list, but at eight times the step rate: 512 steps of 62.5 ns per orbit, each lit or dark.
 * Portable C, no Pico SDK: the host test builds it too.
 *
 * A frame is up to 256 orbits. Rings: round the middle, the innermost first, ring i at
 * r (i + 0.5) / n. Lines: flat ellipses, the first at the top; the beam runs to the right and
 * back a little lower. Bit k of orbit i (byte i steps / 8 + k / 8, bit k % 8): step k lit, from the
 * leftmost point on, the beam running clockwise over the top. Drawn out and back (0 .. n - 1,
 * n - 1 .. 0): neighbours differ by a step only, so nothing needs to settle. A new frame starts
 * with the next sweep.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "stream.h"

#define VF_STEPS      512
#define VF_PIN_WORDS  (VF_STEPS / 4)
#define VF_ORBIT_MAX  256
#define VF_BYTES      (VF_ORBIT_MAX * VF_STEPS / 8)

/* The screen's edge, drawn after each sweep: a circle in one orbit, or a rectangle in six (its long
 * sides in halves). Before each a dark orbit, while the beam jumps there, and one for the way back */
enum vf_edge { VF_EDGE_NONE, VF_EDGE_ROUND, VF_EDGE_RECT };

struct vframe {
	int n;                /* orbits: 1 .. VF_ORBIT_MAX */
	int steps;            /* in bits: VF_STEPS or half of it */
	bool lines;
	float a, b, c;        /* rings: r, the gains for X and Y; lines: half width, half height, an
	                       * ellipse's half height. Picture units, ±1 = ±2.5 V */
	const uint8_t *bits;
	float ox, oy;         /* the middle's place, as a, b, c (GAME BOY's burn-in drift; VIDEO: 0) */
	enum vf_edge edge;
	float ex, ey;         /* its half width and height, round 0, 0 */
};

/* At the start of a sweep: the frame to draw (the same again, or a new one); NULL: dark */
typedef const struct vframe *(*vfill_frame_fn)(void *ctx);

struct vfill {
	vfill_frame_fn frame;
	void *ctx;
	const struct vframe *f, *cur_f;   /* the sweep's; the orbit's whose pins go out next */
	int pos, cur;                     /* in the sweep; that orbit's number, or -1, -2, ...: the edge's */
	uint32_t base_w[VF_PIN_WORDS];    /* the fixed signals, as pin words */
};

void vfill_init(struct vfill *v, vfill_frame_fn frame, void *ctx);
/* The next n orbits: n * VF_PIN_WORDS and n * STREAM_SPI_WORDS words. cfg: @cal's values */
void vfill(struct vfill *v, const struct stream_cfg *cfg, uint32_t *pins, uint32_t *spi, int n);
