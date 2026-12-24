/*
 * The clock's sound driver, see sid_driver.h.
 *
 * Every sound is written as a sequence: what to write at which frame, in the
 * order the JavaScript once built its event lists. A tick runs a track's
 * sequence with the current frame as a filter, so only that frame's writes
 * come out, in the same order; loops over many frames (sweeps, vibrato,
 * arpeggios) go straight to the one step due. Run once without the filter,
 * the same code finds a track's last frame.
 */
#include "sid_driver.h"
#include "trailer_cues.h"

#include <math.h>
#include <string.h>

#define CLOCK 985248.0f   /* PAL C64 clock: the frequency registers count in its units */
#define TAU 6.28318531f
#define MAX_TRACKS 8

enum { TR_SFX, TR_CHIME = TR_SFX + SD_SFX_COUNT, TR_DEMO, TR_THEME };

struct track {
	uint8_t id, kind, hour, voices;
	bool music, global;
	int loop;    /* frames, 0: plays once */
	int last;    /* the last frame with a write */
	int frame;   /* the next one to play */
};

/* A sequence run: the writes of frame f, or (find_last) just the last frame */
struct seq {
	int f;
	bool find_last;
	int last;
};

static sd_write_fn out;
static struct track tracks[MAX_TRACKS];
static int ntracks;
/* While a tick plays a track: the music skips the voices an effect has */
static bool cur_music;
static int busy;

static void put(uint8_t reg, uint8_t val)
{
	if (cur_music && reg < 21 && (busy >> (reg / 7) & 1)) {
		return;
	}
	if (out) {
		out(reg, val);
	}
}

/* ---- Writing a sequence ---- */

/* Anything to write between frames a and b? (Callers skip the work if not.) */
static inline bool at(const struct seq *s, int a, int b) { return s->find_last || (s->f >= a && s->f <= b); }

/* For loops "for i in [from, to)" over frames base + i: just the i due now */
static inline int lo(const struct seq *s, int base, int from)
{
	int i = s->f - base;
	return s->find_last || i < from ? from : i;
}
static inline int hi(const struct seq *s, int base, int to)
{
	int i = s->f - base + 1;
	return s->find_last || i > to ? to : i;
}

static void w(struct seq *s, int f, int reg, int val)
{
	if (s->find_last) {
		if (f > s->last) {
			s->last = f;
		}
	} else if (f == s->f) {
		put((uint8_t)reg, (uint8_t)(val & 255));
	}
}

/* Math.round: half up */
static inline int round_half_up(float v) { return (int)floorf(v + 0.5f); }

static void freq(struct seq *s, int f, int v, float hz)
{
	if (!at(s, f, f)) {
		return;
	}
	int F = round_half_up(hz * 16777216.0f / CLOCK);
	F = F < 0 ? 0 : F > 65535 ? 65535 : F;
	w(s, f, v * 7, F);
	w(s, f, v * 7 + 1, F >> 8);
}
static void pw(struct seq *s, int f, int v, int p) { w(s, f, v * 7 + 2, p); w(s, f, v * 7 + 3, p >> 8); }
static void env(struct seq *s, int f, int v, int ad, int sr) { w(s, f, v * 7 + 5, ad); w(s, f, v * 7 + 6, sr); }
static void ctrl(struct seq *s, int f, int v, int c) { w(s, f, v * 7 + 4, c); }
static void note(struct seq *s, int f, int v, float hz, int len, int wave, int ad, int sr)
{
	freq(s, f, v, hz);
	env(s, f, v, ad, sr);
	ctrl(s, f, v, wave | 1);
	ctrl(s, f + len, v, wave);
}
/* Exponential pitch sweep from h0 to h1 over len frames */
static void sweep(struct seq *s, int f, int v, int len, float h0, float h1)
{
	for (int i = lo(s, f, 0); i < hi(s, f, len + 1); i++) {
		freq(s, f + i, v, h0 * powf(h1 / h0, (float)i / (float)len));
	}
}

/* "A4", "G#5": equal temperament, A4 = 440 Hz */
static float hz_of(const char *n)
{
	static const int8_t SEMI[] = { 9, 11, 0, 2, 4, 5, 7 };   /* A B C D E F G */
	int k = SEMI[n[0] - 'A'], i = 1;
	if (n[i] == '#') {
		k++;
		i++;
	}
	int oct = n[i] == '-' ? -(n[i + 1] - '0') : n[i] - '0';
	return 440.0f * powf(2.0f, (float)(12 * (oct + 1) + k - 69) / 12.0f);
}
/* A note name without its octave, and the octave */
static float hz2(const char *name, int oct)
{
	char b[5];
	size_t n = strlen(name);
	memcpy(b, name, n);
	b[n] = (char)('0' + oct);
	b[n + 1] = 0;
	return hz_of(b);
}

/* ---- The sounds ---- */

/* squish: frames, and the band-pass from and to (Hz). The sawtooth's pitch
 * climbs too. */
#define SQUISH_LEN 15
#define SQUISH_HZ0 550.0f
#define SQUISH_HZ1 4200.0f

static bool chip8580;
void sd_chip(bool is8580) { chip8580 = is8580; }

/* The filter cutoff register (11 bits) for a frequency on the fitted chip,
 * by the simulator's curves (js/sid-worklet.js): the 8580 almost straight,
 * 30 Hz + 5.8 Hz a step; the 6581 220 Hz + 11 kHz (fc / 2047)^1.8, a
 * typical one (real 6581s vary a lot, up to an octave) */
static int cutoff(float hz)
{
	float fc = chip8580 ? (hz - 30.0f) / 5.8f : 2047.0f * powf(fmaxf(hz - 220.0f, 0.0f) / 11000.0f, 1.0f / 1.8f);
	int v = round_half_up(fc);
	return v < 0 ? 0 : v > 2047 ? 2047 : v;
}

static void trailer_seq(struct seq *s);

