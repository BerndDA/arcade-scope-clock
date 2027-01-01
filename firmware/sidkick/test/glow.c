/* The LED's colours (src/glow.c): calm, whatever plays */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "glow.h"

static int fail;
static void must(int ok, const char *what) { if (!ok) { printf("glow: %s\n", what); fail = 1; } }

/* The mean of a tenth of a second, as the eye sees it: 0 red, 1 green, 2 blue */
static void tenth(struct glow *g, int (*song)(int), int *t, float rgb[3])
{
	const int n = GLOW_HZ / 10;
	rgb[0] = rgb[1] = rgb[2] = 0;
	for (int i = 0; i < n; i++) {
		const uint32_t c = glow_next(g, song((*t)++));
		for (int k = 0; k < 3; k++) {
			const int v = (int)(c >> (16 - 8 * k) & 255);
			must(v <= GLOW_MAX, "too bright");
			rgb[k] += (float)v / (float)n;
		}
	}
}
/* Two hard beats a second; the same, quiet; noise; nothing */
static int beats(int t) { return t % (GLOW_HZ / 2) < GLOW_HZ / 20 ? 20000 : 1500; }
static int quiet(int t) { return beats(t) / 20; }
static int noise(int t) { (void)t; return rand() % 32768; }
static int nothing(int t) { (void)t; return 3; }

int main(void)
{
	int (*const songs[])(int) = { beats, quiet, noise };
	for (int s = 0; s < 3; s++) {
		struct glow g = { 0 };
		float was[3], is[3], jump = 0, least = 1e9f, most = 0;
		int t = 0;
		for (int i = 0; i < 30; i++) tenth(&g, songs[s], &t, was);          /* it comes up */
		for (int i = 0; i < 600; i++) {
			float sum = 0;
			tenth(&g, songs[s], &t, is);
			for (int k = 0; k < 3; k++) {
				if (fabsf(is[k] - was[k]) > jump) jump = fabsf(is[k] - was[k]);
				sum += is[k];
				was[k] = is[k];
			}
			if (sum < least) least = sum;
			if (sum > most) most = sum;
		}
		printf("glow: song %d: %.1f to %.1f of 255, at most %.1f more or less in 0.1 s\n", s, (double)least, (double)most, (double)jump);
		must(least > 1.0f, "dark while something plays");
		must(jump < 0.12f * GLOW_MAX, "not calm");
		for (int i = 0; i < 20; i++) tenth(&g, nothing, &t, is);
		must(is[0] + is[1] + is[2] < most * 0.3f, "it doesn't fade");
		for (int i = 0; i < 60; i++) tenth(&g, nothing, &t, is);
		must(is[0] + is[1] + is[2] == 0.0f, "not dark in silence");
	}
	/* the SID's rest isn't a sound, the quietest tone is one; each sample as main.c takes it */
	for (int at = -293; at <= 293; at += 293) for (int tone = 0; tone <= 60; tone += 60) {
		int32_t rest = 0;
		int m = 0;
		for (int i = 0; i < 88200; i++) {
			const int a = glow_from_rest(&rest, at + (i / 220 % 2 ? tone : -tone));         /* 100 Hz */
			if (i > 66150 && a > m) m = a;
		}
		must(tone ? m > 50 : m <= 24, "a level taken for a sound, or a sound for silence");
	}
	if (!fail) puts("glow: ok");
	return fail;
}
