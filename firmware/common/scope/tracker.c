/*
 * MOD TUNES' scene, see scope.h, after the Amiga's trackers: a small oscilloscope for each channel, below them the
 * pattern, which moves up a row at a time through the two lines in the middle. A row's cell is its note, on the row that
 * plays also the sample's number; with more than 8 channels a stroke, as high as the note. Nothing is kept from picture to picture.
 */
#include <math.h>
#include <stdio.h>

#include "scope.h"

#define WIDE 0.92f              /* half of what the channels have on the round tube; on a scope as far as its screen goes */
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

	if (c->note == SCOPE_MOD_OFF) {                 /* the trackers' two strokes */
		for (int i = -1; i <= 1; i += 2) scope_line(dl, x - 0.6f * h, y + 0.2f * h * (float)i, x + 0.6f * h, y + 0.2f * h * (float)i);
		return;
	}
	if (c->note < 12 || c->note > 131) {
		scope_line(dl, x - 0.4f * h, y, x + 0.4f * h, y);
		return;
	}
	const int octave = c->note / 12 - 3;            /* C-2 is 60 */
	const int n = snprintf(txt, sizeof txt, "%s%d", names[c->note % 12], octave < 0 ? 0 : octave);
	if (sample && c->sample) snprintf(txt + n, sizeof txt - (size_t)n, " %02X", c->sample);
	scope_text(dl, txt, x, y, h);
}

/* n channels' oscilloscopes, in rows of 8 */
static void waves(struct scope_dl *dl, const struct scope_mod *s, int n)
{
	const int lines = (n + 7) / 8, each = (n + lines - 1) / lines;
	const float wide = 2.0f * scope_dl_reach(dl, WIDE) / (float)(each < 4 ? 4 : each), high = lines > 1 ? 0.42f / (float)lines : 0.30f;
	const int step = lines > 1 ? 3 : each > 4 ? 2 : 1;      /* narrow ones with fewer strokes */

	for (int c = 0; c < n; c++) {
		const int line = c / each, here = line < lines - 1 ? each : n - each * line;
		const float x0 = wide * ((float)(c - each * line) - (float)(here - 1) / 2.0f - 0.44f), w = wide * 0.88f / (float)(SCOPE_MOD_WAVE - 1);
		const float y = WAVES + high * ((float)(lines - 1) / 2.0f - (float)line), up = high / 2.0f / 127.0f;
		const int8_t *const v = s->wave[c];
		bool still = true;
		for (int i = 1; i < SCOPE_MOD_WAVE && still; i++) still = v[i] < 2 && v[i] > -2;
		if (still) {
			scope_line(dl, x0, y, x0 + wide * 0.88f, y);
			continue;
		}
		for (int i = step; i < SCOPE_MOD_WAVE; i += step)
			scope_line(dl, x0 + w * (float)(i - step), y + up * (float)v[i - step], x0 + w * (float)i, y + up * (float)v[i]);
	}
}

static void song(struct scope_dl *dl, const struct scope_mod *s)
{
	const int n = s->channels < 1 ? 1 : s->channels > SCOPE_MOD_CHANNELS ? SCOPE_MOD_CHANNELS : s->channels;
	const float half = scope_dl_reach(dl, WIDE);
	const float wide = 2.0f * half / (float)(n < 4 ? 4 : n), left = -wide * (float)(n - 1) / 2.0f;
	const float h = (n > 6 ? 0.036f : n > 4 ? 0.045f : 0.055f) * (half > 1.0f ? 1.25f : 1.0f);

	waves(dl, s, n);
	for (int r = 0; r < SCOPE_MOD_ROWS; r++) {
		const int off = r - SCOPE_MOD_ROWS / 2;
		if (s->row + off < 0 || s->row + off >= s->rows) continue;       /* the pattern begins and ends */
		dl->bright = off ? 0.6f : 1.0f;
		for (int c = 0; c < n; c++) {
			const struct scope_mod_cell *const e = &s->cell[r][c];
			const float x = left + wide * (float)c, y = NOW - ROW * (float)off;
			if (off && !e->note) continue;                  /* (a stroke only where it plays) */
			if (n <= 8) cell(dl, e, x, y, off ? h : h * 1.1f, !off && n <= 4);
			else if (e->note > SCOPE_MOD_OFF) {             /* no room for its name: a stroke, higher for a higher note */
				const float at = y + ROW * 0.36f * clampf(((float)e->note - 84.0f) / 30.0f, -1.0f, 1.0f);
				scope_line(dl, x - 0.36f * wide, at, x + 0.36f * wide, at);
			}
		}
	}
	dl->bright = 1.0f;
	scope_line(dl, -half, NOW + ROW / 2.0f, half, NOW + ROW / 2.0f);
	scope_line(dl, -half, NOW - ROW / 2.0f, half, NOW - ROW / 2.0f);
}

void scope_scene_mod(struct scope_dl *dl, const struct scope_mod *s)
{
	const float half = scope_dl_reach(dl, WIDE), line = 0.6f * half / WIDE;
	const bool scope = half > 1.0f;
	char txt[64];

	if (s->state) {
		scope_text(dl, "MOD TUNES", 0.0f, 0.72f, 0.07f);
		if (s->count > 0) fit(dl, s->title, 24, 0.25f, 0.13f, scope ? 2.4f : 1.7f);
		fit(dl, s->state, 40, -0.24f, 0.06f, scope ? 2.4f : 1.7f);
		if (s->count <= 0) return;
		snprintf(txt, sizeof txt, "%d/%d", s->index, s->count);
	} else {
		fit(dl, s->title, 24, 0.83f, scope ? 0.1f : 0.085f, scope ? 2.4f : 1.2f);
		song(dl, s);
		const float part = s->length > 0 ? clampf((float)s->seconds / (float)s->length, 0.0f, 1.0f) : 0.0f;
		scope_line(dl, -line, -0.76f, line, -0.76f);
		if (part > 0.005f) scope_line(dl, -line, -0.785f, -line + 2.0f * line * part, -0.785f);
		snprintf(txt, sizeof txt, "%d/%d   %d:%02d", s->index, s->count, s->seconds / 60, s->seconds % 60);
	}
	const float y = s->state ? -0.62f : -0.88f, hw = scope_text_width(txt, 0.05f) / 2.0f + 0.06f;
	scope_text(dl, txt, 0.0f, y, 0.05f);
	chevron(dl, -hw, y, -1.0f);
	chevron(dl, hw, y, 1.0f);
}