static int sfx_seq(struct seq *s, int e)
{
	static const char *const START[] = { "C5", "E5", "G5", "C6", "E6" };
	static const char *const CLEAR[] = { "C5", "E5", "G5", "C6", "E6", "G6", "C7" };
	static const char *const WAVE[] = { "G5", "C6", "E6", "G6" };
	static const char *const LIFE[] = { "E5", "G5", "E6", "C6", "D6", "G6" };
	static const char *const CHECK[] = { "G5", "D6" };
	switch (e) {
	case SD_SFX_SHOT:
		pw(s, 0, 0, 0x800); env(s, 0, 0, 0x00, 0xA2); ctrl(s, 0, 0, 0x41);
		sweep(s, 0, 0, 7, 1600, 250); ctrl(s, 7, 0, 0x40);
		return 1;
	case SD_SFX_EXPLODE:
		env(s, 0, 1, 0x0A, 0x00); ctrl(s, 0, 1, 0x81); sweep(s, 0, 1, 30, 1400, 120); ctrl(s, 30, 1, 0x80);
		return 2;
	case SD_SFX_BIGBOOM:
		env(s, 0, 1, 0x0C, 0x0A); ctrl(s, 0, 1, 0x81); sweep(s, 0, 1, 90, 700, 40); ctrl(s, 90, 1, 0x80);
		env(s, 0, 2, 0x0C, 0x00); ctrl(s, 0, 2, 0x11); sweep(s, 0, 2, 90, 110, 30); ctrl(s, 90, 2, 0x10);
		return 6;
	case SD_SFX_SHIELD:
		pw(s, 0, 2, 0x300); env(s, 0, 2, 0x07, 0x00); ctrl(s, 0, 2, 0x41);
		sweep(s, 0, 2, 12, 900, 200); ctrl(s, 12, 2, 0x40);
		return 4;
	case SD_SFX_START:
		pw(s, 0, 2, 0x600);
		for (int i = 0; i < 5; i++) if (at(s, i * 4, i * 4 + 3)) note(s, i * 4, 2, hz_of(START[i]), 3, 0x40, 0x08, 0x00);
		return 4;
	case SD_SFX_JUMP:
		pw(s, 0, 0, 0x400); env(s, 0, 0, 0x04, 0x00); ctrl(s, 0, 0, 0x41);
		sweep(s, 0, 0, 6, 300, 750); ctrl(s, 6, 0, 0x40);
		return 1;
	case SD_SFX_RING:
		pw(s, 0, 2, 0x800);
		note(s, 0, 2, hz_of("E6"), 2, 0x40, 0x06, 0x00);
		note(s, 3, 2, hz_of("B6"), 4, 0x40, 0x07, 0x00);
		return 4;
	case SD_SFX_STOMP:
		env(s, 0, 1, 0x05, 0x00); ctrl(s, 0, 1, 0x81); sweep(s, 0, 1, 6, 900, 200); ctrl(s, 6, 1, 0x80);
		return 2;
	case SD_SFX_SPRING:
		pw(s, 0, 0, 0x600); env(s, 0, 0, 0x08, 0x00); ctrl(s, 0, 0, 0x41);
		sweep(s, 0, 0, 14, 200, 1300); ctrl(s, 14, 0, 0x40);
		return 1;
	case SD_SFX_DIE:
		env(s, 0, 0, 0x0A, 0x00); ctrl(s, 0, 0, 0x21); sweep(s, 0, 0, 40, 800, 80); ctrl(s, 40, 0, 0x20);
		return 1;
	case SD_SFX_CHECK:
		pw(s, 0, 2, 0x600);
		for (int i = 0; i < 2; i++) if (at(s, i * 4, i * 4 + 3)) note(s, i * 4, 2, hz_of(CHECK[i]), 3, 0x40, 0x07, 0x00);
		return 4;
	case SD_SFX_CLEAR:
		pw(s, 0, 2, 0x700);
		for (int i = 0; i < 7; i++) if (at(s, i * 4, i * 4 + 3)) note(s, i * 4, 2, hz_of(CLEAR[i]), 3, 0x40, 0x08, 0x00);
		return 4;
	case SD_SFX_SQUISH:   /* KIWI DES SCHICKSALS' answer: someone stepped on the kiwi */
		/* After a recording: a rough, wet sound whose resonance sweeps up from
		 * about 400 Hz to 4 kHz in 0.3 s, slowly at first (sd_chip: the same
		 * frequencies on either chip). A sawtooth (the
		 * buzz, climbing 150..450 Hz) and quiet noise (the wet) through the
		 * band-pass at full resonance, its cutoff rising on the same curve;
		 * the filter is set back at the end. */
		w(s, 0, 0x17, 0xF3);   /* resonance 15, voices 1 and 2 through the filter */
		w(s, 0, 0x18, 0x2F);   /* band-pass, volume 15 */
		env(s, 0, 0, 0x0A, 0x03); ctrl(s, 0, 0, 0x21);
		env(s, 0, 1, 0x00, 0x43); ctrl(s, 0, 1, 0x81);
		for (int i = lo(s, 0, 0); i < hi(s, 0, SQUISH_LEN + 1); i++) {
			float u = powf((float)i / (float)SQUISH_LEN, 1.8f);   /* slowly, then faster */
			int fc = cutoff(SQUISH_HZ0 + (SQUISH_HZ1 - SQUISH_HZ0) * u);
			w(s, i, 0x15, fc & 7);
			w(s, i, 0x16, fc >> 3);
			freq(s, i, 0, (150.0f + 300.0f * u) * (1.0f + 0.06f * sinf(2.3f * (float)i)));
			freq(s, i, 1, 4000.0f);
		}
		ctrl(s, SQUISH_LEN, 0, 0x20); ctrl(s, SQUISH_LEN, 1, 0x80);
		w(s, SQUISH_LEN + 5, 0x17, 0);   /* after the release */
		w(s, SQUISH_LEN + 5, 0x18, 0x0F);
		return 3;
	case SD_SFX_LIFE:
		pw(s, 0, 2, 0x600);
		for (int i = 0; i < 6; i++) if (at(s, i * 5, i * 5 + 4)) note(s, i * 5, 2, hz_of(LIFE[i]), 4, 0x40, 0x08, 0x00);
		return 4;
	case SD_SFX_CRUMBLE:   /* gravel; the boss' landing too */
		env(s, 0, 1, 0x07, 0x00); ctrl(s, 0, 1, 0x81);
		for (int i = lo(s, 0, 0); i < hi(s, 0, 13); i++) freq(s, i, 1, (i % 3 ? 320.0f : 900.0f) - 18.0f * (float)i);
		ctrl(s, 12, 1, 0x80);
		return 2;
	case SD_SFX_BOSS:   /* hit: a yelp over a thud */
		env(s, 0, 1, 0x08, 0x00); ctrl(s, 0, 1, 0x81); sweep(s, 0, 1, 14, 1200, 90); ctrl(s, 14, 1, 0x80);
		pw(s, 0, 2, 0x500); env(s, 0, 2, 0x0A, 0x00); ctrl(s, 0, 2, 0x41);
		for (int i = lo(s, 0, 0); i < hi(s, 0, 25); i++) freq(s, i, 2, (i / 3 % 2 ? 620.0f : 880.0f) * (1.0f - 0.022f * (float)i));
		ctrl(s, 24, 2, 0x40);
		return 6;
	case SD_SFX_TRAILER:
		trailer_seq(s);
		return 7;
	case SD_SFX_WAVE:
		pw(s, 0, 2, 0x600);
		for (int i = 0; i < 4; i++) if (at(s, i * 3, i * 3 + 2)) note(s, i * 3, 2, hz_of(WAVE[i]), 2, 0x40, 0x06, 0x00);
		return 4;
	}
	return 0;
}

/* Westminster quarters: the five changes, in E */
static const char *const CHANGES[6][4] = {
	{ 0 }, { "G#4", "F#4", "E4", "B3" }, { "E4", "G#4", "F#4", "B3" }, { "E4", "F#4", "G#4", "E4" },
	{ "G#4", "E4", "F#4", "B3" }, { "B3", "F#4", "G#4", "E4" },
};
static const int8_t PLAN[4][5] = { { 1, 0 }, { 2, 3, 0 }, { 4, 5, 1, 0 }, { 2, 3, 4, 5, 0 } };

/* Voice 1: triangle ring-modulated by voice 3 at an inharmonic ratio = bell partials; voice 2: the fundamental */
static void bell(struct seq *s, int f, float h)
{
	freq(s, f, 2, h * 1.4983f);
	ctrl(s, f, 2, 0x00);
	note(s, f, 0, h, 3, 0x14, 0x0A, 0x0A);
	note(s, f, 1, h, 3, 0x10, 0x09, 0x09);
}

