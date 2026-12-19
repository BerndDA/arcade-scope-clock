/*
 * The display list as the two streams the PIO state machines read: per orbit
 * the pin bytes of the orbit program (64 steps of 0.5 us) and the SPI words
 * of the DAC program. Portable C, no Pico SDK: the host test builds it too.
 *
 * Pin byte of a step, bit i = GP(2 + i):
 *   0 SIN_SQ, 1 COS_SQ, 2 SYNC, 3 LDAC (low = the DACs take their new values),
 *   4 BLANK (high = beam on), 5 MUX_A0, 6 MUX_A1, 7 unused.
 * Four steps per word, the first in the low byte (the PIO shifts right).
 *
 * The DACs are one orbit ahead: the words sent during orbit n, after its
 * LDAC pulse, hold orbit n + 1's sizes and centre; its LDAC pulse moves them
 * to the outputs, together with its mux setting.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "scope.h"

#define STREAM_STEPS     64    /* per orbit, 0.5 us each: 32 us = 31.25 kHz */
#define STREAM_PIN_WORDS 16    /* 64 steps x 8 bits */
#define STREAM_SPI_WORDS 4     /* DAC8812 X, Y, MCP4922 X, Y */

enum {
	PIN_SIN = 1 << 0, PIN_COS = 1 << 1, PIN_SYNC = 1 << 2, PIN_LDAC = 1 << 3,
	PIN_BLANK = 1 << 4, PIN_MUX0 = 1 << 5, PIN_MUX1 = 1 << 6,
};

/*
 * A word of the DAC program, MSB first:
 *   bit 31 wait for the next LDAC pulse first (the orbit's first word)
 *   bit 30 chip: 1 = CS_SIZE (DAC8812), 0 = CS_POS (MCP4922)
 *   bits 29..25 bits to send - 1
 *   bits 24..0 the bits, left-aligned
 */
#define SPI_WAIT   (1u << 31)
#define SPI_SIZE   (1u << 30)
uint32_t stream_spi_word(bool wait, bool size_chip, int nbits, uint32_t data);

struct stream_cfg {
	int blank_phase;  /* step at which octant 0 (the circle's leftmost point) starts */
	int settle;       /* steps kept dark after the DACs or the mux changed */
	/* The circles' and ellipses' sizes (mux COS) times this / 32768, at most
	 * 32768; 0 counts as 32768. The cosine filter's amplitude against the
	 * sine filter's (the circle generator's Y/X), calibrated with @cal */
	uint16_t cos_x, cos_y;
	/* SIZE in @cal, the sine's real amplitude against the positions (a line's
	 * ends meet the positions there): every shape's sizes times size / 65536
	 * (at most 65536; 0 counts as 65536), the centres' distance from the
	 * middle times pos / 65536 (0 counts as 65536). One of the two stays 1,
	 * so no size runs past full scale and the largest shapes keep theirs. */
	uint32_t size, pos;
	/* A spiral's DAC loads (scope_spiral): at the four zero crossings of the orbit, blank_phase +
	 * 16 k steps, moved by this many steps (+ later); found on the scope with @spiral */
	int quarter_shift;
};

/* What one orbit needs */
struct stream_orbit {
	uint16_t sx, sy, px, py;
	uint8_t mux, mask;
	uint8_t spiral;   /* an orbit of a spiral (SCOPE_POS_SPIRAL): its sizes run on to the next orbit's */
};

/*
 * At the end of a list, frame() gives the list to show next: a newer one, or
 * the same again. NULL or an empty list: dark orbits.
 */
typedef const struct scope_dl *(*stream_frame_fn)(void *ctx);

struct stream {
	struct stream_cfg cfg;
	stream_frame_fn frame;
	void *ctx;
	const struct scope_dl *dl;
	int item, rep;
	struct stream_orbit cur;   /* the orbit the next pin words are for */
	struct stream_orbit shown; /* the one before it, on the outputs */
	struct stream_orbit last;  /* the last one next_orbit gave */
	bool moved;                /* a dark orbit for a long jump went before the next one */
	uint32_t base_w[STREAM_PIN_WORDS];  /* the fixed signals, as pin words */
	uint32_t frames;           /* lists started, for the statistics */
	unsigned phase_rem;        /* the cosine phase's sixteenths of a step not yet given (dither) */
};

void stream_init(struct stream *s, const struct stream_cfg *cfg, stream_frame_fn frame, void *ctx);
/*
 * A spiral's orbit loads the DACs four times, at the zero crossings (stream_spiral_ldac): each load
 * changes the axis that crosses zero, so the beam doesn't jump. Load k sets that axis's size to
 * this orbit's code plus k/4 of the way to the next orbit's (the next spiral orbit's, or the dark
 * orbit after the spiral's end, scope_spiral); its four SPI words each wait for a load. The first
 * orbit of a spiral is dark up to its first load (the shape before is still on the DACs).
 */
/* The steps of a spiral orbit's four loads (LDAC low on that step and the next), and per load the
 * axis it changes: bit k of *x_axes set for X */
void stream_spiral_ldac(const struct stream_cfg *cfg, int step[4], unsigned *x_axes);

/* Write the next n orbits: n * STREAM_PIN_WORDS and n * STREAM_SPI_WORDS words */
void stream_fill(struct stream *s, uint32_t *pins, uint32_t *spi, int n);

/* The pieces, for the self-check and the host test */
void stream_orbit_pins(const struct stream *s, const struct stream_orbit *o, bool changed, uint32_t *pins);
void stream_orbit_spi(const struct stream_orbit *o, uint32_t *spi);
/*
 * The circle generator's own transfer, from the display list's codes to the
 * ones it gets: its summers invert the position DAC (X_OUT = -2 (X_POS -
 * 1.25 V), design.py), so the centres go as 4095 - code; the shape path
 * inverts twice (DAC8812 I/V, summer) and stays. Then cfg's size and pos on every
 * orbit, and its cos_x, cos_y on one with mux COS.
 */
void stream_trim(const struct stream_cfg *cfg, struct stream_orbit *o);
/* Step lit? An octant mask, or a line's window (mux SIN, NSIN, ZERO with a mask of 1 to SCOPE_WIN_MAX) */
bool stream_lit(const struct stream_cfg *cfg, uint8_t mux, uint8_t mask, int step);
