/*
 * SNES TUNES' scene, see scope.h: the song as a score that runs to the left. Each of the eight voices draws its notes,
 * their height the pitch; where they are now it is a ring, as large as it is loud, and as far left or right as it is
 * heard. Drums, which have no pitch, are strokes on a line of their own below. Its variables lie in the modes' shared
 * RAM on the clock: they start as 0.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "scope.h"

/* Across, for the round tube; on a scope's screen all of it wider (widen) */
#define NOW_X 0.34f             /* where the notes come from, */
#define PAN_X 0.62f             /* the rings of what is in the middle, */
#define PAN_W 0.24f             /* and so far to the sides */
#define LEFT_X -0.92f
#define RIGHT_X 0.957f          /* the loudest ring's edge */
#define SPAN 4.0f               /* seconds on the screen */
#define SPEED ((NOW_X - LEFT_X) / SPAN)
#define LOW -0.36f              /* the pitches' room */
#define HIGH 0.60f
#define DRUMS -0.60f
#define NOTES 160
#define HITS 160
#define QUIET 0.10f             /* of the loudest: not there */

struct line { float from, to, note, level; };
static struct line notes[NOTES];
static struct { float at, level; int voice; } hits[HITS];
static int nnotes, nhits;       /* so many ever */
static int mine[8];             /* the note a voice is at, from 1; 0: none */
static float last, loudest, low, high;
static bool ranged;