static void chime_seq(struct seq *s, int kind, int hour)
{
	w(s, 0, 0x17, 0);
	w(s, 0, 0x18, 0x0F);
	int f = 0;
	for (const int8_t *c = PLAN[kind > 3 ? 0 : kind]; *c; c++) {
		for (int i = 0; i < 4; i++) {
			if (at(s, f, f + 3)) {
				bell(s, f, hz_of(CHANGES[*c][i]));
			}
			f += 30;
		}
		f += 30;
	}
	if (kind == SD_CHIME_HOUR) {
		f += 30;
		for (int i = 0; i < (hour ? hour : 12); i++) {
			if (at(s, f, f + 3)) {
				bell(s, f, hz_of("E3"));
			}
			f += 75;
		}
	}
}

struct mel { int8_t st; const char *n; int8_t len; };

/* A short original loop: Am F C G, 125 bpm, filtered PWM bass, frame arpeggio, pulse lead with vibrato */
#define DEMO_ST 6
#define DEMO_LOOP (64 * DEMO_ST)
static void demo_seq(struct seq *s)
{
	static const char *const CH[4][4] = { { "A2", "A3", "C4", "E4" }, { "F2", "F3", "A3", "C4" },
					      { "C3", "C4", "E4", "G4" }, { "G2", "G3", "B3", "D4" } };
	static const struct mel MEL[] = {
		{ 0, "E5", 4 }, { 4, "D5", 2 }, { 6, "C5", 2 }, { 8, "A4", 6 }, { 14, "C5", 2 }, { 16, "F5", 4 },
		{ 20, "E5", 2 }, { 22, "C5", 2 }, { 24, "A4", 8 }, { 32, "G5", 4 }, { 36, "E5", 2 }, { 38, "C5", 2 },
		{ 40, "E5", 4 }, { 44, "G5", 4 }, { 48, "B5", 4 }, { 52, "A5", 2 }, { 54, "G5", 2 }, { 56, "D5", 8 },
	};
	const int ST = DEMO_ST, LOOP = DEMO_LOOP;
	w(s, 0, 0x17, 0xB1);
	w(s, 0, 0x18, 0x1F);
	pw(s, 0, 2, 0x600);
	for (int bar = 0; bar < 4; bar++) {
		const char *const *ch = CH[bar];
		int f0 = bar * 16 * ST;
		if (!at(s, f0, f0 + 16 * ST)) {
			continue;
		}
		for (int k = 0; k < 8; k++) {
			if (at(s, f0 + k * 2 * ST, f0 + k * 2 * ST + ST + 2)) {
				note(s, f0 + k * 2 * ST, 0, hz_of(k % 4 == 2 ? ch[1] : ch[0]), ST + 2, 0x40, 0x09, 0x00);
			}
		}
		env(s, f0, 1, 0x06, 0x90);
		pw(s, f0, 1, 0x400);
		ctrl(s, f0, 1, 0x41);
		for (int i = lo(s, f0, 0); i < hi(s, f0, 16 * ST); i++) {
			freq(s, f0 + i, 1, hz_of(ch[1 + i % 3]) * 2.0f);
		}
		ctrl(s, f0 + 16 * ST - 1, 1, 0x40);
	}
	for (int i = lo(s, 0, 0); i < hi(s, 0, LOOP); i++) {
		if (i % 2) {
			continue;
		}
		float ph = (float)i / (float)LOOP * TAU;
		pw(s, i, 0, 0x800 + round_half_up(0x600 * sinf(ph * 4.0f)));
		int fc = 0x300 + round_half_up(0x250 * (0.5f + 0.5f * sinf(ph * 2.0f)));
		w(s, i, 0x15, fc & 7);
		w(s, i, 0x16, fc >> 3);
	}
	for (size_t m = 0; m < sizeof MEL / sizeof MEL[0]; m++) {
		int f0 = MEL[m].st * ST, len = MEL[m].len;
		if (!at(s, f0, f0 + len * ST)) {
			continue;
		}
		float h = hz_of(MEL[m].n);
		note(s, f0, 2, h, len * ST - 2, 0x40, 0x28, 0x96);
		if (len >= 4) {
			for (int i = lo(s, f0, 12); i < hi(s, f0, len * ST); i++) {
				freq(s, f0 + i, 2, h * (1.0f + 0.006f * sinf((float)(i - 12) * 0.7f)));
			}
		}
	}
}

/* BEAM RUNNER's theme: 16 bars at 150 BPM (a sixteenth = 5 frames at 50 Hz), A minor, written for this game.
 * Voice 1: offbeat chord arpeggios and a noise hi-hat. Voice 2: filtered saw bass. Voice 3: pulse lead. */
