/* What the eight voices of a song (stune.h) are doing, for a picture: how loud, how high, where between left and right.
 * The chip only knows how fast a sample is played; how high it sounds then is measured once for each sample, from its
 * waveform. No platform code */
#pragma once
#include "sdsp.h"

#define SVOICES_SAMPLES 48
#define SVOICES_WAVE 800

struct svoice {
	float note;             /* as MIDI: 69 is A at 440 Hz, a semitone 1; < 0: no pitch (drums, noise) */
	float level;            /* 0..1 */
	float pan;              /* -1 left .. 1 right */
	bool struck;            /* a note began since the last time */
};
struct svoices {
	struct svoice v[8];
	struct { uint16_t at, loop; float period; float loud; } sample[SVOICES_SAMPLES];    /* period in samples, 0: no pitch */
	int samples;
	uint8_t struck, sounds[8];      /* which sample each voice has: 0: not measured yet */
	uint16_t key[8][2];
	int16_t wave[SVOICES_WAVE];
};
void svoices_start(struct svoices *s);
/* After each write to $4C */
static inline void svoices_strike(struct svoices *s, uint8_t voices) { s->struck |= voices; }
/* The voices at time t (samples), some 60 times a second. A sample not heard before is measured, at most one a call */
void svoices_look(struct svoices *s, struct sdsp *chip, uint32_t t);
