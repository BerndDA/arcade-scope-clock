/* svoices.h */
#include "svoices.h"

#include <math.h>
#include <string.h>
#ifdef __ARM_FEATURE_DSP
#include <arm_acle.h>
#endif

#define WINDOW 400
#define LONGEST (SVOICES_WAVE - WINDOW)
#define SHORTEST 6

static uint32_t word(const uint8_t *ram, uint32_t a) { return ram[a & 0xFFFF] | (uint32_t)ram[(a + 1) & 0xFFFF] << 8; }

/* The sample as it sounds when it is held: n values from its loop, round and round, or some way into one without.
 * Not unpacked from its begin, which takes long: the filters forget what was before within a few blocks. Returns how many */
static int decode(const uint8_t *ram, uint32_t at, uint32_t loop, int16_t *to, int n)
{
	int32_t old = 0, older = 0;
	uint32_t a = at;
	int all = 1, skip = 8;

	while (!(ram[a & 0xFFFF] & 1) && all < 7282) { a += 9; all++; }
	if (ram[a & 0xFFFF] & 2) { a = loop; skip = 4; }
	else a = at;

	int k = 0;
	for (int blocks = 0; blocks < 200; blocks++) {
		const uint8_t head = ram[a & 0xFFFF];
		const int shift = head >> 4;
		const bool keep = blocks >= skip;
		for (int i = 0; i < 16; i++) {
			const uint8_t b = ram[(a + 1 + (uint32_t)i / 2) & 0xFFFF];
			int32_t s = (int8_t)(i & 1 ? b << 4 : b & 0xF0) >> 4;
			s = shift <= 12 ? (s * (1 << shift)) >> 1 : (s >> 3) * 4096;
			switch (head >> 2 & 3) {
			case 1: s += old + (-old >> 4); break;
			case 2: s += 2 * old + ((-3 * old) >> 5) - older + (older >> 4); break;
			case 3: s += 2 * old + ((-13 * old) >> 6) - older + ((3 * older) >> 4); break;
			}
			s = s < -0x8000 ? -0x8000 : s > 0x7FFF ? 0x7FFF : s;
			older = old;
			old = (int16_t)(s * 2) >> 1;
			if (keep) { to[k++] = (int16_t)old; if (k == n) return n; }
		}
		if (head & 1) {
			if (!(head & 2)) return k;
			a = loop;
		} else a += 9;
	}
	return 0;
}

static int64_t product(const int16_t *a, const int16_t *b)
{
	int64_t sum = 0;
#ifdef __ARM_FEATURE_DSP        /* the Pico: two at once */
	for (int i = 0; i < WINDOW; i += 4, a += 4, b += 4) {
		int32_t p, q, r, t;     /* (one by one: as arrays they went over the stack) */
		memcpy(&p, a, 4);
		memcpy(&q, b, 4);
		memcpy(&r, a + 2, 4);
		memcpy(&t, b + 2, 4);
		sum = __smlald((int16x2_t)p, (int16x2_t)q, sum);
		sum = __smlald((int16x2_t)r, (int16x2_t)t, sum);
	}
#else
	for (int i = 0; i < WINDOW; i++) sum += a[i] * b[i];
#endif
	return sum;
}