#define THEME_ST 5
#define THEME_BAR (16 * THEME_ST)
#define THEME_LOOP (16 * THEME_BAR)
static void theme_seq(struct seq *s)
{
	enum { AM, F, C, G, E, EM };
	static const char *const CH[6][3] = { { "A", "C", "E" }, { "F", "A", "C" }, { "C", "E", "G" },
					      { "G", "B", "D" }, { "E", "G#", "B" }, { "E", "G", "B" } };
	static const int8_t PROG[16] = { AM, F, C, G, AM, F, C, E, F, G, EM, AM, F, G, C, E };
	static const struct mel MEL[16][9] = {
		{ { 0, "A4", 2 }, { 2, "C5", 2 }, { 4, "E5", 3 }, { 7, "D5", 1 }, { 8, "C5", 2 }, { 10, "E5", 2 }, { 12, "A5", 4 } },
		{ { 0, "G5", 2 }, { 2, "F5", 2 }, { 4, "E5", 2 }, { 6, "C5", 2 }, { 8, "A4", 4 }, { 12, "C5", 2 }, { 14, "D5", 2 } },
		{ { 0, "E5", 3 }, { 3, "G5", 1 }, { 4, "E5", 2 }, { 6, "D5", 2 }, { 8, "C5", 2 }, { 10, "D5", 2 }, { 12, "E5", 2 }, { 14, "G5", 2 } },
		{ { 0, "D5", 6 }, { 6, "B4", 2 }, { 8, "G4", 4 }, { 12, "B4", 2 }, { 14, "D5", 2 } },
		{ { 0, "A4", 2 }, { 2, "C5", 2 }, { 4, "E5", 3 }, { 7, "D5", 1 }, { 8, "C5", 2 }, { 10, "E5", 2 }, { 12, "C6", 4 } },
		{ { 0, "B5", 2 }, { 2, "A5", 2 }, { 4, "G5", 2 }, { 6, "F5", 2 }, { 8, "E5", 2 }, { 10, "F5", 2 }, { 12, "A5", 4 } },
		{ { 0, "G5", 2 }, { 2, "E5", 2 }, { 4, "C5", 2 }, { 6, "E5", 2 }, { 8, "G5", 3 }, { 11, "A5", 1 }, { 12, "G5", 2 }, { 14, "E5", 2 } },
		{ { 0, "D5", 2 }, { 2, "B4", 2 }, { 4, "G#4", 2 }, { 6, "B4", 2 }, { 8, "E5", 8 } },
		{ { 0, "C6", 4 }, { 4, "A5", 2 }, { 6, "F5", 2 }, { 8, "C5", 4 }, { 12, "F5", 2 }, { 14, "A5", 2 } },
		{ { 0, "B5", 4 }, { 4, "G5", 2 }, { 6, "D5", 2 }, { 8, "B4", 4 }, { 12, "D5", 2 }, { 14, "G5", 2 } },
		{ { 0, "G5", 3 }, { 3, "F#5", 1 }, { 4, "E5", 2 }, { 6, "B4", 2 }, { 8, "E5", 2 }, { 10, "G5", 2 }, { 12, "B5", 4 } },
		{ { 0, "A5", 6 }, { 6, "E5", 2 }, { 8, "C5", 2 }, { 10, "E5", 2 }, { 12, "A5", 2 }, { 14, "B5", 2 } },
		{ { 0, "C6", 2 }, { 2, "B5", 2 }, { 4, "A5", 2 }, { 6, "F5", 2 }, { 8, "A5", 2 }, { 10, "C6", 2 }, { 12, "F6", 4 } },
		{ { 0, "D6", 2 }, { 2, "C6", 2 }, { 4, "B5", 2 }, { 6, "G5", 2 }, { 8, "B5", 2 }, { 10, "D6", 2 }, { 12, "G6", 4 } },
		{ { 0, "E6", 4 }, { 4, "D6", 2 }, { 6, "C6", 2 }, { 8, "G5", 2 }, { 10, "E5", 2 }, { 12, "C5", 2 }, { 14, "E5", 2 } },
		{ { 0, "G#5", 4 }, { 4, "B5", 4 }, { 8, "E5", 4 }, { 12, "G#4", 2 }, { 14, "B4", 2 } },
	};
	const int ST = THEME_ST, BAR = THEME_BAR, LOOP = THEME_LOOP;
	w(s, 0, 0x17, 0xA2);   /* resonance 10, filter on voice 2 (bass), low-pass, volume 15 */
	w(s, 0, 0x18, 0x1F);
	for (int bar = 0; bar < 16; bar++) {
		int f0 = bar * BAR;
		if (!at(s, f0, f0 + BAR)) {
			continue;
		}
		const char *const *ch = CH[PROG[bar]];
		const char *root = ch[0];
		/* Bass: eighths bouncing between octave 2 and 3 */
		for (int k = 0; k < 8; k++) {
			int t = f0 + k * 2 * ST;
			if (at(s, t, t + 2 * ST - 3)) {
				note(s, t, 1, hz2(root, k % 2 ? 3 : 2), 2 * ST - 3, 0x20, 0x08, 0x40);
			}
		}
		/* Hi-hat on the beats, chord arpeggio on the offbeat eighths (three notes, one per frame) */
		for (int b = 0; b < 4; b++) {
			int t = f0 + b * 4 * ST;
			freq(s, t, 0, 7000);
			env(s, t, 0, 0x00, 0x00);
			ctrl(s, t, 0, 0x81);
			ctrl(s, t + 1, 0, 0x80);
			int a = t + 2 * ST;
			pw(s, a, 0, 0x300);
			env(s, a, 0, 0x00, 0x70);
			ctrl(s, a, 0, 0x41);
			for (int i = lo(s, a, 0); i < hi(s, a, 2 * ST - 1); i++) {
				const char *n = ch[i % 3];
				freq(s, a + i, 0, hz2(n, 4) * (strcmp(n, root) < 0 ? 2.0f : 1.0f));
			}
			ctrl(s, a + 2 * ST - 1, 0, 0x40);
		}
		/* Lead */
		for (const struct mel *m = MEL[bar]; m->n; m++) {
			int t = f0 + m->st * ST, len = m->len;
			if (!at(s, t, t + len * ST)) {
				continue;
			}
			float h = hz_of(m->n);
			note(s, t, 2, h, len * ST - 2, 0x40, 0x08, 0xA6);
			if (len >= 4) {
				for (int i = lo(s, t, 8); i < hi(s, t, len * ST); i++) {
					freq(s, t + i, 2, h * (1.0f + 0.005f * sinf((float)(i - 8) * 0.8f)));
				}
			}
		}
	}
	/* Slow sweeps: lead pulse width and bass filter cutoff */
	for (int i = lo(s, 0, 0); i < hi(s, 0, LOOP); i++) {
		if (i % 2) {
			continue;
		}
		float ph = (float)i / (float)LOOP * TAU;
		pw(s, i, 2, 0x700 + round_half_up(0x500 * sinf(ph * 8.0f)));
		int fc = 0x1C0 + round_half_up(0x160 * (0.5f + 0.5f * sinf(ph * 4.0f)));
		w(s, i, 0x15, fc & 7);
		w(s, i, 0x16, fc >> 3);
	}
}

/* ---- The trailer (../scope/trailer.c has the picture, trailer_cues.h the times) ----
 *
 * A cinema's sound trailer for one SID. The swarm is eight parts on three
 * voices: each voice changes between two or three parts from frame to frame,
 * as an arpeggio does, and every part glides by itself, first wandering,
 * then onto its note of a chord. The first chord waits for its resolution
 * (G7sus4: an orb is missing), the second is C major. */
static float smooth(float x)
{
	x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
	return x * x * (3.0f - 2.0f * x);
}

static void filter(struct seq *s, int f, float hz)
{
	int fc = cutoff(hz);
	w(s, f, 0x15, fc & 7);
	w(s, f, 0x16, fc >> 3);
}

/* The parts in MIDI notes: two for voice 1, three each for voices 2 and 3 */
static const uint8_t PARTS[2][8] = { { 31, 43, 50, 55, 60, 67, 72, 77 }, { 36, 48, 52, 55, 60, 67, 72, 76 } };
static int part_of(int f, int v) { return v ? 3 * v - 1 + f % 3 : (f >> 1) % 2; }
static float midi_hz(float n) { return 440.0f * powf(2.0f, (n - 69.0f) / 12.0f); }

/* The chord's voices at frame f, all shifted by semitones */
static void chord(struct seq *s, int f, int which, float shift)
{
	for (int v = 0; v < 3; v++) {
		freq(s, f, v, midi_hz((float)PARTS[which][part_of(f, v)] + shift));
	}
}

/* The boom a chord starts with: the bass falls onto its note, noise on voice 3 */
static void boom(struct seq *s, int f, int which)
{
	if (!at(s, f - 2, f + 16)) {
		return;
	}
	for (int v = 0; v < 3; v++) {
		ctrl(s, f - 2, v, 0x00);   /* fresh attacks */
	}
	w(s, f, 0x17, 0x43);   /* the noise past the filter */
	w(s, f, 0x18, 0x1F);
	pw(s, f, 0, 0x700);
	env(s, f, 0, 0x0B, 0xFA);
	env(s, f, 1, 0x1B, 0xCA);
	env(s, f, 2, 0x09, 0x00);
	ctrl(s, f, 0, 0x41);
	ctrl(s, f, 1, 0x21);
	ctrl(s, f, 2, 0x81);
	sweep(s, f, 0, 12, 260.0f, midi_hz(PARTS[which][0]));
	sweep(s, f, 2, 13, 1600.0f, 150.0f);
	ctrl(s, f + 14, 2, 0x20);
	env(s, f + 15, 2, 0x4B, 0xAA);
	ctrl(s, f + 15, 2, 0x21);
	w(s, f + 15, 0x17, 0x47);
}

/* The splash, ORBY ATMOS 2Z: a low drone in the dark; a drop, then the orb
 * circles around us as a rush of noise, the filter opening when it is near.
 * While the title swings in, the drone's triangle slides up to C and its saw
 * opens; C-G-D when it is face-on; then 2Z's two pings, G and C, the second
 * on its brightest frame. No drums. */
