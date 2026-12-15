/*
 * The video output (core 1): filled rings from a frame, on the controller's
 * pins with its PIO programs (../controller/src/beam.pio), at eight times the
 * step rate: 512 steps of 62.5 ns per orbit (or 256 of 125 ns, a frame's choice), the carrier still 31.25 kHz.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define VB_STEPS      512   /* per orbit */
#define VB_RING_BYTES (VB_STEPS / 8)
#define VB_MAX_RINGS  256

/* A frame: rings around 0, 0, the innermost first; ring i at r (i + 0.5) / rings.
 * Bit k of ring i (byte i steps / 8 + k / 8, bit k % 8): step k lit, from octant 0's start
 * (the circle's leftmost point), the beam running clockwise over the top. */
struct vframe {
	int rings;
	int steps;              /* per ring: VB_STEPS or half of it */
	float r;                /* the outer ring's edge, picture units (±1 = ±2.5 V) */
	float gx, gy;           /* picture units to the outputs: 1 on a scope, the tube's gains */
	bool lines;             /* instead of rings: flat ellipses, the first at the top */
	float w, h, e;          /* lines: the picture's half width and half height, an ellipse's half height */
	uint8_t bits[VB_MAX_RINGS * VB_RING_BYTES];
};

/* phase: the blanking later by this many 0.5 us steps (5.6 degrees, the picture clockwise);
 * yx: the circles' height against their width;
 * size: the shapes against the positions. All as the controller's @cal */
void vbeam_start(int phase, float yx, float size);
/* Triple buffer as the controller's beam: fill the frame _begin gives, then _publish it.
 * It is shown from the start of the next sweep. */
struct vframe *vbeam_frame_begin(void);
void vbeam_frame_publish(struct vframe *f);

struct vbeam_stats {
	uint32_t sweeps;    /* out and back over all rings: two fields */
	uint32_t frames;    /* new frames taken */
	uint32_t late;      /* refills that came too late */
	uint32_t fill_us;   /* the slowest refill since the last reset */
};
void vbeam_get_stats(struct vbeam_stats *st, bool reset);