/* How much wider than on the tube */
static float widen(const struct scope_dl *dl) { return scope_dl_reach(dl, RIGHT_X) / RIGHT_X; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

static void chevron(struct scope_dl *dl, float x, float y, float dir)
{
	scope_line(dl, x - dir * 0.02f, y + 0.028f, x + dir * 0.02f, y);
	scope_line(dl, x + dir * 0.02f, y, x - dir * 0.02f, y - 0.028f);
}

/* A bar with its part so far */
static void bar(struct scope_dl *dl, float y, float w, float part)
{
	part = clampf(part, 0.0f, 1.0f);
	scope_line(dl, -w, y, w, y);
	if (part > 0.005f) scope_line(dl, -w, y - 0.025f, -w + 2.0f * w * part, y - 0.025f);
}

/* Centred, smaller if it is wider than most */
static void fit(struct scope_dl *dl, const char *s, int chars, float y, float h, float most)
{
	char txt[64];

	scope_text_clean(txt, sizeof txt, s, chars);
	const float w = scope_text_width(txt, h);
	scope_text(dl, txt, 0.0f, y, w > most ? h * most / w : h);
}

static float loudness(float level) { return loudest > 0.0f ? sqrtf(clampf(level / loudest, 0.0f, 1.0f)) : 0.0f; }

static void score_hears(const struct scope_snes *s)
{
	if (s->now < last || s->now > last + 1.0f) {    /* another song, or the scene was away (behind the menu) */
		memset(mine, 0, sizeof mine);
		if (s->now < last) { nnotes = nhits = 0; loudest = 0.0f; ranged = false; }
	}
	loudest *= 1.0f - 0.03f * clampf(s->now - last, 0.0f, 1.0f);
	last = s->now;
	for (int i = 0; i < 8; i++) loudest = fmaxf(loudest, s->voice[i].level);
	loudest = fmaxf(loudest, 0.02f);
	for (int i = 0; i < 8; i++) {
		const struct scope_snes_voice *const v = &s->voice[i];
		const float l = loudness(v->level);
		struct line *n = mine[i] ? &notes[(mine[i] - 1) % NOTES] : NULL;
		if (n && nnotes - mine[i] >= NOTES) n = NULL;   /* overwritten */
		if (v->note < 0.0f && v->struck) {
			hits[nhits % HITS].at = s->now;
			hits[nhits % HITS].voice = i;
			hits[nhits++ % HITS].level = 0.0f;
		}
		if (l < QUIET || v->note < 0.0f) { mine[i] = 0; continue; }
		if (!n || v->struck || fabsf(v->note - n->note) > 0.6f) {
			if (n && !v->struck) n->to = s->now;    /* a slide goes on */
			mine[i] = nnotes + 1;
			n = &notes[nnotes++ % NOTES];
			*n = (struct line){s->now, s->now, v->note, l};
		}
		n->to = s->now;
		n->level = fmaxf(n->level, l);
	}
	/* a drum's stroke: as loud as it gets in its first moment */
	for (int k = nhits - 1; k >= 0 && k > nhits - 17; k--)
		if (s->now - hits[k % HITS].at < 0.06f) hits[k % HITS].level = fmaxf(hits[k % HITS].level, loudness(s->voice[hits[k % HITS].voice].level));
}

/* The pitches on the screen fill the room, but never fewer than two octaves; it moves slowly */
static float height(float note) { return LOW + (HIGH - LOW) * (note - low) / (high - low); }
static void range(float now)
{
	float a = 200.0f, b = 0.0f;

	for (int k = nnotes > NOTES ? nnotes - NOTES : 0; k < nnotes; k++) {
		const struct line *const n = &notes[k % NOTES];
		if (n->to < now - SPAN) continue;
		a = fminf(a, n->note);
		b = fmaxf(b, n->note);
	}
	if (a > b) { if (!ranged) { low = 48.0f; high = 72.0f; } return; }
	const float more = fmaxf(0.0f, 24.0f - (b - a)) / 2.0f;
	a -= more + 1.0f;
	b += more + 1.0f;
	if (!ranged) { low = a; high = b; ranged = true; }
	low += (a - low) * (a < low ? 0.15f : 0.02f);
	high += (b - high) * (b > high ? 0.15f : 0.02f);
}

static void score(struct scope_dl *dl, const struct scope_snes *s)
{
	const float wide = widen(dl), left = wide * LEFT_X, from = wide * NOW_X, speed = wide * SPEED;

	score_hears(s);
	range(s->now);
	dl->thin = 3;                   /* short strokes no brighter than long ones */
	for (int k = nnotes > NOTES ? nnotes - NOTES : 0; k < nnotes; k++) {
		const struct line *const n = &notes[k % NOTES];
		const float x1 = fmaxf(left, from - (s->now - n->from) * speed), x2 = from - (s->now - n->to) * speed - 0.012f;
		if (x2 < left || x2 - x1 < 0.004f) continue;
		const float y = clampf(height(n->note), LOW - 0.04f, HIGH + 0.04f);
		dl->bright = 0.35f + 0.65f * n->level;
		scope_line(dl, x1, y, x2, y);
	}
	for (int k = nhits > HITS ? nhits - HITS : 0; k < nhits; k++) {
		const float x = from - (s->now - hits[k % HITS].at) * speed, l = hits[k % HITS].level;
		if (x < left || l < QUIET) continue;
		dl->bright = 0.35f + 0.65f * l;
		scope_line(dl, x, DRUMS - 0.02f - 0.07f * l, x, DRUMS + 0.02f + 0.07f * l);
	}
	dl->thin = 0;
	dl->bright = 1.0f;
	for (int i = 0; i < 8; i++) {
		const struct scope_snes_voice *const v = &s->voice[i];
		const float l = loudness(v->level);
		if (l < QUIET) continue;
		const float y = v->note < 0.0f ? DRUMS : clampf(height(v->note), LOW - 0.04f, HIGH + 0.04f);
		scope_circle(dl, wide * (PAN_X + PAN_W * clampf(v->pan, -1.0f, 1.0f)), y, 0.012f + 0.085f * l, 0xFF);
	}
}

void scope_scene_snes(struct scope_dl *dl, const struct scope_snes *s)
{
	const float wide = widen(dl);
	const bool scope = wide > 1.0f;
	char txt[64];

	if (s->state) {
		scope_text(dl, "SNES TUNES", 0.0f, 0.72f, 0.07f);
		if (s->count > 0) {
			fit(dl, s->title, 32, 0.3f, 0.13f, 1.7f * wide);
			fit(dl, s->game, 28, 0.08f, 0.065f, 1.7f * wide);
		}
		scope_text(dl, s->state, 0.0f, -0.24f, 0.06f);
		if (s->loaded >= 0.0f) bar(dl, -0.36f, 0.4f, s->loaded);
		if (s->count <= 0) return;
		snprintf(txt, sizeof txt, "%d/%d", s->index, s->count);
	} else {
		fit(dl, s->title, 32, 0.86f, scope ? 0.095f : 0.085f, scope ? 2.4f : 1.3f);
		fit(dl, s->game, scope ? 40 : 28, 0.735f, scope ? 0.055f : 0.045f, scope ? 2.4f : 1.3f);
		score(dl, s);
		bar(dl, -0.79f, 0.6f * wide, s->length > 0 ? s->now / (float)s->length : 0.0f);
		snprintf(txt, sizeof txt, "%d/%d   %d:%02d", s->index, s->count, s->seconds / 60, s->seconds % 60);
	}
	const float y = s->state ? -0.62f : -0.91f, hw = scope_text_width(txt, 0.05f) / 2.0f + 0.06f;
	scope_text(dl, txt, 0.0f, y, 0.05f);
	chevron(dl, -hw, y, -1.0f);
	chevron(dl, hw, y, 1.0f);
}
