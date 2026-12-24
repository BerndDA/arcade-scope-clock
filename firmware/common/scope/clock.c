/*
 * The two clock faces and the test pattern. See scope.h.
 */
#include "scope.h"

#include <math.h>
#include <stdio.h>

static const char *const WEEKDAYS[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };

void scope_scene_digital(struct scope_dl *dl, const struct scope_time *t, bool h12)
{
	int h = t->hour;
	if (h12) {
		h %= 12;
		if (h == 0) {
			h = 12;
		}
	}
	char s[40];
	snprintf(s, sizeof s, "%02d:%02d:%02d", h, t->min, t->sec);
	scope_text(dl, s, 0.0f, 0.1f, 0.36f);
	if (t->set) {
		snprintf(s, sizeof s, "%s %02d.%02d.%d", WEEKDAYS[t->wday % 7], t->day, t->month, t->year);
		scope_text(dl, s, 0.0f, -0.42f, 0.12f);
	} else {
		scope_text(dl, "WAITING FOR THE TIME (WI-FI)", 0.0f, -0.42f, 0.08f);
	}
	for (int i = 0; i < 12; i++) {
		float a = (float)i / 12.0f * SCOPE_TAU;
		scope_circle(dl, sinf(a) * 0.92f, cosf(a) * 0.92f, 0.008f, 0xFF);
	}
	float a = ((float)t->sec + t->frac) / 60.0f * SCOPE_TAU;
	scope_circle(dl, sinf(a) * 0.92f, cosf(a) * 0.92f, 0.022f, 0xFF);
}

static void hand(struct scope_dl *dl, float a, float len, float width, float tail)
{
	float sx = sinf(a), sy = cosf(a);
	if (width <= 0.0f) {
		scope_line(dl, -sx * tail, -sy * tail, sx * len, sy * len);
		return;
	}
	/* A rotated ellipse is impossible (the generator's axes are fixed), so wide hands are diamonds */
	float mx = sx * len * 0.3f, my = sy * len * 0.3f, nx = -sy * width, ny = sx * width;
	scope_line(dl, 0.0f, 0.0f, mx + nx, my + ny);
	scope_line(dl, mx + nx, my + ny, sx * len, sy * len);
	scope_line(dl, 0.0f, 0.0f, mx - nx, my - ny);
	scope_line(dl, mx - nx, my - ny, sx * len, sy * len);
}

void scope_scene_analog(struct scope_dl *dl, const struct scope_time *t)
{
	float s = (float)t->sec + t->frac, m = (float)t->min + s / 60.0f, h = (float)(t->hour % 12) + m / 60.0f;
	scope_circle(dl, 0.0f, 0.0f, 0.95f, 0xFF);
	for (int i = 0; i < 12; i++) {
		float a = (float)i / 12.0f * SCOPE_TAU, r0 = i % 3 == 0 ? 0.74f : 0.83f;
		scope_line(dl, sinf(a) * r0, cosf(a) * r0, sinf(a) * 0.9f, cosf(a) * 0.9f);
	}
	scope_text(dl, "12", 0.0f, 0.6f, 0.13f);
	scope_text(dl, "3", 0.6f, 0.0f, 0.13f);
	scope_text(dl, "6", 0.0f, -0.6f, 0.13f);
	scope_text(dl, "9", -0.6f, 0.0f, 0.13f);
	if (t->set) {
		char d[16];
		snprintf(d, sizeof d, "%s %02d", WEEKDAYS[t->wday % 7], t->day);
		scope_text(dl, d, 0.34f, 0.0f, 0.07f);
	} else {
		scope_text(dl, "SET TIME", 0.0f, -0.3f, 0.07f);
	}
	hand(dl, h / 12.0f * SCOPE_TAU, 0.46f, 0.04f, 0.0f);
	hand(dl, m / 60.0f * SCOPE_TAU, 0.72f, 0.025f, 0.0f);
	hand(dl, s / 60.0f * SCOPE_TAU, 0.84f, 0.0f, 0.14f);
	scope_circle(dl, 0.0f, 0.0f, 0.03f, 0xFF);
}

void scope_scene_test(struct scope_dl *dl)
{
	/* Laid out for the scope's ±1, with the corners of its screen. On a tube (a round edge) scaled to its
	 * edge, with one more circle just inside it: set the tube's gain until
	 * that circle runs round along the phosphor's edge. */
	const float k = dl->round_r > 0.0f ? dl->round_r : 1.0f;

	if (dl->round_r > 0.0f) scope_circle(dl, 0.0f, 0.0f, 0.98f * k, 0xFF);
	scope_circle(dl, 0.0f, 0.0f, 0.95f * k, 0xFF);
	scope_circle(dl, 0.0f, 0.0f, 0.6f * k, 0xFF);
	scope_circle(dl, 0.0f, 0.0f, 0.3f * k, 0xFF);
	for (int i = 0; i < 12; i++) {
		float a = (float)i * 3.14159265f / 12.0f, c = cosf(a) * 0.9f * k, s = sinf(a) * 0.9f * k;
		scope_line(dl, -c, -s, c, s);
	}
	/* Octant demo: small circle i lights only octant i */
	for (int i = 0; i < 8; i++) {
		float ph = ((float)i + 0.5f) * SCOPE_TAU / 8.0f;
		scope_circle(dl, -cosf(ph) * 0.78f * k, sinf(ph) * 0.78f * k, 0.07f * k, (uint8_t)(1u << i));
	}
	scope_ellipse(dl, 0.0f, 0.0f, 0.45f * k, 0.15f * k, 0xFF);
	scope_ellipse(dl, 0.0f, 0.0f, 0.15f * k, 0.45f * k, 0xFF);
	/* On a scope: the corners of its screen, 10 x 8 cm, as the outputs give
	 * it at 0.5 V/cm: X the whole ±2.5 V (±1), Y ±2 V (±0.8). Set the scope
	 * so they sit on the graticule's corners, then size the picture with its
	 * VARIABLE knobs (docs/hm412, 12-scope-screen-corners). */
	if (dl->round_r <= 0.0f) {
		const float cx = SCOPE_SCREEN_X / (dl->gain_x > 0.0f ? dl->gain_x : 1.0f);
		const float cy = SCOPE_SCREEN_Y / (dl->gain_y > 0.0f ? dl->gain_y : 1.0f), leg = 0.12f;
		for (int i = 0; i < 4; i++) {
			float sx = i & 1 ? -1.0f : 1.0f, sy = i & 2 ? -1.0f : 1.0f;
			scope_line(dl, sx * cx, sy * cy, sx * (cx - leg), sy * cy);
			scope_line(dl, sx * cx, sy * cy, sx * cx, sy * (cy - leg));
		}
	}
}
