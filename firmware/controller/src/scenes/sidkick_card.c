/* See sidkick_card.h */
#include "sidkick_card.h"

#include <math.h>
#include <stdio.h>

void sidkick_line(char *s, int size, const struct sidkick_view *v)
{
	const size_t n = (size_t)size;

	switch (v->phase) {
	case SIDKICK_FETCHES: snprintf(s, n, "%s", *v->text ? v->text : "FROM THE SERVER"); break;
	case SIDKICK_CALLS: snprintf(s, n, "CALLING THE UPDATER"); break;
	case SIDKICK_READY: snprintf(s, n, v->total || v->self ? "COMPARING" : v->whole & 1 ? "WAITING FOR THE MAC" : "THE SID IS MISSING"); break;
	case SIDKICK_WRITES: snprintf(s, n, "%d OF %d KB", 4 * v->done, 4 * v->total); break;
	case SIDKICK_DONE: snprintf(s, n, v->done ? "DONE" : "NOTHING NEW"); break;
	case SIDKICK_FAILED: snprintf(s, n, "%s", v->text); break;
	default: *s = 0;
	}
}

static void box(struct scope_dl *dl, float l, float b, float r, float t)
{
	scope_line(dl, l, t, r, t);
	scope_line(dl, r, t, r, b);
	scope_line(dl, r, b, l, b);
	scope_line(dl, l, b, l, t);
}

/* As the SIDKick's own LED (../../../sidkick/src/pulse.c): two beats a second while it writes, slowly while it waits. 0..1 */
static float beat(const struct sidkick_view *v, float t)
{
	const float s = t - floorf(t);

	if (v->phase == SIDKICK_DONE) return 1.0f;
	if (v->phase == SIDKICK_FAILED) return s < 0.5f ? 1.0f : 0.0f;
	if (v->phase != SIDKICK_WRITES) return 0.5f - 0.5f * cosf(t * 2.0944f);
	if (s < 0.3f) return sinf(s / 0.3f * 3.1416f);
	return s > 0.35f && s < 0.7f ? 0.6f * sinf((s - 0.35f) / 0.35f * 3.1416f) : 0.0f;
}

void sidkick_draw(struct scope_dl *dl, const struct sidkick_view *v, float t)
{
	const float L = -0.3f, R = 0.3f, T = 0.42f, B = -0.14f;         /* the chip */
	const float l = -0.62f, r = 0.62f, b = -0.46f, h = 0.13f;       /* the bar */
	char s[32];

	scope_text(dl, "SIDKICK", 0, 0.66f, 0.15f);
	box(dl, L, B, R, T);
	for (int i = 0; i < 6; i++) {
		const float y = B + (T - B) * ((float)i + 0.5f) / 6.0f;
		scope_line(dl, L - 0.09f, y, L, y);
		scope_line(dl, R, y, R + 0.09f, y);
	}
	scope_circle(dl, 0, 0.28f, 0.03f + 0.05f * beat(v, t), 0xFF);   /* its LED */
	if (v->phase == SIDKICK_FAILED) scope_text(dl, "FAILED", 0, 0.02f, 0.11f);
	else if (v->total && *v->text) scope_text(dl, v->text, 0, 0.02f, scope_text_width(v->text, 0.13f) > 0.52f ? 0.07f : 0.13f);

	if (v->phase == SIDKICK_WRITES) for (int i = 0; i < 4; i++) {   /* bytes on their way, each on its line */
		const float x = t * 0.9f + 0.25f * (float)i, f = x - floorf(x), y = B + (T - B) * ((float)(i * 5 % 6) + 0.5f) / 6.0f;
		scope_circle(dl, -0.95f + f * 0.52f, y, 0.022f, 0xFF);
	}

	if (v->phase == SIDKICK_WRITES || (v->phase == SIDKICK_DONE && v->done)) {
		const float part = v->phase == SIDKICK_DONE || !v->total ? 1.0f : (float)v->done / (float)v->total;
		box(dl, l, b, r, b + h);
		if (part > 0.0f) for (int i = 1; i < 5; i++) {
			const float y = b + h * (float)i / 5.0f;
			scope_line(dl, l + 0.02f, y, l + 0.02f + (r - l - 0.04f) * (part < 1.0f ? part : 1.0f), y);
		}
	}
	sidkick_line(s, sizeof s, v);
	scope_text(dl, s, 0, v->phase == SIDKICK_WRITES || v->phase == SIDKICK_DONE ? -0.64f : -0.42f, 0.09f);
	if (v->phase == SIDKICK_WRITES) scope_text(dl, "DON'T SWITCH OFF", 0, -0.82f, 0.06f);
}
