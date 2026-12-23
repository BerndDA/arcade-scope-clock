/*
 * SNES TUNES' scene, see scope.h: the song, its game, its time on a bar, its number between two arrows. The eight
 * voices' picture comes later.
 */
#include <stdio.h>

#include "scope.h"

static void chevron(struct scope_dl *dl, float x, float y, float dir)
{
	scope_line(dl, x - dir * 0.025f, y + 0.035f, x + dir * 0.025f, y);
	scope_line(dl, x + dir * 0.025f, y, x - dir * 0.025f, y - 0.035f);
}

/* A bar with its part so far */
static void bar(struct scope_dl *dl, float y, float w, float part)
{
	part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
	scope_line(dl, -w, y, w, y);
	if (part > 0.005f) scope_line(dl, -w, y - 0.025f, -w + 2.0f * w * part, y - 0.025f);
}

void scope_scene_snes(struct scope_dl *dl, const struct scope_snes *s)
{
	char txt[64];

	scope_text(dl, "SNES TUNES", 0.0f, 0.72f, 0.07f);
	if (s->count > 0) {
		scope_text_clean(txt, sizeof txt, s->title, 32);
		const float w = scope_text_width(txt, 0.13f);
		scope_text(dl, txt, 0.0f, 0.3f, w > 1.7f ? 0.13f * 1.7f / w : 0.13f);
		scope_text_clean(txt, sizeof txt, s->game, 28);
		scope_text(dl, txt, 0.0f, 0.08f, 0.065f);
	}
	if (s->state) {
		scope_text(dl, s->state, 0.0f, -0.24f, 0.06f);
		if (s->loaded >= 0.0f) bar(dl, -0.36f, 0.4f, s->loaded);
	} else {
		snprintf(txt, sizeof txt, "%d:%02d / %d:%02d", s->seconds / 60, s->seconds % 60, s->length / 60, s->length % 60);
		scope_text(dl, txt, 0.0f, -0.24f, 0.06f);
		bar(dl, -0.36f, 0.7f, s->length > 0 ? (float)s->seconds / (float)s->length : 0.0f);
	}
	if (s->count > 0) {
		snprintf(txt, sizeof txt, "%d/%d", s->index, s->count);
		const float hw = scope_text_width(txt, 0.06f) / 2.0f + 0.07f;
		scope_text(dl, txt, 0.0f, -0.62f, 0.06f);
		chevron(dl, -hw, -0.62f, -1.0f);
		chevron(dl, hw, -0.62f, 1.0f);
	}
}