static void splash_seq(struct seq *s)
{
	if (!at(s, TC_SPLASH, TC_LEADER)) {
		return;
	}
	w(s, TC_SPLASH, 0x17, 0x62);   /* the saw through the low-pass, with some resonance */
	w(s, TC_SPLASH, 0x18, 0x1F);
	env(s, TC_SPLASH, 0, 0xB0, 0xF2);
	env(s, TC_SPLASH, 1, 0xC0, 0xF2);
	ctrl(s, TC_SPLASH, 0, 0x11);
	ctrl(s, TC_SPLASH, 1, 0x21);
	for (int i = lo(s, TC_SPLASH, 0); i < hi(s, TC_SPLASH, TC_LOCK - 1 - TC_SPLASH); i++) {
		int f = TC_SPLASH + i;
		float u = (float)(f - TC_SWING) / (float)(TC_LOCK - 2 - TC_SWING), n = 33.0f + 15.0f * smooth(u);   /* A1 to C3 */
		float hz = 170.0f + 90.0f * (float)f / (float)TC_SWING;

		if (f >= TC_SWING) {
			hz = 260.0f * powf(21.0f, u * u);
		} else if (f >= TC_DROP + 12) {
			float a = (float)(f - TC_DROP), near = 0.5f - 0.5f * sinf(tc_orb_angle(a));
			hz += 1900.0f * near * near * a / (float)(TC_SWING - TC_DROP);
			freq(s, f, 2, 1500.0f + 900.0f * near);
		}
		freq(s, f, 0, midi_hz(n));
		freq(s, f, 1, midi_hz(n + 12.06f));   /* an octave up: in unison they would cancel */
		filter(s, f, hz);
		w(s, f, 0x18, 0x10 | (10 + (int)(5.0f * smooth(u))));
	}

	/* The drop: a short chirp upwards; then the rush */
	env(s, TC_DROP, 2, 0x08, 0x00);
	ctrl(s, TC_DROP, 2, 0x11);
	sweep(s, TC_DROP, 2, 5, 700.0f, 1900.0f);
	ctrl(s, TC_DROP + 9, 2, 0x10);
	w(s, TC_DROP + 12, 0x17, 0x66);
	env(s, TC_DROP + 12, 2, 0xB0, 0xC8);
	ctrl(s, TC_DROP + 12, 2, 0x81);
	ctrl(s, TC_SWING - 8, 2, 0x80);

	/* Face-on: C4, G4, D5 */
	static const uint8_t CGD[3] = { 60, 67, 74 };
	for (int v = 0; v < 3; v++) {
		ctrl(s, TC_LOCK - 2, v, v == 0 ? 0x10 : v == 1 ? 0x20 : 0x00);   /* fresh attacks */
		env(s, TC_LOCK - 1, v, 0x00, 0x00);
		pw(s, TC_LOCK, v, 0x600);
		freq(s, TC_LOCK, v, midi_hz((float)CGD[v]));
		env(s, TC_LOCK, v, 0x0A, 0x8A);
		ctrl(s, TC_LOCK, v, v == 1 ? 0x41 : 0x21);
		ctrl(s, TC_LOCK + 14, v, v == 1 ? 0x40 : 0x20);
	}
	w(s, TC_LOCK, 0x17, 0x27);
	w(s, TC_LOCK, 0x18, 0x1F);
	for (int i = lo(s, TC_LOCK, 0); i < hi(s, TC_LOCK, TC_LEADER - TC_LOCK - 2); i++) {
		filter(s, TC_LOCK + i, 9000.0f * powf(0.1f, (float)i / 50.0f));
	}

	/* 2Z: G6 on voice 2, C7 on voice 3, past the filter; both ring until the cut */
	static const uint8_t PING[2] = { 91, 96 };
	for (int k = 0; k < 2; k++) {
		int f = k ? TC_2Z_PEAK : TC_2Z, v = 1 + k;
		env(s, f - 2, v, 0x00, 0x00);
		ctrl(s, f - 2, v, 0x40);
		pw(s, f, v, 0x400);
		freq(s, f, v, midi_hz((float)PING[k]));
		env(s, f, v, k ? 0x0A : 0x09, k ? 0x30 : 0x00);
		ctrl(s, f, v, 0x41);
		w(s, f, 0x17, k ? 0x21 : 0x25);
	}
	for (int v = 0; v < 3; v++) {   /* a clean cut */
		env(s, TC_LEADER - 2, v, 0x00, 0x00);
		ctrl(s, TC_LEADER - 2, v, v ? 0x40 : 0x20);
	}
}

