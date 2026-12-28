/*
 * The Sound scene: what the SID plays, drawn only from what the firmware
 * knows (the registers it wrote, an envelope model, the volume nibble's
 * samples for a digi). See scope.h.
 */
#include "scope.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define SID_CLOCK 985248.0f
#define NBANDS 16

static const char *const NOTE_NAMES[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static float bands[NBANDS];

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

static float sid_hz(const uint8_t *r, int v)
{
	return (float)(r[v * 7] | r[v * 7 + 1] << 8) * SID_CLOCK / 16777216.0f;
}

static float cutoff_hz(const struct scope_sound *snd)
{
	const uint8_t *r = snd->regs;
	int fc = (r[0x15] & 7) | r[0x16] << 3;
	return snd->chip8580 ? 30.0f + (float)fc * 5.8f : 220.0f + 11000.0f * powf((float)fc / 2047.0f, 1.8f);
}

static float filter_gain(const struct scope_sound *snd, float f)
{
	uint8_t m = snd->regs[0x18];
	float x = f / cutoff_hz(snd), g = 0.0f;
	if (m & 0x10) {
		g += 1.0f / (1.0f + x * x);
	}
	if (m & 0x20) {
		g += x / (1.0f + x * x);
	}
	if (m & 0x40) {
		g += x * x / (1.0f + x * x);
	}
	return g;
}

/* Combined waveforms AND their bits; min() is close enough for a picture */
static float wave_val(uint8_t c, float ph, float pw)
{
	float w = 1.0f;
	bool any = false;
	if (c & 0x10) {
		w = fminf(w, ph < 0.5f ? 2.0f * ph : 2.0f - 2.0f * ph);
		any = true;
	}
	if (c & 0x20) {
		w = fminf(w, ph);
		any = true;
	}
	if (c & 0x40) {
		w = fminf(w, ph >= pw ? 1.0f : 0.0f);
		any = true;
	}
	if (c & 0x80) {
		w = fminf(w, scope_randf());
		any = true;
	}
	return any ? w * 2.0f - 1.0f : 0.0f;
}

/* Strength of harmonic n */
static float harmonic(uint8_t c, int n, float pw)
{
	float a = 0.0f, fn = (float)n;
	if (c & 0x10) {
		a = fmaxf(a, n % 2 ? 1.0f / (fn * fn) : 0.0f);
	}
	if (c & 0x20) {
		a = fmaxf(a, 1.0f / fn);
	}
	if (c & 0x40) {
		a = fmaxf(a, fabsf(sinf(3.14159265f * fn * pw)) / fn);
	}
	return a;
}

/* See scope.h */
void scope_text_clean(char *out, size_t size, const char *s, int max)
{
	size_t o = 0;
	int n = 0;
	bool space = false;
	while (*s && n < max) {
		const char *start = s;
		uint32_t cp = scope_utf8_next(&s);
		bool ok = cp != ' ' && scope_font_has(cp);
		if (!ok) {
			space = n > 0;
			continue;
		}
		if (space) {
			if (o + 1 >= size) {
				break;
			}
			out[o++] = ' ';
			n++;
			space = false;
		}
		size_t len = (size_t)(s - start);
		if (n >= max || o + len >= size) {
			break;
		}
		memcpy(out + o, start, len);
		o += len;
		n++;
	}
	out[o] = 0;
}

static void wave_name(char *out, size_t size, uint8_t c)
{
	static const char *const N[] = { "TRI", "SAW", "PUL", "NOI" };
	out[0] = 0;
	for (int i = 0; i < 4; i++) {
		if (c & (0x10 << i)) {
			if (out[0]) {
				strncat(out, "+", size - strlen(out) - 1);
			}
			strncat(out, N[i], size - strlen(out) - 1);
		}
	}
}

struct voice {
	uint8_t c;
	float hz, pw, e;
	bool filt, muted;
};

void scope_scene_sound(struct scope_dl *dl, const struct scope_sound *snd, float dt)
{
	if (!snd->on) {
		scope_text(dl, "SID", 0.0f, 0.3f, 0.32f);
		scope_text(dl, "SOUND OFF", 0.0f, -0.12f, 0.11f);
		scope_text(dl, snd->hint, 0.0f, -0.36f, 0.08f);
		return;
	}
	/* Half its width; a scope's screen has room for longer and larger texts */
	const float side = scope_dl_reach(dl, 0.85f), most = 2.0f * side;
	const bool wide = side > 1.0f;
	const uint8_t *r = snd->regs;
	float vol = (float)(r[0x18] & 15) / 15.0f;
	char txt[80];
	if (snd->mode == SCOPE_SND_TUNE) {
		scope_text_clean(txt, sizeof txt, snd->name, wide ? 32 : 22);
		float h = wide ? 0.095f : 0.08f, w = scope_text_width(txt, h);
		scope_text(dl, txt, 0.0f, 0.9f, wide && w > most ? h * most / w : h);
		scope_text_clean(txt, sizeof txt, snd->author, wide ? 36 : 26);
		h = wide ? 0.07f : 0.06f;
		w = scope_text_width(txt, h);
		scope_text(dl, txt, 0.0f, wide ? 0.765f : 0.78f, wide && w > most ? h * most / w : h);
	} else {
		scope_text(dl, snd->mode == SCOPE_SND_DRIVER ? "CLOCK SOUND DRIVER" : "SID IDLE", 0.0f, 0.86f, 0.09f);
	}

	struct voice v[3], *act[3];
	int nact = 0;
	for (int i = 0; i < 3; i++) {
		v[i].c = r[i * 7 + 4];
		v[i].hz = sid_hz(r, i);
		v[i].pw = (float)(r[i * 7 + 2] | (r[i * 7 + 3] & 15) << 8) / 4096.0f;
		v[i].e = snd->env[i] / 255.0f * vol;
		v[i].filt = r[0x17] >> i & 1;
		v[i].muted = i == 2 && (r[0x18] & 0x80) && !(r[0x17] & 4);
		if (v[i].e > 0.02f && (v[i].c & 0xF0) && v[i].hz > 15.0f && !v[i].muted) {
			act[nact++] = &v[i];
		}
	}

	/* A digi: samples written to the volume register */
	float digi[256];
	int nd = snd->digi_n > 256 ? 256 : snd->digi_n;
	if (nd > 0) {
		int lo = 15, hi = 0, sum = 0;
		for (int k = 0; k < nd; k++) {
			int x = snd->digi[k];
			lo = x < lo ? x : lo;
			hi = x > hi ? x : hi;
			sum += x;
		}
		/* A 2-bit digi fills the height too */
		float mid = (float)sum / (float)nd, half = fmaxf(1.5f, (float)(hi - lo) / 2.0f);
		for (int k = 0; k < nd; k++) {
			digi[k] = ((float)snd->digi[k] - mid) / half;
		}
		/* Drawn on its own, or faintly over the voices' waveform */
		const int N = 64;
		float px = 0.0f, py = 0.0f;
		dl->bright = nact ? 0.35f : 1.0f;
		for (int k = 0; k <= N; k++) {
			int j = (int)floorf((float)k / (float)N * (float)(nd - 1) + 0.5f);
			float X = -side + 2.0f * side * (float)k / (float)N, Y = 0.47f + 0.2f * digi[j < nd - 1 ? j : nd - 1];
			if (k) {
				scope_line(dl, px, py, X, Y);
			}
			px = X;
			py = Y;
		}
		dl->bright = 1.0f;
		scope_text(dl, "DIGI", 0.0f, -0.37f, 0.06f);
	}

	/* Waveform, rebuilt from the registers; two periods of the lowest voice, so it stands still */
	if (nact) {
		float lowest = act[0]->hz, norm = 0.0f;
		for (int i = 0; i < nact; i++) {
			lowest = fminf(lowest, act[i]->hz);
			norm += act[i]->e;
		}
		float win = clampf(2.0f / lowest, 0.002f, 0.025f);
		norm = fmaxf(1.0f, norm);
		const int N = 64;
		float px = 0.0f, py = 0.0f;
		for (int k = 0; k <= N; k++) {
			float t = (float)k / (float)N * win, s = 0.0f;
			for (int i = 0; i < nact; i++) {
				s += act[i]->e * wave_val(act[i]->c, fmodf(act[i]->hz * t, 1.0f), act[i]->pw);
			}
			float X = -side + 2.0f * side * (float)k / (float)N, Y = 0.47f + 0.2f * s / norm;
			if (k) {
				scope_line(dl, px, py, X, Y);
			}
			px = X;
			py = Y;
		}
	} else if (nd <= 0) {
		scope_line(dl, -side, 0.47f, side, 0.47f);
	}

	/* One ring per voice: size = envelope, dot = pitch class (like an hour hand), note name inside */
	for (int i = 0; i < 3; i++) {
		const struct voice *x = &v[i];
		float cx = (float)(i - 1) * (wide ? 0.85f : 0.55f), cy = 0.02f, rr = 0.045f + 0.15f * (x->muted ? 0.0f : x->e);
		scope_circle(dl, cx, cy, rr, 0xFF);
		if (x->e > 0.03f && x->hz > 15.0f && !x->muted && (x->c & 0xF0)) {
			int mi = (int)floorf(69.0f + 12.0f * log2f(x->hz / 440.0f) + 0.5f), pc = ((mi % 12) + 12) % 12;
			if (rr > 0.1f) {
				/* floor(mi / 12) - 1, also for negative mi */
				int oct = (mi >= 0 ? mi / 12 : -((11 - mi) / 12)) - 1;
				snprintf(txt, sizeof txt, "%s%d", NOTE_NAMES[pc], oct);
				scope_text(dl, txt, cx, cy, 0.07f);
			}
			float a = (float)pc / 12.0f * SCOPE_TAU;
			scope_circle(dl, cx + sinf(a) * (rr + 0.03f), cy + cosf(a) * (rr + 0.03f), 0.012f, 0xFF);
		}
		wave_name(txt, sizeof txt, x->c);
		if (x->c & 4) {
			strncat(txt, " RM", sizeof txt - strlen(txt) - 1);
		}
		if (x->c & 2) {
			strncat(txt, " SY", sizeof txt - strlen(txt) - 1);
		}
		if (x->filt) {
			strncat(txt, " F", sizeof txt - strlen(txt) - 1);
		}
		if (txt[0]) {
			scope_text(dl, txt, cx, -0.27f, 0.065f);
		}
	}

	/* Spectrum from the harmonics each waveform has, through the filter */
	float tgt[NBANDS] = { 0 };
	const float lo = 80.0f, hi = 10000.0f, LN = logf(hi / lo);
	for (int i = 0; i < nact; i++) {
		const struct voice *x = act[i];
		if (x->c & 0x80) {
			for (int k = 0; k < NBANDS; k++) {
				tgt[k] += x->e * 0.25f * (x->filt ? filter_gain(snd, lo * expf(LN * ((float)k + 0.5f) / NBANDS)) : 1.0f);
			}
			continue;
		}
		for (int n = 1; n <= 48; n++) {
			float f = x->hz * (float)n;
			if (f > hi) {
				break;
			}
			if (f < lo) {
				continue;
			}
			float a = x->e * harmonic(x->c, n, x->pw);
			if (x->filt) {
				a *= filter_gain(snd, f);
			}
			int b = (int)floorf(NBANDS * logf(f / lo) / LN);
			if (b >= 0 && b < NBANDS) {
				tgt[b] += a;
			}
		}
	}
	if (nd > 0) {
		/* The digi's own spectrum: Goertzel at each band's centre, Hann window */
		float w = nact ? 0.5f : 1.0f;
		for (int k = 0; k < NBANDS; k++) {
			float c = 2.0f * cosf(SCOPE_TAU * lo * expf(LN * ((float)k + 0.5f) / NBANDS) / snd->digi_rate);
			float s1 = 0.0f, s2 = 0.0f;
			for (int j = 0; j < nd; j++) {
				float s0 = digi[j] * (0.5f - 0.5f * cosf(SCOPE_TAU * (float)j / (float)nd)) + c * s1 - s2;
				s2 = s1;
				s1 = s0;
			}
			tgt[k] += w * 4.0f * sqrtf(fmaxf(0.0f, s1 * s1 + s2 * s2 - c * s1 * s2)) / (float)nd;
		}
	}
	const float floor_x = scope_dl_reach(dl, 0.8f), bars = floor_x * 0.9375f;
	for (int k = 0; k < NBANDS; k++) {
		float h = tgt[k] > 0.0f ? clampf((20.0f * log10f(tgt[k]) + 42.0f) / 42.0f, 0.0f, 1.0f) : 0.0f;
		bands[k] = fmaxf(h, bands[k] - dt * 1.6f);
		float X = -bars + 2.0f * bars * ((float)k + 0.5f) / NBANDS;
		if (bands[k] > 0.02f) {
			scope_line(dl, X, -0.86f, X, -0.86f + 0.42f * bands[k]);
		}
	}
	scope_line(dl, -floor_x, -0.9f, floor_x, -0.9f);
	if (r[0x17] & 7) {   /* filter cutoff */
		scope_circle(dl, -bars + 2.0f * bars * clampf(logf(cutoff_hz(snd) / lo) / LN, 0.0f, 1.0f), -0.95f, 0.015f, 0xFF);
	}
}
