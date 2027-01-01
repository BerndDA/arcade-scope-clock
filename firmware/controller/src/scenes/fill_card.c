/* See fill_card.h */
#include "fill_card.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>

void fill_line(char *s, int size, const struct fill_view *v)
{
	const size_t n = (size_t)size;

	switch (v->phase) {
	case FILL_STARTS: snprintf(s, n, "STARTING"); break;
	case FILL_COMPARES: snprintf(s, n, "COMPARING"); break;
	case FILL_COPIES: snprintf(s, n, "%d OF %d FILES", v->file, v->files); break;
	case FILL_DONE: if (v->all) snprintf(s, n, "DONE: %d FILES", v->all); else snprintf(s, n, "NOTHING NEW"); break;
	case FILL_FAILED: snprintf(s, n, "%s", v->error); break;
	default: *s = 0;
	}
}

/* ---- an old hard disk, seen from above at a slant: three platters, the heads on their arms from the right. Plan: x to the
 * right, z to the back, from the spindle; h up */
#define CX -0.22f
#define CY 0.14f
#define SLANT 0.36f
#define PLATTER 0.56f
#define GAP 0.2f                        /* from platter to platter */
#define PLATTERS 3
#define OUTER 0.5f                      /* the first track, */
#define INNER 0.23f                     /* the last */
#define PARKED 0.63f
#define TRACKS 8
#define PIVOT_X 0.84f
#define PIVOT_Z -0.12f
#define ARM 0.72f
#define AXLE 0.085f                     /* its radius */
#define FRONT 0xF0                      /* an ellipse's lower half */

static float sx(float x) { return CX + x; }
static float sy(float z, float h) { return CY + h + z * SLANT; }
static void flat(struct scope_dl *dl, float x, float z, float h, float r, uint8_t mask) { scope_ellipse(dl, sx(x), sy(z, h), r, r * SLANT, mask); }

/* A line in the plan at height h; what the platter `above` (its height) covers is left out. a is outside of it */
static void edge(struct scope_dl *dl, float ax, float az, float bx, float bz, float h, const float *above)
{
	if (above) {
		const float up = (h - *above) / SLANT, dx = bx - ax, dz = bz - az, z = az + up;     /* seen in that platter's plane */
		const float a = dx * dx + dz * dz, b = ax * dx + z * dz, c = ax * ax + z * z - PLATTER * PLATTER, d = b * b - a * c;
		const float in = d > 0.0f ? (-b - sqrtf(d)) / a : 1.0f;

		if (c <= 0.0f) return;
		if (in > 0.0f && in < 1.0f) { bx = ax + dx * in; bz = az + dz * in; }
	}
	scope_line(dl, sx(ax), sy(az, h), sx(bx), sy(bz, h));
}

/* The arm's direction for the head at radius r */
static float arm_angle(float r)
{
	const float d2 = PIVOT_X * PIVOT_X + PIVOT_Z * PIVOT_Z;

	return atan2f(-PIVOT_Z, -PIVOT_X) + acosf((d2 + ARM * ARM - r * r) / (2.0f * ARM * sqrtf(d2)));
}

static void arm(struct scope_dl *dl, float angle, float h, const float *above)
{
	const float c = cosf(angle), s = sinf(angle);
	const float at[4][2] = {{0.06f, 0.075f}, {ARM - 0.1f, 0.022f}, {ARM - 0.1f, 0.035f}, {ARM, 0.035f}};    /* along it, to each side; the last two: the head */

	for (int side = -1; side <= 1; side += 2) for (int i = 0; i < 4; i += 2) {
		const float y0 = at[i][1] * (float)side, y1 = at[i + 1][1] * (float)side;
		const float bx = PIVOT_X + c * at[i + 1][0] - s * y1, bz = PIVOT_Z + s * at[i + 1][0] + c * y1;
		float ax = PIVOT_X + c * at[i][0] - s * y0, az = PIVOT_Z + s * at[i][0] + c * y0;
		if (ax > PIVOT_X - AXLE) { az += (bz - az) * (PIVOT_X - AXLE - ax) / (bx - ax); ax = PIVOT_X - AXLE; }
		edge(dl, ax, az, bx, bz, h, above);
	}
	for (int i = 2; i < 4; i++)
		edge(dl, PIVOT_X + c * at[i][0] - s * 0.035f, PIVOT_Z + s * at[i][0] + c * 0.035f, PIVOT_X + c * at[i][0] + s * 0.035f, PIVOT_Z + s * at[i][0] - c * 0.035f, h, above);
}

static uint32_t some(uint32_t n) { n *= 2654435761u; return (n ^ n >> 15) * 2246822519u >> 8; }

