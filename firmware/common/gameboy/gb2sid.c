/* The Game Boy's sound on a SID, see gb2sid.h */
#include "gb2sid.h"

#include <math.h>
#include <string.h>

#define PULSE 0x40
#define NOISE 0x80
#define SAW 0x20
#define TRI 0x10

#define STEP (GB2SID_HZ / 512)
#define DRUM_HEARD (GB2SID_HZ / 1000 * 40)   /* so long a drum keeps its voice from a new note */

/* The registers from $FF10 on */
#define DUTY(k) (5 * (k) + 1)
#define ENV(k) (5 * (k) + 2)
#define LOW(k) (5 * (k) + 3)
#define HIGH(k) (5 * (k) + 4)
#define WAVE_DAC 0x0A
#define WAVE_VOL 0x0C
#define VOLUME 0x14
#define ROUTE 0x15
#define POWER 0x16
#define WAVE_RAM 0x20

static void put(struct gb2sid *t, uint32_t at, int reg, uint8_t val, bool force)
{
	if (!force && t->sid[reg] == val) return;
	t->sid[reg] = val;
	t->writes++;
	t->emit(t->ctx, at, (uint8_t)reg, val);
}

/* ---- the wave channel's 32 samples as a SID waveform: the one whose first harmonics are most alike */

#define HARMONICS 8

static void fit_wave(struct gb2sid *t)
{
	static const struct { uint8_t wave; float duty, rms; } shape[] = {
		{TRI, 0.0f, 0.577f}, {SAW, 0.0f, 0.577f}, {PULSE, 0.5f, 1.0f}, {PULSE, 0.25f, 0.866f}, {PULSE, 0.125f, 0.661f},
	};
	float x[32], h[HARMONICS + 1], mean = 0.0f, power = 0.0f, best = -1.0f;

	for (int i = 0; i < 32; i++) {
		const uint8_t b = t->gb[WAVE_RAM + i / 2];
		x[i] = (float)(i & 1 ? b & 15 : b >> 4) / 7.5f;
		mean += x[i] / 32.0f;
	}
	for (int i = 0; i < 32; i++) power += (x[i] - mean) * (x[i] - mean) / 32.0f;
	for (int k = 1; k <= HARMONICS; k++) {
		float re = 0.0f, im = 0.0f;
		for (int i = 0; i < 32; i++) {
			const float a = (float)(k * i % 32) * (6.2831853f / 32.0f);
			re += x[i] * cosf(a);
			im += x[i] * sinf(a);
		}
		h[k] = sqrtf(re * re + im * im);
	}
	for (int s = 0; s < 5; s++)
		for (int mul = 1; mul <= 2; mul++) {   /* (a wave that is there twice sounds an octave up) */
			float dot = 0.0f, a2 = 1e-9f, b2 = 1e-9f;
			for (int k = 1; k <= HARMONICS; k++) {
				const int n = k / mul;
				float w = 0.0f;
				if (k % mul == 0) w = shape[s].wave == TRI ? (n & 1 ? 1.0f / (float)(n * n) : 0.0f) : shape[s].wave == SAW ? 1.0f / (float)n
				                    : fabsf(sinf(3.1415927f * (float)n * shape[s].duty)) / (float)n;
				dot += w * h[k];
				a2 += w * w;
				b2 += h[k] * h[k];
			}
			const float alike = dot / sqrtf(a2 * b2);
			if (alike <= best) continue;
			best = alike;
			t->wave = shape[s].wave;
			t->wave_pw = (uint16_t)(shape[s].duty * 4096.0f);
			t->wave_mul = (uint8_t)mul;
			t->wave_gain = sqrtf(power) / shape[s].rms;
		}
	t->wave_new = false;
}

/* ---- a channel's sound */

static bool power(const struct gb2sid *t) { return t->gb[POWER] & 0x80; }

