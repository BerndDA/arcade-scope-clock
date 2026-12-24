/*
 * MOD TUNES' scene, see scope.h, after the Amiga's trackers: a small oscilloscope for each channel, below them the
 * pattern, which moves up a row at a time through the two lines in the middle. A row's cell is its note, on the row that
 * plays also the sample's number. Nothing is kept from picture to picture.
 */
#include <math.h>
#include <stdio.h>

#include "scope.h"

#define WIDE 0.92f              /* half of what the channels have */
#define WAVES 0.50f             /* the oscilloscopes' middle */
#define ROW 0.128f              /* from row to row */
#define NOW -0.20f              /* the one that plays */

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

static void chevron(struct scope_dl *dl, float x, float y, float dir)
{
	scope_line(dl, x - dir * 0.02f, y + 0.028f, x + dir * 0.02f, y);
	scope_line(dl, x + dir * 0.02f, y, x - dir * 0.02f, y - 0.028f);
}

/* Centred, smaller if it is wider than most */
static void fit(struct scope_dl *dl, const char *s, int chars, float y, float h, float most)
{
	char txt[64];

	scope_text_clean(txt, sizeof txt, s, chars);
	const float w = scope_text_width(txt, h);
	scope_text(dl, txt, 0.0f, y, w > most ? h * most / w : h);
}

static void cell(struct scope_dl *dl, const struct scope_mod_cell *c, float x, float y, float h, bool sample)
{
	static const char names[12][3] = { "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-" };
	char txt[16];

	if (c->note < 12 || c->note > 131) {
		scope_line(dl, x - 0.4f * h, y, x + 0.4f * h, y);
		return;
	}
	const int octave = c->note / 12 - 3;            /* C-2 is 60 */
	const int n = snprintf(txt, sizeof txt, "%s%d", names[c->note % 12], octave < 0 ? 0 : octave);
	if (sample && c->sample) snprintf(txt + n, sizeof txt - (size_t)n, " %02X", c->sample);
	scope_text(dl, txt, x, y, h);
}

static void song(struct scope_dl *dl, const struct scope_mod *s)
{
	const int n = s->channels < 1 ? 1 : s->channels > 8 ? 8 : s->channels;
	const float wide = 2.0f * WIDE / (float)(n < 4 ? 4 : n), left = -wide * (float)(n - 1) / 2.0f;
	const int step = n > 4 ? 2 : 1;                 /* narrow ones with fewer strokes */

	for (int c = 0; c < n; c++) {
		const float x0 = left + wide * ((float)c - 0.44f), w = wide * 0.88f / (float)(SCOPE_MOD_WAVE - 1);
		const float *const v = s->wave[c];
		bool still = true;
		for (int i = 1; i < SCOPE_MOD_WAVE && still; i++) still = fabsf(v[i]) < 0.01f;
		if (still) {
			scope_line(dl, x0, WAVES, x0 + wide * 0.88f, WAVES);
			continue;
		}
		for (int i = step; i < SCOPE_MOD_WAVE; i += step)
			scope_line(dl, x0 + w * (float)(i - step), WAVES + 0.15f * clampf(v[i - step], -1.0f, 1.0f), x0 + w * (float)i, WAVES + 0.15f * clampf(v[i], -1.0f, 1.0f));
	}
	const float h = n > 6 ? 0.036f : n > 4 ? 0.045f : 0.055f;
	for (int r = 0; r < SCOPE_MOD_ROWS; r++) {
		const int off = r - SCOPE_MOD_ROWS / 2;
		if (s->row + off < 0 || s->row + off > 63) continue;     /* the pattern begins and ends */
		dl->bright = off ? 0.6f : 1.0f;
		for (int c = 0; c < n; c++) {
			if (off && s->cell[r][c].note < 0) continue;     /* (a stroke only where it plays) */
			cell(dl, &s->cell[r][c], left + wide * (float)c, NOW - ROW * (float)off, off ? h : h * 1.1f, !off && n <= 4);
		}
	}
	dl->bright = 1.0f;
	scope_line(dl, -WIDE, NOW + ROW / 2.0f, WIDE, NOW + ROW / 2.0f);
	scope_line(dl, -WIDE, NOW - ROW / 2.0f, WIDE, NOW - ROW / 2.0f);
}

void scope_scene_mod(struct scope_dl *dl, const struct scope_mod *s)
{
	char txt[64];

	if (s->state) {
		scope_text(dl, "MOD TUNES", 0.0f, 0.72f, 0.07f);
		if (s->count > 0) fit(dl, s->title, 24, 0.25f, 0.13f, 1.7f);
		fit(dl, s->state, 40, -0.24f, 0.06f, 1.7f);
		if (s->count <= 0) return;
		snprintf(txt, sizeof txt, "%d/%d", s->index, s->count);
	} else {
		fit(dl, s->title, 24, 0.83f, 0.085f, 1.2f);
		song(dl, s);
		const float part = s->length > 0 ? clampf((float)s->seconds / (float)s->length, 0.0f, 1.0f) : 0.0f;
		scope_line(dl, -0.6f, -0.76f, 0.6f, -0.76f);
		if (part > 0.005f) scope_line(dl, -0.6f, -0.785f, -0.6f + 1.2f * part, -0.785f);
		snprintf(txt, sizeof txt, "%d/%d   %d:%02d", s->index, s->count, s->seconds / 60, s->seconds % 60);
	}
	const float y = s->state ? -0.62f : -0.88f, hw = scope_text_width(txt, 0.05f) / 2.0f + 0.06f;
	scope_text(dl, txt, 0.0f, y, 0.05f);
	chevron(dl, -hw, y, -1.0f);
	chevron(dl, hw, y, 1.0f);
}
