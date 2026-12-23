/* Super Mario Kart's sound for a SID, see smksid.h */
#include "smksid.h"

#include <math.h>
#include <string.h>

enum { TRI = 0x10, SAW = 0x20, PULSE = 0x40, NOISE = 0x80 };

/* The game's one bank of samples. hz: a tone's, as recorded; wave: what it is on the SID, a pulse with its width of 4096 */
enum what { NONE, TONE, BAND, BASS, DRUM, ENGINE, RUMBLE };   /* BAND: a tone of the music, not of the effects */
static const struct { uint8_t what; float hz; uint8_t wave; uint16_t width; } bank[] = {
	[0] = {RUMBLE, 1043.0f, SAW, 0},        /* tyres: a hop, a drift */
	[1] = {RUMBLE, 780.0f, SAW, 0},         /* off the road */
	[2] = {ENGINE, 400.0f, PULSE, 0x800},   /* where its strongest partials are; a saw at the 50 Hz it has crackles */
	[3] = {TONE, 256.0f, TRI, 0},
	[4] = {DRUM, 0.0f, 0, 0},
	[5] = {DRUM, 0.0f, 0, 0},
	[6] = {DRUM, 0.0f, 0, 0},
	[7] = {TONE, 4659.0f, TRI, 0},
	[8] = {BAND, 1040.0f, PULSE, 0x400},
	[9] = {BAND, 658.0f, PULSE, 0x300},
	[10] = {TONE, 785.7f, SAW, 0},
	[11] = {BAND, 285.7f, PULSE, 0x500},
	[12] = {BASS, 256.4f, PULSE, 0x600},
	[13] = {TONE, 1333.3f, TRI, 0},
	[14] = {TONE, 666.7f, PULSE, 0x300},
	[15] = {TONE, 3400.0f, TRI, 0},
	[16] = {DRUM, 0.0f, 0, 0},
	[17] = {TONE, 1066.7f, TRI, 0},
	[18] = {RUMBLE, 692.0f, SAW, 0},
	[19] = {TONE, 1050.0f, PULSE, 0x400},
	[20] = {TONE, 2000.0f, PULSE, 0x400},
	[21] = {TONE, 1424.0f, TRI, 0},
	[22] = {DRUM, 0.0f, 0, 0},
	[23] = {TONE, 299.2f, SAW, 0},
	[24] = {TONE, 262.3f, PULSE, 0x700},
};
#define RUMBLES 0.55f   /* their level: they are long, and have the voice for themselves */
#define BANK (int)(sizeof bank / sizeof bank[0])

/* The drums: a frequency a tick, the last one stays; bit: that tick is a pulse, not noise; fall: the level from tick
 * `hold` on, 1/16 a tick. The more important one goes on */
struct drum { uint8_t sample, rank, len, n, hold, fall; uint8_t wave; uint16_t pulse; uint16_t hz[12]; };
static const struct drum drums[] = {
	{22, 5, 14, 12, 3, 16, NOISE, 0x002, {2600, 240, 1900, 2600, 2600, 2400, 2200, 2200, 2000, 2000, 1900, 1800}},   /* snare */
	{5, 4, 24, 3, 0, 5, NOISE, 0x002, {3000, 300, 2600}},                                                             /* open hi-hat */
	{6, 3, 11, 10, 7, 48, PULSE, 0xFFE, {400, 190, 140, 105, 85, 70, 60, 52, 46, 42}},                               /* bass drum */
	{4, 1, 5, 1, 0, 48, NOISE, 0, {3900}},                                                                            /* hi-hat */
	{16, 1, 6, 5, 0, 32, TRI, 0, {2500, 980, 940, 900, 880}},                                                        /* conga */
};

static uint8_t reg[25], known[25];
static bool gate[3];
static int sus[3], lead, drum, drum_t, drum_s;   /* lead: the SNES voice; -1: none */
static int turn, turn_t;                         /* whose turn it is on the third voice, a SNES voice (-1: none), and for how long */
static uint16_t gain[8];
static uint8_t rising;                           /* a bit a SNES voice: still in its attack */
static uint32_t dice;
static uint32_t ticks, slot;   /* slot: us into the tick, where the next voice's writes begin: all go out in order */
static smk_sid_emit out;
static void *out_ctx;

void smk_sid_reset(void)
{
	memset(known, 0, sizeof known);
	memset(gate, 0, sizeof gate);
	memset(gain, 0, sizeof gain);
	lead = drum = turn = -1;
	turn_t = rising = 0;
	dice = 1;
	ticks = 0;
}