/* 0 to 15, as the SID's sustain */
static uint8_t level(struct gb2sid *t, int k)
{
	const struct gb2sid_channel *c = &t->ch[k];

	if (!power(t) || !c->on || !((t->gb[ROUTE] >> k | t->gb[ROUTE] >> (k + 4)) & 1)) return 0;
	if (k < 2) return c->vol;
	float l;
	if (k == 2) {
		static const float part[4] = {0.0f, 1.0f, 0.5f, 0.25f};
		if (t->wave_new) fit_wave(t);
		l = 15.0f * part[t->gb[WAVE_VOL] >> 5 & 3] * t->wave_gain;
	} else {                             /* much of a fast noise is above what one hears: less of the SID's slower one */
		const uint8_t r = t->gb[LOW(3)];
		const float hz = 524288.0f / (r & 7 ? 2.0f * (float)(r & 7) : 1.0f) / (float)(1u << (r >> 4));
		l = (float)c->vol * (hz > t->noise_max ? sqrtf(t->noise_max / hz) : 1.0f);
	}
	if (l <= 0.0f) return 0;
	return l < 1.0f ? 1 : l > 15.0f ? 15 : (uint8_t)(l + 0.5f);
}

static void gate_off(struct gb2sid *t, int v, uint32_t at)
{
	if (t->v[v].gate) put(t, at, 7 * v + 4, t->sid[7 * v + 4] & 0xFE, false);
	t->v[v].gate = false;
	t->v[v].level = 0;
}

/* The SID's attack for a rise that takes so many ms */
static uint8_t attack(float ms)
{
	static const uint16_t rate[16] = {2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000};
	uint8_t a = 0;
	while (a < 15 && (float)rate[a] * (float)rate[a + 1] < ms * ms) a++;
	return a;
}

/* Voice v plays channel k as it is now; start: a new note */
static void play(struct gb2sid *t, int v, int k, uint32_t at, bool start)
{
	const struct gb2sid_channel *c = &t->ch[k];
	const bool rises = k != 2 && c->up && c->pace && c->on && (start || t->v[v].rising);
	uint8_t l = level(t, k), wave = PULSE;
	uint16_t fn, pw = 0x800;

	if (rises && power(t)) l = 15;       /* the attack goes there by itself */
	if (!l) {
		gate_off(t, v, at);
		return;
	}
	float f;
	if (k == 3) {
		const uint8_t r = t->gb[LOW(3)];
		f = 524288.0f / (r & 7 ? 2.0f * (float)(r & 7) : 1.0f) / (float)(1u << (r >> 4)) / t->noise_max * 65535.0f;
		wave = NOISE;
	} else {
		static const uint16_t duty[4] = {0x200, 0x400, 0x800, 0xC00};
		const int n = 2048 - (t->gb[LOW(k)] | (t->gb[HIGH(k)] & 7) << 8);
		f = (k == 2 ? 65536.0f * (float)t->wave_mul : 131072.0f) / (float)n * t->fn_hz;
		while (f > 65535.0f) f *= 0.5f;  /* above the SID's range: an octave down */
		pw = k == 2 ? t->wave_pw : duty[t->gb[DUTY(k)] >> 6];
		if (k == 2) wave = t->wave;
	}
	fn = f > 65535.0f ? 65535 : (uint16_t)(f + 0.5f);

	/* A volume can go down in a note, not up: that takes a new attack */
	const bool again = !t->v[v].gate || (t->sid[7 * v + 4] & 0xF0) != wave || (start && (rises || t->v[v].rising)) || l > t->v[v].level;
	if (again && t->v[v].gate) gate_off(t, v, at);
	put(t, at, 7 * v, (uint8_t)fn, false);
	put(t, at, 7 * v + 1, (uint8_t)(fn >> 8), false);
	if (wave == PULSE) {
		put(t, at, 7 * v + 2, (uint8_t)pw, false);
		put(t, at, 7 * v + 3, (uint8_t)(pw >> 8), false);
	}
	if (again) {
		t->v[v].rising = rises;
		put(t, at, 7 * v + 5, rises ? (uint8_t)(attack((float)(15 - c->vol) * (float)c->pace * (1000.0f / 64.0f)) << 4) : 0, false);
	}
	put(t, at, 7 * v + 6, (uint8_t)(l << 4), false);
	if (again) put(t, at, 7 * v + 4, wave | 1, true);
	t->v[v].gate = true;
	t->v[v].level = l;
}

/* ---- the drum's voice */

static int silent_voice(struct gb2sid *t)
{
	for (int v = 0; v < 3; v++) if (v != t->drum && !level(t, v)) return v;
	return -1;
}

static void drum_ends(struct gb2sid *t, uint32_t at)
{
	const int v = t->drum;

	if (v < 0) return;
	gate_off(t, v, at);
	t->drum = -1;
	play(t, v, v, at, false);
}