/* Its period: the first shift by which it is nearly as like itself as by any (McLeod's method) */
static float period(const int16_t *w, int n)
{
	static float like[LONGEST + 1];
	const int most = n - WINDOW < LONGEST ? n - WINDOW : LONGEST;
	float best = 0.0f;

	if (most < 2 * SHORTEST) return 0.0f;
	int64_t first = 0, second = 0;  /* the energy in the window, and in the shifted one */
	for (int i = 0; i < WINDOW; i++) { first += w[i] * w[i]; second += w[i + SHORTEST - 1] * w[i + SHORTEST - 1]; }
	for (int lag = SHORTEST - 1; lag <= most; lag++) {
		const int64_t same = product(w, w + lag);
		like[lag] = first + second ? 2.0f * (float)same / (float)(first + second) : 0.0f;
		if (lag < most) second += w[lag + WINDOW] * w[lag + WINDOW] - w[lag] * w[lag];
	}
	bool below = false;             /* past the first half of the wave */
	for (int k = SHORTEST; k < most; k++) {
		below |= like[k] < 0.5f;
		if (below && like[k] > like[k - 1] && like[k] >= like[k + 1] && like[k] > best) best = like[k];
	}
	if (best < 0.75f) return 0.0f;
	below = false;
	for (int k = SHORTEST; k < most; k++) {
		below |= like[k] < 0.5f;
		if (!below || like[k] < 0.9f * best || !(like[k] > like[k - 1] && like[k] >= like[k + 1])) continue;
		const float a = like[k - 1], b = like[k], c = like[k + 1], bend = a - 2.0f * b + c;
		return (float)k + (bend < 0.0f ? 0.5f * (a - c) / bend : 0.0f);
	}
	return 0.0f;
}

void svoices_start(struct svoices *s)
{
	memset(s, 0, sizeof *s);
	for (int i = 0; i < 8; i++) s->v[i].note = -1.0f;
}

static int measure(struct svoices *s, const uint8_t *ram, uint16_t at, uint16_t loop)
{
	const int n = decode(ram, at, loop, s->wave, SVOICES_WAVE);
	int32_t loud = 0;
	const int k = s->samples % SVOICES_SAMPLES;

	for (int i = 0; i < n; i++) { const int32_t x = s->wave[i] < 0 ? -s->wave[i] : s->wave[i]; if (x > loud) loud = x; }
	s->sample[k].at = at;
	s->sample[k].loop = loop;
	s->sample[k].loud = n ? (float)loud / 16384.0f : 0.5f;
	s->sample[k].period = period(s->wave, n);
	s->samples++;
	return k + 1;
}

void svoices_look(struct svoices *s, struct sdsp *chip, uint32_t t)
{
	const uint8_t *const reg = chip->reg, *const ram = chip->aram;
	bool measured = false;

	sdsp_run(chip, t);
	for (int i = 0; i < 8; i++) {
		const uint8_t *const r = reg + 16 * i;
		struct svoice *const v = &s->v[i];
		v->struck = s->struck >> i & 1;
		if (v->struck) {
			const uint32_t dir = (reg[0x5D] << 8) + 4u * r[4];
			s->key[i][0] = (uint16_t)word(ram, dir);
			s->key[i][1] = (uint16_t)word(ram, dir + 2);
			s->sounds[i] = 0;
		}
		if (!s->sounds[i] && s->key[i][0]) {
			const int n = s->samples < SVOICES_SAMPLES ? s->samples : SVOICES_SAMPLES;
			for (int k = 0; k < n; k++) if (s->sample[k].at == s->key[i][0] && s->sample[k].loop == s->key[i][1]) s->sounds[i] = (uint8_t)(k + 1);
			if (!s->sounds[i] && !measured) { s->sounds[i] = (uint8_t)measure(s, ram, s->key[i][0], s->key[i][1]); measured = true; }
		}
		const float l = fabsf((float)(int8_t)r[0]), q = fabsf((float)(int8_t)r[1]), most = l > q ? l : q;
		const float loud = s->sounds[i] ? s->sample[s->sounds[i] - 1].loud : 0.0f;
		v->level = reg[0x6C] & 0x40 ? 0.0f : (float)chip->v[i].gain / 2047.0f * most / 127.0f * loud;
		if (v->level > 1.0f) v->level = 1.0f;
		v->pan = most > 0.0f ? (q - l) / most : 0.0f;
		const float p = s->sounds[i] ? s->sample[s->sounds[i] - 1].period : 0.0f, speed = (float)((r[2] | r[3] << 8) & 0x3FFF) / 4096.0f;
		v->note = p > 0.0f && speed > 0.0f && !(reg[0x3D] >> i & 1) ? 69.0f + 12.0f * log2f(32000.0f / p * speed / 440.0f) : -1.0f;
		if (v->note < 0.0f) v->note = -1.0f;
	}
	s->struck = 0;
}