static void trailer_seq(struct seq *s)
{
	splash_seq(s);
	w(s, TC_LEADER, 0x17, 0);
	w(s, TC_LEADER, 0x18, 0x0F);

	/* The projector's rattle, the leader's beeps */
	for (int i = TC_LEADER; i < TC_FALL - 20; i += 5) {
		if (at(s, i, i + 1)) {
			freq(s, i, 1, (i - TC_LEADER) % 10 ? 2600.0f : 1700.0f);
			env(s, i, 1, 0x00, 0x00);
			ctrl(s, i, 1, 0x81);
			ctrl(s, i + 1, 1, 0x80);
		}
	}
	pw(s, TC_LEADER, 2, 0x800);
	for (int k = 0; k < 3; k++) {
		note(s, TC_LEADER + k * TC_COUNT, 2, k == 2 ? 2000.0f : 1000.0f, 4, 0x40, 0x00, 0xA0);
	}

	/* The orb whistles down and bounces; every bounce is higher and shorter */
	static const int16_t B[5] = { TC_B1, TC_B2, TC_B3, TC_B4, TC_B5 };
	env(s, TC_FALL, 0, 0x40, 0xA0);
	ctrl(s, TC_FALL, 0, 0x11);
	sweep(s, TC_FALL, 0, TC_B1 - TC_FALL - 1, 2200.0f, 420.0f);
	ctrl(s, TC_B1 - 1, 0, 0x10);
	pw(s, TC_B1, 2, 0x500);
	for (int k = 0; k < 5; k++) {
		int len = 16 - 2 * k;
		if (!at(s, B[k], B[k] + len)) {
			continue;
		}
		env(s, B[k], 2, 0x09, 0x00);
		ctrl(s, B[k], 2, 0x41);
		for (int i = lo(s, B[k], 0); i < hi(s, B[k], len); i++) {   /* boing */
			float x = (float)i;
			freq(s, B[k] + i, 2, (130.0f + 40.0f * (float)k) * (1.0f + 0.07f * x) * (1.0f + 0.12f * sinf(x * 1.9f)));
		}
		ctrl(s, B[k] + len, 2, 0x40);
	}
	/* Hello */
	note(s, TC_HELLO, 0, hz_of("E5"), 5, 0x10, 0x18, 0x84);
	note(s, TC_HELLO + 8, 0, hz_of("C6"), 9, 0x10, 0x18, 0x86);

	/* Three voices, a pop and a held note each: C, E, G */
	static const int16_t V[3] = { TC_V1, TC_V2, TC_V3 };
	static const char *const SUNG[3] = { "C4", "E4", "G4" };
	for (int v = 0; v < 3; v++) {
		int f0 = V[v];
		if (!at(s, f0, TC_SWARM - 6)) {
			continue;
		}
		float h = hz_of(SUNG[v]);
		pw(s, f0, v, 0x500);
		env(s, f0, v, 0x1A, 0x88);
		ctrl(s, f0, v, 0x41);
		for (int i = lo(s, f0, 0); i < hi(s, f0, TC_SWARM - 8 - f0); i++) {
			float x = (float)i;
			freq(s, f0 + i, v, i < 3 ? h * (2.5f - 0.5f * x) : h * (1.0f + 0.008f * sinf(x * 0.75f + (float)v)));
		}
		ctrl(s, TC_SWARM - 8, v, 0x40);
	}

	/* The swarm */
	const int N = TC_LAND - TC_SWARM;
	if (at(s, TC_SWARM, TC_LAND)) {
		w(s, TC_SWARM, 0x17, 0x87);
		pw(s, TC_SWARM, 0, 0x800);
		for (int v = 0; v < 3; v++) {
			env(s, TC_SWARM, v, 0xA0, 0xF6);
			ctrl(s, TC_SWARM, v, v ? 0x21 : 0x41);
		}
	}
	for (int i = lo(s, TC_SWARM, 0); i < hi(s, TC_SWARM, N - 2); i++) {
		float u = (float)i / (float)N, x = (float)i * 0.02f;
		float k = smooth((u - 0.5f) / 0.46f);   /* from the wandering to the chord */
		int f = TC_SWARM + i;
		for (int v = 0; v < 3; v++) {
			int p = part_of(f, v);
			float q = (float)p;
			float wander = 50.0f + 1.2f * q + 5.0f * sinf(x * (0.9f + 0.13f * q) + 1.7f * q) +
				       3.0f * sinf(x * (2.3f - 0.17f * q) + 2.9f * q);
			freq(s, f, v, midi_hz(wander + ((float)PARTS[0][p] - wander) * k));
		}
		filter(s, f, 260.0f * powf(26.0f, u * u));
		w(s, f, 0x18, 0x10 | (6 + (int)(9.5f * u)));
		pw(s, f, 0, 0x800 + (int)(0x500 * sinf(x * 1.6f)));
	}

	/* The chord that waits; then it runs down like a record player */
	boom(s, TC_LAND, 0);
	for (int i = lo(s, TC_LAND, 0); i < hi(s, TC_LAND, TC_DOWN - TC_LAND + TC_DOWN_LEN); i++) {
		int f = TC_LAND + i;
		float d = (float)(f - TC_DOWN) / (float)TC_DOWN_LEN;
		d = d < 0.0f ? 0.0f : d;
		if (i >= 16) {
			chord(s, f, 0, -30.0f * d * d);
		} else if (i >= 1) {
			freq(s, f, 1, midi_hz(PARTS[0][part_of(f, 1)]));
		}
		filter(s, f, 6500.0f * powf(0.35f, (float)i / 130.0f) * (1.0f - 0.8f * d));
	}
	for (int v = 0; v < 3; v++) {
		env(s, TC_DOWN + TC_DOWN_LEN, v, 0x00, 0xF2);
		ctrl(s, TC_DOWN + TC_DOWN_LEN, v, v ? 0x20 : 0x40);
	}
	w(s, TC_DOWN + TC_DOWN_LEN + 6, 0x17, 0);
	w(s, TC_DOWN + TC_DOWN_LEN + 6, 0x18, 0x0F);

	/* Crickets: two chirps of three pulses each time */
	static const int16_t C[2] = { TC_CRICKET1, TC_CRICKET2 };
	for (int k = 0; k < 2; k++) {
		for (int j = 0; j < 6; j++) {
			int f = C[k] + j * 3 + (j > 2 ? 9 : 0);
			if (at(s, f, f + 2)) {
				note(s, f, 0, 3900.0f + 120.0f * (float)(j & 1), 2, 0x10, 0x00, 0x70);
			}
		}
	}
	/* A cough in the audience: noise and a low buzz through the band-pass, twice */
	if (at(s, TC_COUGH, TC_COUGH + 24)) {
		w(s, TC_COUGH, 0x17, 0x83);
		w(s, TC_COUGH, 0x18, 0x2F);
		for (int k = 0; k < 2; k++) {
			int f = TC_COUGH + k * 11;
			env(s, f, 0, 0x06, 0x00);
			env(s, f, 1, 0x07, 0x00);
			ctrl(s, f, 0, 0x21);
			ctrl(s, f, 1, 0x81);
			freq(s, f, 1, 2200.0f);
			sweep(s, f, 0, 6, 190.0f, 110.0f);
			filter(s, f, k ? 700.0f : 900.0f);
			ctrl(s, f + 6, 0, 0x20);
			ctrl(s, f + 6, 1, 0x80);
		}
		w(s, TC_COUGH + 24, 0x17, 0);
		w(s, TC_COUGH + 24, 0x18, 0x0F);
	}

	/* Giana: the jump in, a note and a step on every letter, the kick; the
	 * orb whistles up and down and drops into its place with a bell */
	pw(s, TC_ENTER, 2, 0x400);
	env(s, TC_ENTER, 2, 0x08, 0x40);
	ctrl(s, TC_ENTER, 2, 0x41);
	sweep(s, TC_ENTER, 2, 12, 280.0f, 900.0f);
	ctrl(s, TC_ENTER + 13, 2, 0x40);
	static const char *const HOP[4] = { "C5", "D5", "E5", "G5" };
	for (int k = 0; k < 4; k++) {
		int f = TC_HOP + k * TC_HOP_LEN;
		if (at(s, f, f + 12)) {
			note(s, f, 2, hz_of(HOP[k]), 4, 0x40, 0x09, 0x00);
			note(s, f + 4, 2, hz_of(HOP[k]) * 2.0f, 5, 0x40, 0x08, 0x00);
			note(s, f, 1, 900.0f, 2, 0x80, 0x03, 0x00);
		}
	}
	env(s, TC_KICK, 1, 0x07, 0x00);
	ctrl(s, TC_KICK, 1, 0x81);
	sweep(s, TC_KICK, 1, 6, 1400.0f, 200.0f);
	ctrl(s, TC_KICK + 6, 1, 0x80);
	env(s, TC_KICK, 0, 0x10, 0xA2);
	ctrl(s, TC_KICK, 0, 0x11);
	sweep(s, TC_KICK, 0, 12, 500.0f, 1900.0f);
	sweep(s, TC_KICK + 13, 0, TC_IN - TC_KICK - 15, 1900.0f, 380.0f);
	ctrl(s, TC_IN - 1, 0, 0x10);
	if (at(s, TC_IN, TC_IN + 4)) {
		bell(s, TC_IN, hz_of("C6"));
	}

	/* Now it is complete: C major, a fanfare on voice 3, then all its parts */
	boom(s, TC_CHORD, 1);
	static const struct mel FAN[] = { { 16, "G4", 7 }, { 24, "C5", 7 }, { 32, "E5", 7 }, { 40, "G5", 15 }, { 56, "E5", 7 }, { 64, "C6", 30 } };
	for (int i = lo(s, TC_CHORD, 0); i < hi(s, TC_CHORD, TC_FADE + 50 - TC_CHORD); i++) {
		int f = TC_CHORD + i;
		float x = (float)i;
		if (i >= 13) {
			freq(s, f, 0, midi_hz(PARTS[1][part_of(f, 0)]));
		}
		freq(s, f, 1, midi_hz(PARTS[1][part_of(f, 1)]));
		if (i >= 98) {
			freq(s, f, 2, midi_hz(PARTS[1][part_of(f, 2)]));
		}
		filter(s, f, 3800.0f + 2600.0f * sinf(x * 0.06f));
		pw(s, f, 0, 0x800 + (int)(0x480 * sinf(x * 0.09f)));
	}
	for (int k = 0; k < (int)(sizeof FAN / sizeof FAN[0]); k++) {
		int f = TC_CHORD + FAN[k].st;
		if (!at(s, f, f + FAN[k].len)) {
			continue;
		}
		float h = hz_of(FAN[k].n);
		env(s, f, 2, 0x09, 0xA7);
		ctrl(s, f, 2, 0x21);
		for (int i = lo(s, f, 0); i < hi(s, f, FAN[k].len); i++) {
			freq(s, f + i, 2, h * (1.0f + (i > 9 ? 0.007f * sinf((float)i * 0.8f) : 0.0f)));
		}
		if (k + 1 < (int)(sizeof FAN / sizeof FAN[0])) {
			ctrl(s, f + FAN[k].len, 2, 0x20);
		}
	}
	for (int v = 0; v < 3; v++) {   /* it fades in the hall */
		env(s, TC_FADE, v, 0x0B, 0xCA);
		ctrl(s, TC_FADE, v, v ? 0x20 : 0x40);
	}
	w(s, TC_FADE + 50, 0x17, 0);
	w(s, TC_FADE + 50, 0x18, 0x0F);

	/* IF YOU TURN AROUND: ba-dum, tss */
	env(s, TC_BA, 0, 0x07, 0x00);
	ctrl(s, TC_BA, 0, 0x11);
	sweep(s, TC_BA, 0, 7, 420.0f, 170.0f);
	ctrl(s, TC_BA + 7, 0, 0x10);
	env(s, TC_DUM, 0, 0x08, 0x00);
	ctrl(s, TC_DUM, 0, 0x11);
	sweep(s, TC_DUM, 0, 9, 260.0f, 80.0f);
	ctrl(s, TC_DUM + 10, 0, 0x10);
	note(s, TC_TSS, 1, 3900.0f, 12, 0x80, 0x0A, 0x09);
}

