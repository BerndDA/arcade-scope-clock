/*
 * Plays FastTracker 2's songs as controller/tools/xm.py packs them (.xmc; the format is described there): up to 32
 * channels, from where the file lies. Mono samples as mod.h's, float, no platform code. What it leaves out: README.md.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define XMC_CHANNELS 32
#define XMC_WINDOW 32           /* a sample in 4 bits is decoded so many values at a time */

struct xmc_cell { uint8_t note, ins, vol, effect, param; };     /* note: 1..96, 97: let go */

struct xmc_channel {
	/* its place in the pattern's track */
	const uint8_t *track;
	uint8_t empty, again;           /* rows left of what was read last */
	struct xmc_cell cell, now;      /* read last (it may come again); this row's */
	/* what sounds */
	const int8_t *data;             /* NULL: silent */
	uint32_t len, loop;             /* len: to the loop's end */
	uint32_t pos, frac, step;
	uint8_t kind;                   /* 0 no loop, 1 forward, 2 to and fro */
	bool back;
	/* a sample in 4 bits: these of its values are here in 8, and where the decoder is behind them */
	bool four;
	uint8_t index;
	int16_t value;
	int8_t first;                   /* the value at the loop's beginning (of any sample) */
	int8_t win[XMC_WINDOW + 1];
	uint32_t from;                  /* the first one's place; 0 for a sample in 8 bits */
	int16_t kept[3];                /* the decoder at 64, 128, 192 of a block, for the way back: its value */
	uint8_t kept_index[3], keeps;   /* and index; so many of them, */
	uint16_t block;                 /* of this block */
	float gain, to, by, last;       /* the volume, where it glides by how much a sample, and what came out last */
	uint8_t ramp;                   /* samples left of the glide */
	uint8_t hushed;                 /* 1 + the volume tremor went silent at: it stays so until another is set */
	/* the note */
	uint8_t ins, plays, note;       /* the instrument set last, the one that sounds since its note, and that note */
	uint8_t was;                    /* the row before: 1 vibrato, 2 arpeggio, 4 tremolo: what they made stays or goes back */
	bool held;
	int8_t rel, fine;
	uint8_t base;                   /* the sample's own volume */
	int8_t volume;
	float period, target, out;      /* out: the period to be heard, with vibrato; */
	float loud;                     /* the volume to be heard, with tremolo */
	uint16_t at;                    /* in the envelope */
	uint16_t fade;                  /* 32768: as loud as it is */
	uint8_t vib_at, trem_at, vib_wave, trem_wave, vib, trem;
	uint8_t auto_at;
	uint16_t auto_amp;
	/* what the effects had last */
	uint8_t up, down, porta, slide, fine_up, fine_down, vol_up, vol_down, extra, offset, retrig, retrig_n, global, tremor, tremor_n;
	uint8_t loop_row, loops;
};

struct xmc {
	const uint8_t *file;
	size_t size;
	int channels, orders, restart, patterns, instruments, envelopes, samples;
	bool linear;
	uint32_t rate, length, played;  /* the length in samples: then it comes to where it had been */
	uint32_t mute;                  /* a bit each: channels not to be heard */
	int order, row, rows, tick, speed, tempo, repeat, next_order, next_row;
	int volume;                     /* of all, 0..64 */
	uint32_t left, rest;
	float tail;                     /* what cut notes leave, dying away: no clicks */
	const uint8_t *order_at, *rows_at, *numbers_at, *tracks_at, *which_at, *instruments_at, *envelopes_at, *samples_at;
	struct xmc_channel ch[XMC_CHANNELS];
	char title[21];
};

bool xmc_is(const uint8_t *file, size_t size);
bool xmc_load(struct xmc *m, const uint8_t *file, size_t size, uint32_t rate);
void xmc_run(struct xmc *m, float *out, int n);
/* For the picture: n rows of a channel from `first` on (outside the pattern: empty), and what it plays from now on */
void xmc_rows(const struct xmc *m, int channel, int first, int n, struct xmc_cell *out);
int xmc_rows_now(const struct xmc *m);   /* how many the pattern has */
void xmc_look(const struct xmc *m, int channel, float *out, int n, float samples);
