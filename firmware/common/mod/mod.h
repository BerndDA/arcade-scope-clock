/*
 * Plays the Amiga's .mod files (ProTracker's, 31 samples, 1 to 8 channels) from where the file lies: nothing is
 * copied out of it, it has to stay there. It gives mono samples, -1..1 or a little over (mod_run). No memory of its own but
 * struct mod, single-precision float, no platform code. What it leaves out: README.md.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MOD_CHANNELS 8

struct mod_sample {
	const int8_t *data;
	uint32_t len;                   /* bytes, as far as the file has them */
	uint32_t loop, loop_len;        /* loop_len 0: played once */
	uint8_t volume;                 /* 0..64 */
	int8_t finetune;                /* -8..7, eighths of a semitone */
};

struct mod_channel {
	/* what sounds: as the Amiga's Paula, a piece of memory, and the one that follows it, again and again */
	const int8_t *data;             /* NULL: silent */
	uint32_t len, pos, frac, step;  /* step, frac: 16 bits of fraction */
	const int8_t *then;             /* NULL: nothing follows */
	uint32_t then_len;
	float gain;
	/* the notes */
	uint8_t sample;                 /* 1..31, 0: none yet */
	int8_t finetune;
	int8_t volume;                  /* 0..64 */
	uint8_t effect, param;
	uint16_t late;                  /* a delayed note's period */
	float period, target;
	uint8_t porta, vibrato, tremolo, offset;        /* what they had last */
	uint8_t vib_at, trem_at, vib_wave, trem_wave;
	uint8_t loop_row, loops;
	bool struck;                    /* a note began: for the picture, which clears it */
};

struct mod {
	const uint8_t *file;
	int channels, orders, patterns;
	uint32_t rate;                  /* samples a second */
	struct mod_sample sample[32];   /* from 1 */
	struct mod_channel ch[MOD_CHANNELS];
	float low, high;                /* the periods' limits */
	int order, row, tick;           /* what plays */
	int next_order, next_row;
	int speed, tempo, repeat;       /* ticks a row, 2.5 times the ticks a second, times the row is still held */
	uint32_t left, rest;            /* samples left of the tick; what the division left over */
	uint32_t played;                /* samples since the start */
	bool ended;                     /* it came to where it had been, and goes on from there */
	uint8_t been[128][8];           /* the rows of the orders played */
	char title[21];
};

/* False: not such a file (or packed). The song is then at its start */
bool mod_load(struct mod *m, const uint8_t *file, size_t size, uint32_t rate);
/* Its length in samples, played without a sound; the song is at its start afterwards */
uint32_t mod_length(struct mod *m);
/* The next n samples: all channels together, one of them alone at most -1..1 */
void mod_run(struct mod *m, float *out, int n);

/* For the picture. A cell of the pattern that plays: note as MIDI (60: C-2, ProTracker's name), -1: none */
struct mod_cell { int note; uint8_t sample, effect, param; };
struct mod_cell mod_cell(const struct mod *m, int row, int channel);
/* What the channel plays from now on, n values over so many samples, by its volume, -1..1 */
void mod_look(const struct mod *m, int channel, float *out, int n, float samples);