/* ---- BEAM RUNNER's other music ----
 *
 * The theme's three voices (chords and hi-hat, filtered bass, lead), but
 * written shorter: a bar of the lead is notes of name, octave and length in
 * sixteenths ("C#54": C sharp, octave 5, 4 long), 16 sixteenths in all. */
struct tune {
	int st;                    /* frames a sixteenth */
	uint8_t lead, lead_ad, lead_sr;
	uint8_t bass[8];           /* the bass' eighths in semitones above its root, 255: silent */
	bool fast;                 /* bass in sixteenths, a snare on 2 and 4 */
	int cut, sweep;            /* the filter: lowest cutoff, how far it opens */
	const char *chords[16];    /* root, m: minor */
	const char *bar[16];
};

/* Creeping along: D minor, the bass on tiptoe, a triangle for a lead */
static const struct tune CAVE = {
	7, 0x10, 0x0A, 0x99, { 0, 255, 7, 255, 12, 255, 7, 3 }, false, 0x120, 0x100,
	{ "Dm", "Dm", "A#", "A", "Dm", "Gm", "A", "Dm", "F", "C", "Gm", "Dm", "A#", "Gm", "A", "A" },
	{ "D44F42A42G#42A46", "D54C52A42F42D46", "A#44D52F52E52D56", "C#54E52C#52A48",
	  "D44F42A42D52A46", "G44A#42D52F52D56", "E54C#52A42G42E46", "F44E42C#42D48",
	  "A54C62A52F52C56", "G54E52C52G42C56", "A#54G52D52A#42D56", "A54F52D52A48",
	  "F54D52A#42F42A#46", "G52F52D52A#42G48", "A42C#52E52G52F52E52C#54", "A52G52E52C#52A48" },
};
/* Out in the open: G major, bouncing */
static const struct tune SEA = {
	5, 0x40, 0x08, 0xA6, { 0, 12, 7, 12, 0, 12, 7, 12 }, false, 0x200, 0x180,
	{ "G", "D", "Em", "C", "G", "D", "C", "D", "Em", "Bm", "C", "G", "Am", "C", "D", "D" },
	{ "G54B52D62B52G52D54", "F#54A52D62A52F#52D54", "E53F#51G52B52E62D62B54", "C62B52A52G52E54G54",
	  "G54B52D62G62D62B54", "A52F#52A52D62F#64D64", "E62D62C62B52A52G52E54", "F#52G52A52C62B54A54",
	  "G56E52B52G52E54", "F#56D52B52F#52D54", "E52G52C62E62D62C62G54", "D62B52G52B52D68",
	  "C64A52E52A52C62E64", "D62C62B52C62G54E54", "F#52A52D62F#62A64F#64", "E62D62C62A52F#52A52D54" },
};
/* The big noise: E minor with a flat second, fast, the bass never stops */
static const struct tune BOSS = {
	4, 0x20, 0x07, 0x85, { 0, 0, 12, 0, 0, 10, 12, 1 }, true, 0x180, 0x200,
	{ "Em", "Em", "F", "Em", "G", "F", "Em", "B", "Am", "Am", "Em", "Em", "F", "F", "B", "B" },
	{ "E52E51G51E52A#52A52G52E54", "E52E51G51E52B52A#52A52G54", "F52F51A51F52C62B52A52F54", "E54B44E58",
	  "G52G51B51D62B52G52D52G54", "F52A52C62A52F52E52F54", "E52G52B52E62D62B52G54", "D#54F#54B54A54",
	  "C66B52A54E54", "A52C62E62C62A52G#52A54", "B56A52G54E54", "G52B52E62B52G52F#52E54",
	  "F54A54C64F64", "E62C62A52F52E52F52A54", "B52A52F#52D#52F#52A52B54", "D#62B52A52F#52D#52C52B44" },
};
static const struct tune *const TUNES[SD_TUNE_COUNT] = { [SD_TUNE_CAVE] = &CAVE, [SD_TUNE_SEA] = &SEA, [SD_TUNE_BOSS] = &BOSS };

/* A note's name as semitones above C; moves *n past it */
static int semi_of(const char **n)
{
	static const int8_t SEMI[] = { 9, 11, 0, 2, 4, 5, 7 };   /* A B C D E F G */
	int k = SEMI[*(*n)++ - 'A'];
	if (**n == '#') {
		k++;
		(*n)++;
	}
	return k;
}

