/*
 * Sampled sound on the SID: samples from a source (the test clip in the
 * flash, the web radio) resampled to the write rate, one write to $D418 per
 * sample (../common/sound/digi.c). Heard on the SID board, or on the Mac
 * through the viewer.
 *
 * It takes the SID over as SID TUNES does: the clock's sounds wait, and
 * entering SID TUNES stops it.
 *
 * On the SIDKick (make sidkick) it plays through the SIDKick's DAC mode
 * by default ("sid": on its SID as above): each write to $D418 an 8-bit sample, no SID levels. The Mac
 * viewer, whose SID has no such mode, gets the SID's digis meanwhile.
 *
 * "fine": our own firmware on the SIDKick takes them instead (SFILE_DAC in ../../../common/snes/sfile.h): 11 bits, also one a write, and a lost or late one
 * is only that. The SIDKick is started anew for it and afterwards, about a second each, unless it is that already.
 * If it can't (an older one), its DAC mode as above, and from then on at once, until it says that it can.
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
	bool dac;        /* the SIDKick's DAC mode (make sidkick only) */
	bool fine;       /* then: 11 bits by our firmware */
	bool dark;       /* its LED off meanwhile (dac_menu.h); digi_opts_parse: on */
	uint32_t lead_us;   /* queued ahead: longer than the slowest pass of the main loop, or the sound has
	                     * gaps; the bus's queue holds 46 ms at 44.1 kHz */
};
/* The defaults (the menu's SID chip, 32 kHz, second order), or changed by
 * words in args: "6581" "8580" "16" "22" "32" "s0" "s1" "s2", and with make
 * sidkick "dac" (its default), "fine" or "sid". False on any other word. */
bool digi_opts_parse(struct digi_opts *o, const char *args);
/* What plays it, for the console: the chip's levels or the DAC */
const char *digi_opts_name(const struct digi_opts *o);

/* Play from a source; on_stop (may be NULL) is called when it stops for any
 * reason */
void digi_play(digi_source src, const struct digi_opts *o, void (*on_stop)(void));
void digi_stop(void);
bool digi_playing(void);
bool digi_fine(void);       /* "fine" is worth a try: the wire is there, and it wasn't in vain */
/* Every frame: the samples due in the next lead_us */
void digi_update(void);
/* Since the last call: how often the queue had run dry before digi_update came (a gap in the sound),
 * those gaps' length together, and the longest time from one update to the next */
struct digi_stats { uint32_t gaps, gap_us, apart_max; };
void digi_get_stats(struct digi_stats *st);
/* For a source, while it is asked for samples: when (time_us_32) the write that takes the next
 * one goes out, so it can keep its samples in step with something else (VIDEO's picture) */
uint32_t digi_due_us(void);

/* "@digi [options]": the test clip (digi/clip.raw, 16 kHz; make clip), or
 * stop what plays */
void digi_command(const char *args);