static void disk(struct scope_dl *dl, const struct fill_view *v, float t)
{
	static float was, turn, speed, head = PARKED;
	float dt = t - was, want = PARKED;

	was = t;
	dt = dt < 0.0f || dt > 0.1f ? 0.02f : dt;
	const bool copies = v->phase == FILL_COPIES, runs = copies || v->phase == FILL_STARTS || v->phase == FILL_COMPARES;
	speed += ((runs ? 5.0f : 0.0f) - speed) * (dt * 1.5f);
	turn = fmodf(turn + speed * dt, SCOPE_TAU);

	/* Where the heads go: the track that is written, now and then quickly somewhere else, as they did */
	const float part = !copies ? 0.0f : v->total ? (float)v->done / (float)v->total : 1.0f, at = (part < 1.0f ? part : 1.0f) * TRACKS;
	const int track = at < TRACKS ? (int)at : TRACKS - 1;
	const float there = OUTER - (OUTER - INNER) * (float)track / (TRACKS - 1);
	const uint32_t n = some((uint32_t)(t * 5.0f) + (uint32_t)v->file * 77u);
	if (copies) want = n % 5 ? there : INNER + (OUTER - INNER) * (float)(n / 5 % 64) / 63.0f;
	else if (v->phase == FILL_COMPARES) want = INNER + (OUTER - INNER) * (float)(n % 64) / 63.0f;
	const float step = dt * (runs ? 3.5f : 0.8f);
	head += want > head + step ? step : want < head - step ? -step : want - head;
	const float angle = arm_angle(head);

	float h[PLATTERS];
	for (int i = 0; i < PLATTERS; i++) {
		h[i] = GAP * (float)(1 - i);
		flat(dl, 0, 0, h[i], PLATTER, i ? FRONT : 0xFF);
		flat(dl, 0, 0, h[i] - 0.03f, PLATTER, FRONT);           /* its edge */
		arm(dl, angle, h[i] + 0.03f, i ? &h[i - 1] : NULL);
	}
	/* the spindle's cap, its screws turning with the platters; a mark at the rim */
	flat(dl, 0, 0, h[0] + 0.05f, 0.14f, 0xFF);
	flat(dl, 0, 0, h[0], 0.14f, FRONT);
	for (int i = 0; i < 3; i++) {
		const float a = -turn + (float)i * SCOPE_TAU / 3.0f;
		flat(dl, 0.085f * cosf(a), 0.085f * sinf(a), h[0] + 0.05f, 0.022f, 0xFF);
	}
	/* the heads' axle, and behind it their coil between its magnets */
	const float foot = h[PLATTERS - 1] - 0.03f, top = h[0] + 0.06f, c = cosf(angle), s = sinf(angle);
	flat(dl, PIVOT_X, PIVOT_Z, top, AXLE, 0xFF);
	flat(dl, PIVOT_X, PIVOT_Z, top, 0.035f, 0xFF);
	flat(dl, PIVOT_X, PIVOT_Z, foot, AXLE, FRONT);
	for (int side = -1; side <= 1; side += 2) scope_line(dl, sx(PIVOT_X + AXLE * (float)side), sy(PIVOT_Z, top), sx(PIVOT_X + AXLE * (float)side), sy(PIVOT_Z, foot));
	float cx[4], cz[4];
	for (int i = 0; i < 4; i++) {
		const float x = i == 0 || i == 3 ? -0.08f : -0.25f, y = (i == 0 || i == 3 ? 0.03f : 0.11f) * (i < 2 ? 1.0f : -1.0f);
		cx[i] = PIVOT_X + c * x - s * y;
		cz[i] = PIVOT_Z + s * x + c * y;
	}
	for (int i = 0; i < 3; i++) edge(dl, cx[i], cz[i], cx[i + 1], cz[i + 1], h[0] + 0.03f, NULL);

	if (!copies) return;
	/* What is written: a track for each eighth, the last as far as it is */
	const float from = atan2f(PIVOT_Z + ARM * s, PIVOT_X + ARM * c);
	for (int i = 0; i < track; i++) flat(dl, 0, 0, h[0], OUTER - (OUTER - INNER) * (float)i / (TRACKS - 1), 0xFF);
	const int eighths = (int)((at - (float)track) * 8.0f);
	const unsigned lit = (1u << eighths) - 1;
	if (eighths) flat(dl, 0, 0, h[0], there, (uint8_t)(lit << 4 | lit >> 4));      /* from the right on */
	/* and the newest bits, carried off from under the head */
	if (fabsf(head - there) < 0.01f) for (int i = 0; i < 12; i++) {
		const float moved = turn * 5.0f, bit = floorf(moved), a = from - ((float)i + moved - bit) * 0.2f;
		if (some((uint32_t)((int)bit - i + 64)) & 1) continue;
		const float r0 = there - 0.02f, r1 = there + 0.02f;
		scope_line(dl, sx(r0 * cosf(a)), sy(r0 * sinf(a), h[0]), sx(r1 * cosf(a)), sy(r1 * sinf(a), h[0]));
	}
}

void fill_draw(struct scope_dl *dl, const struct fill_view *v, float t)
{
	char s[48];

	scope_text(dl, "STORAGE", 0, 0.78f, 0.13f);
	disk(dl, v, t);
	if (v->phase == FILL_FAILED) scope_text(dl, "FAILED", 0, -0.46f, 0.12f);
	else if (*v->kind) scope_text(dl, v->kind, 0, -0.46f, 0.12f);
	fill_line(s, sizeof s, v);
	const float w = scope_text_width(s, 0.09f);
	scope_text(dl, s, 0, -0.65f, w > 1.6f ? 0.09f * 1.6f / w : 0.09f);
	if (v->phase == FILL_COPIES) scope_text(dl, "DON'T SWITCH OFF", 0, -0.82f, 0.06f);
}
