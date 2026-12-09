/*
 * Sampled sound on the SID ("digis"): each sample is one write to $D418.
 *
 * All three voices hold a constant level (test bit and pulse wave), each at
 * its own sustain, some routed through the filter. Then a $D418 value picks
 * one of up to 256 output levels: the master volume scales the sum, the
 * low-pass bit lets the filtered voices through, "voice 3 off" drops an
 * unfiltered voice 3 (after Pex "Mahoney" Tufvesson's 8-bit digis). Which
 * value gives which level depends on the chip: a table per chip, measured
 * (digi_levels.c, from simulator/tools/digi-levels.js).
 *
 * The encoder picks the nearest level for each sample and feeds the error
 * back (noise shaping), which moves the quantization noise up, away from
 * where speech and music are.
 *
 * Plain C, single-precision float, no platform code.
 */
#pragma once

#include <stdint.h>

#define DIGI_MAX 256

struct digi_chip {
	const char *name;
	uint8_t sustain[3];   /* voices 1..3: the sustain nibble */
	uint8_t route;        /* $D417: the filtered voices (no resonance) */
	int n;                /* levels */
	uint8_t d418[DIGI_MAX];   /* the $D418 value for each level, from the lowest */
	float level[DIGI_MAX];    /* its output, 0..1 */
};

/* Measured on the simulator's SID model: right for the Mac viewer */
extern const struct digi_chip digi_sim6581, digi_sim8580;

/* The voices' and the filter's setup, ending with $D418 at the middle level.
 * Wait about 20 ms before the first sample: the envelopes reach sustain. */
void digi_setup(const struct digi_chip *c, void (*write)(uint8_t reg, uint8_t val));

struct digi {
	const struct digi_chip *c;
	int order;     /* noise shaping: 0 none, 1 or 2 */
	float e1, e2;  /* the last two errors */
};

void digi_begin(struct digi *d, const struct digi_chip *c, int order);
/* One sample, -1..1: the value to write to $D418 */
uint8_t digi_next(struct digi *d, float x);
/* The level a $D418 value from digi_next() stands for, 0..1 (for checks) */
float digi_level(const struct digi_chip *c, uint8_t d418);