static void show(struct gb2sid *t, int k, uint32_t at, bool start)
{
	if (k < 3) {
		if (t->drum == k) {              /* the noise has its voice */
			if (!start || !level(t, k) || at - t->ch[3].since < DRUM_HEARD) return;
			gate_off(t, k, at);
			t->drum = (int8_t)silent_voice(t);   /* it goes on there, or it's over */
			if (t->drum >= 0) play(t, t->drum, 3, at, true);
			else t->drum_over = true;
		}
		play(t, k, k, at, start);
		return;
	}
	if (start) {
		t->drum_over = false;
		t->drums++;
	}
	if (!level(t, 3) && !(t->ch[3].on && t->ch[3].up && t->ch[3].pace)) {
		drum_ends(t, at);
		return;
	}
	if (t->drum_over) return;
	if (t->drum < 0) {
		int v = silent_voice(t);
		if (v < 0) {                     /* the quieter pulse, or the one whose note is older; not the bass */
			const uint8_t a = level(t, 0), b = level(t, 1);
			v = a != b ? a > b : (int32_t)(t->ch[1].since - t->ch[0].since) < 0;
			t->borrowed++;
		}
		gate_off(t, v, at);
		t->drum = (int8_t)v;
		start = true;
	}
	play(t, t->drum, 3, at, start);
}

/* ---- the chip's own clockwork */

static uint16_t swept(const struct gb2sid *t)
{
	const uint8_t r = t->gb[0];
	const uint16_t d = t->sweep.freq >> (r & 7);
	return r & 8 ? (uint16_t)(t->sweep.freq - d) : (uint16_t)(t->sweep.freq + d);
}

static void step(struct gb2sid *t, uint32_t at)
{
	const uint8_t n = t->step++ & 7;

	if (!(n & 1))
		for (int k = 0; k < 4; k++) {
			struct gb2sid_channel *c = &t->ch[k];
			if (!c->timed || !c->len || --c->len) continue;
			if (!c->on) continue;
			c->on = false;
			show(t, k, at, false);
		}
	if ((n & 3) == 2 && t->sweep.on && t->ch[0].on && t->sweep.wait && !--t->sweep.wait) {
		const uint8_t pace = t->gb[0] >> 4 & 7;
		t->sweep.wait = pace ? pace : 8;
		if (pace) {
			const uint16_t f = swept(t);
			if (f > 2047) t->ch[0].on = false;
			else if (t->gb[0] & 7) {
				t->sweep.freq = f;
				t->gb[LOW(0)] = (uint8_t)f;
				t->gb[HIGH(0)] = (uint8_t)((t->gb[HIGH(0)] & 0xF8) | f >> 8);
				if (swept(t) > 2047) t->ch[0].on = false;
			}
			show(t, 0, at, false);
		}
	}
	if (n == 7)
		for (int k = 0; k < 4; k++) {
			struct gb2sid_channel *c = &t->ch[k];
			if (k == 2 || !c->on || !c->pace || --c->wait) continue;
			c->wait = c->pace;
			if (c->up ? c->vol == 15 : !c->vol) continue;
			c->vol = (uint8_t)(c->vol + (c->up ? 1 : -1));
			show(t, k, at, false);
		}
}

void gb2sid_tick(struct gb2sid *t, uint32_t at)
{
	while ((int32_t)(at - t->next) >= 0) {
		if (power(t)) step(t, t->next);
		t->next += STEP;
	}
}

static void start(struct gb2sid *t, int k, uint32_t at)
{
	struct gb2sid_channel *c = &t->ch[k];

	c->on = c->dac;
	if (!c->len) c->len = k == 2 ? 256 : 64;
	if (k != 2) {
		const uint8_t e = t->gb[ENV(k)];
		c->vol = e >> 4;
		c->up = e & 8;
		c->pace = c->wait = e & 7;
	}
	if (k == 0) {
		const uint8_t r = t->gb[0], pace = r >> 4 & 7;
		t->sweep.freq = (uint16_t)(t->gb[LOW(0)] | (t->gb[HIGH(0)] & 7) << 8);
		t->sweep.wait = pace ? pace : 8;
		t->sweep.on = pace || (r & 7);
		if ((r & 7) && swept(t) > 2047) c->on = false;
	}
	c->since = at;
	show(t, k, at, true);
}