static void put(uint32_t us, int r, unsigned v)
{
	v &= 0xFF;
	if (known[r] && reg[r] == v) return;
	known[r] = 1;
	reg[r] = (uint8_t)v;
	out(out_ctx, us, (uint8_t)r, (uint8_t)v);
}

/* A SID voice now: s its level, 0 to 15; start: a new note. The level follows the sample's envelope: down by the
 * sustain level, up only by a new attack. Attack, decay and release are all 0, the same rate: from a slower release
 * into attack 0 the SID's envelope counter misses its mark and goes round once, 33 ms of silence (its ADSR bug) */
static void voice(int v, float hz, int wave, int width, int s, bool start)
{
	const uint32_t us = slot;
	const int r = 7 * v;
	const unsigned f = (unsigned)fminf(65535.0f, hz * 16.777216f);

	slot += 100;
	put(us, r, f);
	put(us, r + 1, f >> 8);
	put(us, r + 2, (unsigned)width);
	put(us, r + 3, (unsigned)width >> 8);
	if (s <= 0) {
		put(us, r + 4, (unsigned)wave);
		gate[v] = false;
	} else if (start || !gate[v] || s > sus[v] + 2) {
		put(us, r + 4, (unsigned)wave);
		put(us + 40, r + 5, 0);
		put(us + 40, r + 6, (unsigned)s << 4);
		put(us + 80, r + 4, (unsigned)wave | 1);
		gate[v] = true;
		sus[v] = s;
	} else {
		if (s < sus[v]) {
			put(us, r + 6, (unsigned)s << 4);
			sus[v] = s;
		}
		put(us, r + 4, (unsigned)wave | 1);
	}
}
static void quiet(int v) { voice(v, 440.0f, PULSE, 0x400, 0, false); }

static int steps(float level)
{
	const int s = (int)lrintf(15.0f * powf(fminf(level, 42.0f) / 42.0f, 0.7f));
	return s < 0 ? 0 : s > 15 ? 15 : s;
}

struct tone { float hz, level; uint8_t wave; uint16_t width; bool on, band; int from; };
static bool same(const struct tone *a, const struct tone *b) { return fabsf(1200.0f * log2f(a->hz / b->hz)) <= 40.0f; }
static void play(int v, const struct tone *t, float k, bool start) { voice(v, t->hz, t->wave, t->width, steps(t->level * k), start); }

