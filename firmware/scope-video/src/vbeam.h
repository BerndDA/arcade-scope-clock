/*
 * The video output (core 1): filled rings from a frame, on the controller's
 * pins with its PIO programs (../controller/src/beam.pio), at four times the
 * step rate: 256 steps of 125 ns per orbit, the carrier still 31.25 kHz.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define VB_STEPS      256   /* per orbit */
#define VB_RING_BYTES (VB_STEPS / 8)
#define VB_MAX_RINGS  256

/* A frame: rings around 0, 0, the innermost first; ring i at r (i + 0.5) / rings.
 * Bit k of ring i (byte k / 8, bit k % 8): step k lit, from octant 0's start
 * (the circle's leftmost point), the beam running clockwise over the top. */
struct vframe {
	int rings;
	float r;                /* the outer ring's edge, picture units (±1 = ±2.5 V) */
	float gx, gy;           /* picture units to the outputs: 1 on a scope, the tube's gains */
	uint8_t bits[VB_MAX_RINGS][VB_RING_BYTES];
};

void vbeam_start(void);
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
