/* glow.h */
#include "glow.h"

#define STEP (1.0f / GLOW_HZ)
#define RISE (STEP / 0.5f)      /* s, a filter's time constants */
#define FALL (STEP / 1.5f)
#define FORGET (STEP / 20.0f)
#define COLOUR 12.0f            /* s for each */
#define QUIET 24                /* of 32767: silence */
#define LEAST 400.0f

/* The buttons A, B, X, Y: red, yellow, blue, green; in an order that needs no detour from one to the next */
static const float colours[4][3] = { { 1.0f, 0.04f, 0.02f }, { 0.75f, 0.45f, 0.0f }, { 0.04f, 0.8f, 0.08f }, { 0.04f, 0.12f, 1.0f } };

uint32_t glow_next(struct glow *g, int loudest)
{
	const float in = loudest > QUIET ? (float)loudest : 0.0f;
	uint32_t rgb = 0;

	if (in > g->most) g->most = in;
	else g->most -= (g->most - LEAST) * FORGET;
	if (g->most < LEAST) g->most = LEAST;
	const float want = in > 0.0f ? 0.25f + 0.75f * in / g->most : 0.0f;
	g->level += (want - g->level) * (want > g->level ? RISE : FALL);
	if (in > 0.0f) g->at += STEP / COLOUR;
	if (g->at >= 4.0f) g->at -= 4.0f;

	const int i = (int)g->at & 3, j = (i + 1) & 3;
	float part = g->at - (float)i;
	part = part * part * (3.0f - 2.0f * part);      /* it stays a little at each */
	for (int k = 0; k < 3; k++) {
		const float v = (colours[i][k] + (colours[j][k] - colours[i][k]) * part) * g->level * g->level * GLOW_MAX;
		uint32_t n;
		if (v < 1.0f) {         /* too rarely lit it would flicker */
			n = v >= 0.5f;
			g->rest[k] = 0.0f;
		} else {
			g->rest[k] += v;
			n = (uint32_t)g->rest[k];
			g->rest[k] -= (float)n;
		}
		rgb = rgb << 8 | n;
	}
	return rgb;
}
