/* See fill_card.h */
#include "fill_card.h"

#include <math.h>
#include <stdio.h>

static void box(struct scope_dl *dl, float l, float b, float r, float t)
{
	scope_line(dl, l, t, r, t);
	scope_line(dl, r, t, r, b);
	scope_line(dl, r, b, l, b);
	scope_line(dl, l, b, l, t);
}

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

void fill_draw(struct scope_dl *dl, const struct fill_view *v, float t)
{
	const float l = -0.62f, r = 0.62f, b = -0.46f, h = 0.13f;       /* the bar */
	char s[48];

	scope_text(dl, "USB STICK", 0, 0.66f, 0.15f);
	box(dl, -0.3f, 0.0f, 0.3f, 0.36f);                              /* the stick, its plug to the right */
	box(dl, 0.3f, 0.07f, 0.54f, 0.29f);
	scope_line(dl, 0.38f, 0.22f, 0.44f, 0.22f);
	scope_line(dl, 0.38f, 0.14f, 0.44f, 0.14f);
	if (v->phase == FILL_FAILED) scope_text(dl, "FAILED", 0, 0.18f, 0.11f);
	else if (*v->kind) scope_text(dl, v->kind, 0, 0.18f, scope_text_width(v->kind, 0.13f) > 0.52f ? 0.07f : 0.13f);

	if (v->phase == FILL_COPIES) {
		const float part = v->total ? (float)v->done / (float)v->total : 1.0f;
		for (int i = 0; i < 4; i++) {                           /* bytes on their way */
			const float x = t * 0.9f + 0.25f * (float)i, f = x - floorf(x);
			scope_circle(dl, 0.98f - f * 0.4f, 0.1f + 0.05f * (float)(i * 3 % 4), 0.022f, 0xFF);
		}
		box(dl, l, b, r, b + h);
		if (part > 0.0f) for (int i = 1; i < 5; i++) {
			const float y = b + h * (float)i / 5.0f;
			scope_line(dl, l + 0.02f, y, l + 0.02f + (r - l - 0.04f) * (part < 1.0f ? part : 1.0f), y);
		}
	}
	fill_line(s, sizeof s, v);
	const float w = scope_text_width(s, 0.09f);
	scope_text(dl, s, 0, v->phase == FILL_COPIES ? -0.64f : -0.42f, w > 1.6f ? 0.09f * 1.6f / w : 0.09f);
	if (v->phase == FILL_COPIES) scope_text(dl, "DON'T SWITCH OFF", 0, -0.82f, 0.06f);
}