static void tune_seq(struct seq *s, const struct tune *t)
{
	const int ST = t->st, BAR = 16 * ST, LOOP = 16 * BAR;
	w(s, 0, 0x17, 0xA2);   /* as the theme: resonance 10, the bass through the low-pass, volume 15 */
	w(s, 0, 0x18, 0x1F);
	for (int bar = 0; bar < 16; bar++) {
		int f0 = bar * BAR;
		if (!at(s, f0, f0 + BAR)) {
			continue;
		}
		const char *c = t->chords[bar];
		int root = semi_of(&c), third = *c == 'm' ? 3 : 4;
		const int arp[3] = { root, root + third, root + 7 };
		/* Bass: its root from E1 to D#2 */
		int low = 24 + root + (root < 4 ? 12 : 0), step = t->fast ? ST : 2 * ST;
		for (int k = 0; k < (t->fast ? 16 : 8); k++) {
			int f = f0 + k * step, up = t->bass[k % 8];
			if (up != 255 && at(s, f, f + step - 2)) {
				note(s, f, 1, midi_hz((float)(low + up)), step - (t->fast ? 1 : 3), 0x20, 0x08, 0x40);
			}
		}
		/* Hi-hat (or snare) on the beats, the chord between them */
		for (int b = 0; b < 4; b++) {
			int f = f0 + b * 4 * ST, a = f + 2 * ST;
			bool snare = t->fast && b % 2;
			freq(s, f, 0, snare ? 2600.0f : 7000.0f);
			env(s, f, 0, snare ? 0x05 : 0x00, 0x00);
			ctrl(s, f, 0, 0x81);
			ctrl(s, f + (snare ? 5 : 1), 0, 0x80);
			pw(s, a, 0, 0x300);
			env(s, a, 0, 0x00, 0x70);
			ctrl(s, a, 0, 0x41);
			for (int i = lo(s, a, 0); i < hi(s, a, 2 * ST - 1); i++) {
				freq(s, a + i, 0, midi_hz((float)(60 + arp[i % 3])));
			}
			ctrl(s, a + 2 * ST - 1, 0, 0x40);
		}
		/* Lead */
		int st = 0;
		for (const char *n = t->bar[bar]; *n;) {
			int m = semi_of(&n);
			m += 12 * (*n++ - '0' + 1);
			int len = *n++ - '0', f = f0 + st * ST;
			st += len;
			if (!at(s, f, f + len * ST)) {
				continue;
			}
			float h = midi_hz((float)m);
			note(s, f, 2, h, len * ST - 2, t->lead, t->lead_ad, t->lead_sr);
			if (len >= 4) {
				for (int i = lo(s, f, 8); i < hi(s, f, len * ST); i++) {
					freq(s, f + i, 2, h * (1.0f + 0.005f * sinf((float)(i - 8) * 0.8f)));
				}
			}
		}
	}
	/* The slow sweeps: lead pulse width, bass cutoff */
	for (int i = lo(s, 0, 0); i < hi(s, 0, LOOP); i++) {
		if (i % 2) {
			continue;
		}
		float ph = (float)i / (float)LOOP * TAU;
		pw(s, i, 2, 0x700 + round_half_up(0x500 * sinf(ph * 8.0f)));
		int fc = t->cut + round_half_up((float)t->sweep * (0.5f + 0.5f * sinf(ph * 4.0f)));
		w(s, i, 0x15, fc & 7);
		w(s, i, 0x16, fc >> 3);
	}
}

static void run(struct seq *s, const struct track *t)
{
	if (t->id < TR_CHIME) {
		sfx_seq(s, t->id - TR_SFX);
	} else if (t->id == TR_CHIME) {
		chime_seq(s, t->kind, t->hour);
	} else if (t->id == TR_DEMO) {
		demo_seq(s);
	} else if (t->kind == SD_TUNE_THEME) {
		theme_seq(s);
	} else {
		tune_seq(s, TUNES[t->kind]);
	}
}

/* ---- The driver ---- */

void sd_init(sd_write_fn write)
{
	out = write;
	ntracks = 0;
}

void sd_clear(void) { ntracks = 0; }

static bool any_music(void)
{
	for (int i = 0; i < ntracks; i++) {
		if (tracks[i].music) {
			return true;
		}
	}
	return false;
}

static void remove_at(int i)
{
	memmove(&tracks[i], &tracks[i + 1], (size_t)(ntracks - i - 1) * sizeof tracks[0]);
	ntracks--;
}

static int start(struct track t)
{
	struct seq s = { 0, true, 0 };
	run(&s, &t);
	t.last = s.last;
	t.frame = 0;
	bool reset_global = false;
	for (int i = 0; i < ntracks;) {
		const struct track *o = &tracks[i];
		bool drop;
		if (t.music) {
			drop = o->music || o->global;
		} else if (o->music && !t.global) {
			drop = false;
		} else {
			drop = (o->voices & t.voices) != 0;
			if (drop && (o->global || o->music)) {
				reset_global = true;
			}
		}
		if (drop) {
			remove_at(i);
		} else {
			i++;
		}
	}
	cur_music = false;
	if (reset_global && !t.global) {
		put(0x17, 0);
		put(0x18, 0x0F);
	}
	if (!t.music && any_music()) {   /* gate off, so the effect starts with a fresh attack */
		for (int v = 0; v < 3; v++) {
			if (t.voices >> v & 1) {
				put((uint8_t)(v * 7 + 4), 0);
			}
		}
	}
	if (ntracks == MAX_TRACKS) {
		remove_at(0);
	}
	tracks[ntracks++] = t;
	return t.voices;
}

int sd_sfx(int e)
{
	if (e < 0 || e >= SD_SFX_COUNT) {
		return -1;
	}
	struct seq s = { -1, false, 0 };
	struct track t = { (uint8_t)(TR_SFX + e), 0, 0, 0, false, false, 0, 0, 0 };
	t.global = e == SD_SFX_TRAILER;   /* it has the filter and the volume */
	t.voices = (uint8_t)sfx_seq(&s, e);   /* frame -1: nothing written, just the voices */
	return start(t);
}

static const char *const NAMES[SD_SFX_COUNT] = { "start", "shot", "explode", "bigboom", "shield", "wave", "jump",
						 "ring", "stomp", "spring", "die", "check", "clear", "squish", "trailer",
						 "life", "crumble", "boss" };

const char *sd_sfx_name(int e) { return e >= 0 && e < SD_SFX_COUNT ? NAMES[e] : ""; }

int sd_sfx_by_name(const char *name)
{
	for (int e = 0; e < SD_SFX_COUNT; e++) {
		if (!strcmp(name, NAMES[e])) {
			return e;
		}
	}
	return -1;
}

int sd_chime(int kind, int hour)
{
	struct track t = { TR_CHIME, (uint8_t)kind, (uint8_t)hour, 7, false, true, 0, 0, 0 };
	return start(t);
}

int sd_demo(void)
{
	struct track t = { TR_DEMO, 0, 0, 7, false, true, DEMO_LOOP, 0, 0 };
	return start(t);
}

int sd_music(int tune)
{
	if (tune < 0 || tune >= SD_TUNE_COUNT) {
		tune = SD_TUNE_THEME;
	}
	int loop = tune == SD_TUNE_THEME ? THEME_LOOP : 256 * TUNES[tune]->st;
	struct track t = { TR_THEME, (uint8_t)tune, 0, 7, true, false, loop, 0, 0 };
	return start(t);
}

void sd_stop_music(void)
{
	if (!any_music()) {
		return;
	}
	for (int i = 0; i < ntracks;) {
		if (tracks[i].music) {
			remove_at(i);
		} else {
			i++;
		}
	}
	cur_music = false;
	for (int v = 0; v < 3; v++) {
		put((uint8_t)(v * 7 + 4), 0);
	}
	put(0x17, 0);
	put(0x18, 0x0F);
}

void sd_stop(void)
{
	ntracks = 0;
	cur_music = false;
	for (int v = 0; v < 3; v++) {
		put((uint8_t)(v * 7 + 4), 0);
	}
	put(0x17, 0);
	put(0x18, 0x0F);
}

void sd_tick(void)
{
	busy = 0;
	for (int i = 0; i < ntracks; i++) {
		if (!tracks[i].music) {
			busy |= tracks[i].voices;
		}
	}
	for (int i = 0; i < ntracks; i++) {
		struct track *t = &tracks[i];
		struct seq s = { t->frame, false, 0 };
		cur_music = t->music;
		run(&s, t);
		t->frame++;
		if (t->loop && t->frame >= t->loop) {
			t->frame = 0;
		}
	}
	cur_music = false;
	for (int i = 0; i < ntracks;) {
		if (!tracks[i].loop && tracks[i].frame > tracks[i].last) {
			remove_at(i);
		} else {
			i++;
		}
	}
}

int sd_tracks(void) { return ntracks; }

int sd_voices(void)
{
	int m = 0;
	for (int i = 0; i < ntracks; i++) {
		m |= tracks[i].voices;
	}
	return m;
}

bool sd_music_on(void) { return any_music(); }
