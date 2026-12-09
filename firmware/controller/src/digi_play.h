/*
 * Sampled sound on the SID: samples from a source (the test clip in the
 * flash, the web radio) resampled to the write rate, one write to $D418 per
 * sample (../common/sound/digi.c). Heard on the SID board, or on the Mac
 * through the viewer.
 *
 * It takes the SID over as SID TUNES does: the clock's sounds wait, and
 * entering SID TUNES stops it.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "digi.h"

/* A source: up to max samples (mono, -1..1) into buf at *hz. Returns how
 * many; 0 if none right now (silence is played: a radio buffering), -1 at
 * the end. */
typedef int (*digi_source)(float *buf, int max, uint32_t *hz);

struct digi_opts {
	const struct digi_chip *chip;
	uint32_t rate;   /* writes per second */
	int order;       /* noise shaping */
};
/* The defaults (6581, 32 kHz, second order), or changed by words in args:
 * "6581" "8580" "16" "22" "32" "s0" "s1" "s2". False on any other word. */
bool digi_opts_parse(struct digi_opts *o, const char *args);

/* Play from a source; on_stop (may be NULL) is called when it stops for any
 * reason */
void digi_play(digi_source src, const struct digi_opts *o, void (*on_stop)(void));
void digi_stop(void);
bool digi_playing(void);
/* Every frame: the samples due in the next 25 ms */
void digi_update(void);

/* "@digi [options]": the test clip (digi/clip.raw, 16 kHz; make clip), or
 * stop what plays */
void digi_command(const char *args);