void smk_sid_tick(const struct smk_sound *in, smk_sid_emit emit, void *ctx)
{
	struct tone t[8], *bass = NULL, *engine = NULL, *rumble = NULL, *mel[8], *rest[3];
	int nm = 0, nr = 0;
	float top = 0.0f;

	out = emit;
	out_ctx = ctx;
	slot = 0;
	put(0, 24, 15);
	/* Once a quarter second everything is said again, a voice at a time: a lost packet heals */
	if (ticks % 16 == 0) memset(known + 7 * (ticks / 16 % 3), 0, 7);
	for (int i = 0; i < 8; i++) {
		const int s = in->v[i].sample, what = s < BANK ? bank[s].what : NONE;
		const bool on = in->keyed >> i & 1;

		/* A sample's attack ends at the full gain: struck once as loud as it will be, not again on the way up */
		if (on) rising |= (uint8_t)(1 << i);
		else if (in->v[i].gain <= gain[i]) rising &= (uint8_t)~(1 << i);
		gain[i] = on ? 0 : in->v[i].gain;
		const float level = (float)(rising >> i & 1 ? 2047 : in->v[i].gain) * (float)in->v[i].vol / 2047.0f;

		if (what == DRUM && on && in->v[i].vol > 2) {
			for (int d = 0; d < (int)(sizeof drums / sizeof drums[0]); d++) {
				if (drums[d].sample != s || (drum >= 0 && drums[d].rank < drums[drum].rank)) continue;
				drum = d;
				drum_t = 0;
				drum_s = steps((float)in->v[i].vol * 1.1f);
			}
		}
		if (what == NONE || what == DRUM || level <= 1.0f || !in->v[i].pitch) continue;
		t[i] = (struct tone){bank[s].hz * (float)in->v[i].pitch / 4096.0f, level, bank[s].wave, bank[s].width, on, what == BAND, i};
		if (what == BASS && !bass) bass = &t[i];
		else if (what == ENGINE) engine = &t[i];
		else if (what == RUMBLE) rumble = !rumble || level > rumble->level ? &t[i] : rumble;
		else {
			mel[nm++] = &t[i];
			top = fmaxf(top, level);
		}
	}

	/* The melody: the highest of the loud ones, until another takes over */
	struct tone *now = NULL, *best = NULL;
	for (int i = 0; i < nm; i++) {
		if (mel[i]->from == lead) now = mel[i];
		if (mel[i]->level > 0.4f * top && (!best || mel[i]->hz > best->hz)) best = mel[i];
	}
	if (!now || now->level < 0.25f * top || (best && best != now && best->on && best->hz > now->hz * 1.02f)) now = best;
	lead = now ? now->from : -1;
	if (now) play(1, now, 1.0f, now->on);
	else quiet(1);

	/* The rest: the loudest three other notes, from low to high */
	for (int i = 1; i < nm; i++)
		for (int j = i; j > 0 && mel[j]->level > mel[j - 1]->level; j--) { struct tone *x = mel[j]; mel[j] = mel[j - 1]; mel[j - 1] = x; }
	for (int i = 0; i < nm && nr < 3; i++) {
		bool use = mel[i] != now && !(now && same(mel[i], now));
		for (int j = 0; j < nr; j++) use = use && !same(mel[i], rest[j]);
		if (use) rest[nr++] = mel[i];
	}
	for (int i = 1; i < nr; i++)
		for (int j = i; j > 0 && rest[j]->hz < rest[j - 1]->hz; j--) { struct tone *x = rest[j]; rest[j] = rest[j - 1]; rest[j - 1] = x; }

	/* The bass; without one the lowest of the rest */
	struct tone **r = rest;
	if (bass) play(0, bass, 1.15f, bass->on);
	else if (nr) {
		play(0, r[0], 0.9f, r[0]->on);
		r++;
		nr--;
	} else quiet(0);

	/* The third voice: a drum; tyres; else the rest in turn, 20 ms each, a new note at once, or the engine: over it only
	 * the effects, no chords (in turn with them it only rattled). Those in turn share one level, the loudest one's: a
	 * level each would be a new attack at every turn, each a click at full volume */
	struct tone *step[4], *x = NULL;
	int n = 0, level = 0;
	bool start = false;
	if (rumble) step[n++] = rumble;
	else {
		for (int i = 0; i < nr; i++) if (!engine || !r[i]->band) step[n++] = r[i];
		if (engine && !n) step[n++] = engine;
	}
	for (int i = 0; i < n; i++) {
		const int s = steps(step[i]->level * (step[i] == engine ? 1.0f : step[i] == rumble ? RUMBLES : 0.8f));
		if (s > level) level = s;
		if (step[i]->on && step[i] != rumble) {
			start = true;
			turn = step[i]->from;
			turn_t = 0;
		}
	}
	for (int i = 0; i < n; i++) {
		if (step[i]->from != turn) continue;
		x = step[turn_t >= 4 ? (i + 1) % n : i];
		if (turn_t >= 4) turn_t = 0;
	}
	if (!x && n) {
		x = step[0];
		turn_t = 0;
	}
	turn = x ? x->from : -1;
	turn_t++;
	if (drum >= 0) {
		const struct drum *d = &drums[drum];
		const int i = drum_t < d->n ? drum_t : d->n - 1, wave = i == 0 ? NOISE : d->pulse >> (i < 12 ? i : 11) & 1 ? PULSE : d->wave;
		const int s = drum_s - (drum_t > d->hold ? (drum_t - d->hold) * d->fall / 16 : 0);
		/* not below what comes after it, which then goes on without an attack */
		voice(2, d->hz[i], wave, 0x800, s > level ? s : level > 0 ? level : 1, drum_t == 0);
		if (++drum_t >= d->len) drum = -1;
	} else if (x) {
		float hz = x->hz;
		if (x == rumble) {
			/* a band of noise around a tone; the SID's own noise is as wide as it is high, and that low it crackles:
			 * so a tone that trembles */
			dice = dice * 1664525u + 1013904223u;
			hz *= 1.0f + (in->v[x->from].sample == 0 ? 0.06f : 0.2f) * ((float)(dice >> 16) / 32768.0f - 1.0f);
		}
		voice(2, hz, x->wave, x->width, level, start);
	} else quiet(2);
	ticks++;
}