void gb2sid_write(struct gb2sid *t, int reg, uint8_t val, uint32_t at)
{
	if (reg < 0 || reg >= 0x30) return;
	gb2sid_tick(t, at);
	if (reg >= WAVE_RAM) {
		if (t->gb[reg] != val) t->wave_new = true;   /* (heard from the next note on) */
		t->gb[reg] = val;
		return;
	}
	if (reg == POWER) {
		if (!(val & 0x80) && power(t)) {
			memset(t->gb, 0, POWER);
			memset(t->ch, 0, sizeof t->ch);
			t->sweep.on = false;
			t->drum = -1;
			for (int v = 0; v < 3; v++) gate_off(t, v, at);
		}
		t->gb[POWER] = val & 0x80;
		return;
	}
	if (!power(t)) return;
	t->gb[reg] = val;
	if (reg == VOLUME) {                 /* the louder side */
		const uint8_t a = val & 7, b = val >> 4 & 7;
		put(t, at, 0x18, (uint8_t)(2 * (a > b ? a : b) + 1), false);
		return;
	}
	if (reg == ROUTE) {
		for (int k = 0; k < 4; k++) show(t, k, at, false);
		return;
	}
	if (reg > ROUTE) return;
	const int k = reg / 5;
	struct gb2sid_channel *c = &t->ch[k];
	switch (reg % 5) {
	case 0:
		if (reg != WAVE_DAC) return;     /* (the sweep's: from its next step on) */
		c->dac = val & 0x80;
		if (!c->dac) c->on = false;
		break;
	case 1:
		c->len = k == 2 ? (uint16_t)(256 - val) : (uint16_t)(64 - (val & 63));
		if (k >= 2) return;
		break;
	case 2:
		if (k == 2) break;
		c->dac = val & 0xF8;
		if (c->dac) return;              /* the envelope: from the next note on */
		c->on = false;
		break;
	case 3:
		break;
	case 4:
		c->timed = val & 0x40;
		if (val & 0x80) {
			start(t, k, at);
			return;
		}
		if (k == 3) return;
		break;
	}
	show(t, k, at, false);
}

uint8_t gb2sid_read(struct gb2sid *t, int reg, uint32_t at)
{
	static const uint8_t ones[0x17] = {              /* the bits that can't be read */
		0x80, 0x3F, 0x00, 0xFF, 0xBF, 0xFF, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF, 0x9F, 0xFF, 0xBF,
		0xFF, 0xFF, 0x00, 0x00, 0xBF, 0x00, 0x00, 0x70,
	};
	if (reg < 0 || reg >= 0x30) return 0xFF;
	if (reg >= WAVE_RAM) return t->gb[reg];
	if (reg > POWER) return 0xFF;
	if (reg == POWER) {
		gb2sid_tick(t, at);
		uint8_t v = t->gb[POWER] | 0x70;
		for (int k = 0; k < 4; k++) v |= (uint8_t)(t->ch[k].on << k);
		return v;
	}
	return t->gb[reg] | ones[reg];
}

void gb2sid_resend(struct gb2sid *t, uint32_t at)
{
	for (int reg = 0x15; reg <= 0x18; reg++) put(t, at, reg, t->sid[reg], true);
	for (int v = 0; v < 3; v++) {
		for (int k = 0; k < 7; k++) if (k != 4) put(t, at, 7 * v + k, t->sid[7 * v + k], true);
		put(t, at, 7 * v + 4, t->sid[7 * v + 4], true);   /* the gate last */
	}
}

void gb2sid_init(struct gb2sid *t, uint32_t sid_hz, gb2sid_emit emit, void *ctx, uint32_t at)
{
	memset(t, 0, sizeof *t);
	t->fn_hz = 16777216.0f / (float)sid_hz;
	t->noise_max = (float)sid_hz / 16.0f;   /* its shift register steps with the oscillator's bit 19 */
	t->emit = emit;
	t->ctx = ctx;
	t->drum = -1;
	t->next = at + STEP;
	t->wave_new = true;
	t->gb[VOLUME] = 0x77;                /* as the boot ROM leaves them */
	t->gb[ROUTE] = 0xF3;
	t->gb[POWER] = 0x80;
	t->sid[0x18] = 0x0F;
	gb2sid_resend(t, at);
}
