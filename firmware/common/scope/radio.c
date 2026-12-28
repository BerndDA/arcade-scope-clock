/*
 * The web radio's scene, see scope.h. From the top: the station, the song in
 * two lines (artist, title), the waveform (triggered on a rising zero
 * crossing, so it stands fairly still), the station's number between two
 * arrows (or what the radio is doing, with a bar while it buffers), the
 * spectrum (16 bands, 80 Hz to 10 kHz, Goertzel with a Hann window; the bars
 * fall as the Sound scene's do).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "scope.h"

#define NBANDS 16
#define WAVE_N 256   /* samples across the waveform: 5.8 ms at 44.1 kHz */

static float bands[NBANDS];

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* "Artist - Title" as two lines; without " - " all on the first */
static void split_title(const char *t, char *a, char *b, size_t size)
{
	const char *d = strstr(t, " - ");
	size_t n = d ? (size_t)(d - t) : strlen(t);
	if (n >= size) n = size - 1;
	memcpy(a, t, n);
	a[n] = 0;
	b[0] = 0;
	if (d) {
		strncpy(b, d + 3, size - 1);
		b[size - 1] = 0;
	}
}

/* Centred, at most chars characters, smaller if it is wider than most */
static void fit(struct scope_dl *dl, const char *s, int chars, float y, float h, float most)
{
	char txt[160];

	scope_text_clean(txt, sizeof txt, s, chars);
	const float w = scope_text_width(txt, h);
	if (txt[0]) scope_text(dl, txt, 0.0f, y, w > most ? h * most / w : h);
}

/* An arrow pointing left (dir -1) or right (1) at x, y */
static void chevron(struct scope_dl *dl, float x, float y, float dir)
{
	scope_line(dl, x - dir * 0.025f, y + 0.035f, x + dir * 0.025f, y);
	scope_line(dl, x + dir * 0.025f, y, x - dir * 0.025f, y - 0.035f);
}

void scope_scene_radio(struct scope_dl *dl, const struct scope_radio *r, float dt)
{
	char txt[160], a[128], b[128];

	/* Half its width; a scope's screen has room for longer and larger texts */
	const float half = scope_dl_reach(dl, 0.85f), most = 2.0f * half;
	const bool wide = half > 1.0f;

	split_title(r->title, a, b, sizeof a);
	scope_text_clean(txt, sizeof txt, r->station, wide ? 30 : 22);
	if (wide) {
		fit(dl, txt[0] ? txt : "WEB RADIO", 30, 0.87f, 0.1f, most);
		fit(dl, a, 40, 0.71f, 0.075f, most);
		fit(dl, b, 40, 0.58f, 0.075f, most);
	} else {
		scope_text(dl, txt[0] ? txt : "WEB RADIO", 0.0f, 0.86f, 0.085f);
		scope_text_clean(txt, sizeof txt, a, 28);
		if (txt[0]) scope_text(dl, txt, 0.0f, 0.72f, 0.06f);
		scope_text_clean(txt, sizeof txt, b, 28);
		if (txt[0]) scope_text(dl, txt, 0.0f, 0.61f, 0.06f);
	}

	/* The waveform: from the first rising zero crossing in the first half */
	int n = r->n > 512 ? 512 : r->n, at = 0;
	if (n > WAVE_N) {
		for (int k = 1; k < n - WAVE_N; k++) {
			if (r->wave[k - 1] < 0.0f && r->wave[k] >= 0.0f) {
				at = k;
				break;
			}
		}
	}
	const int N = 64;
	float px = 0.0f, py = 0.0f;
	for (int k = 0; k <= N; k++) {
		int j = at + k * WAVE_N / N;
		float v = n > 0 && j < n ? clampf(r->wave[j], -1.0f, 1.0f) : 0.0f;
		float X = -half + 2.0f * half * (float)k / (float)N, Y = 0.33f + 0.2f * v;
		if (k) scope_line(dl, px, py, X, Y);
		px = X;
		py = Y;
	}

	/* The station's number, or what the radio does */
	if (r->state[0]) {
		scope_text_clean(txt, sizeof txt, r->state, 26);
		scope_text(dl, txt, 0.0f, 0.0f, 0.06f);
		if (r->progress >= 0.0f) {
			float w = 0.5f * clampf(r->progress, 0.0f, 1.0f);
			scope_line(dl, -0.25f, -0.1f, 0.25f, -0.1f);
			if (w > 0.005f) scope_line(dl, -0.25f, -0.12f, -0.25f + w, -0.12f);
		}
	} else if (r->count > 0) {
		snprintf(txt, sizeof txt, "%d/%d", r->index, r->count);
		float hw = scope_text_width(txt, 0.06f) / 2.0f + 0.07f;
		scope_text(dl, txt, 0.0f, 0.0f, 0.06f);
		chevron(dl, -hw, 0.0f, -1.0f);
		chevron(dl, hw, 0.0f, 1.0f);
	}

	/* The spectrum of the latest samples */
	float tgt[NBANDS] = { 0 };
	const float lo = 80.0f, hi = 10000.0f, LN = logf(hi / lo);
	if (n > 16 && r->rate > 0.0f) {
		static float xw[512];   /* the samples through a Hann window, once for all bands */
		for (int j = 0; j < n; j++) xw[j] = r->wave[j] * (0.5f - 0.5f * cosf(SCOPE_TAU * (float)j / (float)n));
		for (int k = 0; k < NBANDS; k++) {
			float c = 2.0f * cosf(SCOPE_TAU * lo * expf(LN * ((float)k + 0.5f) / NBANDS) / r->rate);
			float s1 = 0.0f, s2 = 0.0f;
			for (int j = 0; j < n; j++) {
				float s0 = xw[j] + c * s1 - s2;
				s2 = s1;
				s1 = s0;
			}
			tgt[k] = 4.0f * sqrtf(fmaxf(0.0f, s1 * s1 + s2 * s2 - c * s1 * s2)) / (float)n;
		}
	}
	const float floor_x = scope_dl_reach(dl, 0.8f), bars = floor_x * 0.9375f;
	for (int k = 0; k < NBANDS; k++) {
		float h = tgt[k] > 0.0f ? clampf((20.0f * log10f(tgt[k]) + 42.0f) / 42.0f, 0.0f, 1.0f) : 0.0f;
		bands[k] = fmaxf(h, bands[k] - dt * 1.6f);
		float X = -bars + 2.0f * bars * ((float)k + 0.5f) / NBANDS;
		if (bands[k] > 0.02f) scope_line(dl, X, -0.86f, X, -0.86f + 0.5f * bands[k]);
	}
	scope_line(dl, -floor_x, -0.9f, floor_x, -0.9f);
}
