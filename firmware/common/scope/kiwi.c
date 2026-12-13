/*
 * KIWI DES SCHICKSALS. See game.h. The name and, below it, a kiwi cut in
 * half. Fire spins its seeds (KIWI_SPIN s, slowing down), then one of the
 * answers of kiwidesschicksals.de stands in its place, picked at random
 * (never the same twice in a row; kiwi_answers.c, made by make kiwi-answers),
 * word-wrapped and as large as fits the round screen. Fire again asks again;
 * after KIWI_SHOW s the kiwi comes back, so no text stands for long.
 *
 * The kiwi is traced from an app icon (a kiwi slice, flat colours), in
 * fractions of the fruit's radius: the brown skin (0.90..1) and the pale
 * core (0.26) are filled with circles close enough to merge on the tube (the
 * outermost and innermost half a spot inside the edge, so the filled band
 * ends where the drawing's does), and each of the 24 black seeds is a small
 * filled oval (KIWI_SEED_LINES short lines side by side). The
 * seeds sit where the drawing has them (0.31..0.47), with a little fixed
 * unevenness added: angle ±3°, tilt from radial ±8°, length ±10 %.
 */
#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define KIWI_X 0.0f
#define KIWI_Y (-0.2f)
#define KIWI_R 0.78f          /* the bottom at -0.98, well inside the tube's edge */
#define KIWI_SKIN 0.90f       /* the skin's inner edge, of KIWI_R */
#define KIWI_CORE 0.26f       /* the core's radius, of KIWI_R */
#define KIWI_FILL 0.012f      /* between the filling circles (0.3 mm on the DG7-32), about the spot */
#define KIWI_SEED_W 0.012f    /* a seed's half width to its outer lines' middles (the drawing's 0.014 to the edge) */
#define KIWI_SEED_LINES 5
#define KIWI_SPIN 1.5f        /* s the seeds spin before the answer */
#define KIWI_TURNS 2.5f       /* turns they make in that time */
#define KIWI_SHOW 30.0f       /* s an answer stands */

/* Where an answer may go: lines centred on x, between the title and the
 * bottom (-1: no shape's centre may lie further out than ±1, the range of
 * the centre DAC), inside a circle of TEXT_R (the tube's edge 1.3, less a margin) and
 * at most TEXT_W wide; cap heights from TEXT_H_MAX down to TEXT_H_MIN, the
 * lines TEXT_PITCH cap heights apart */
#define TEXT_TOP 0.66f
#define TEXT_BOTTOM (-1.0f)
#define TEXT_R 1.2f
#define TEXT_W 2.1f
#define TEXT_H_MAX 0.16f
#define TEXT_H_MIN 0.045f
#define TEXT_PITCH 1.75f
#define TEXT_LINES 16

extern const int kiwi_answer_count;   /* kiwi_answers.c */
extern const char kiwi_answers[];

/* Each seed: angle (degrees, counter-clockwise from the right), inner and
 * outer end (of KIWI_R), tilt from radial (degrees) */
static const float seeds[24][4] = {
	{358.1f, 0.324f, 0.458f, -3.9f}, {15.6f, 0.327f, 0.451f, 4.6f},   {29.0f, 0.341f, 0.455f, -1.1f},
	{48.8f, 0.328f, 0.443f, 3.5f},   {60.2f, 0.325f, 0.464f, -7.5f},  {73.1f, 0.333f, 0.463f, -1.9f},
	{86.6f, 0.309f, 0.442f, -4.5f},  {102.0f, 0.314f, 0.443f, -4.3f}, {115.1f, 0.308f, 0.437f, -7.7f},
	{133.7f, 0.318f, 0.447f, -5.0f}, {150.8f, 0.303f, 0.437f, -2.7f}, {165.3f, 0.325f, 0.449f, -1.2f},
	{181.6f, 0.303f, 0.431f, 1.4f},  {197.8f, 0.311f, 0.439f, 1.4f},  {210.0f, 0.328f, 0.451f, -1.4f},
	{228.3f, 0.331f, 0.460f, 2.8f},  {243.2f, 0.316f, 0.447f, 4.5f},  {257.5f, 0.326f, 0.451f, -7.5f},
	{269.4f, 0.339f, 0.479f, 1.5f},  {283.5f, 0.330f, 0.451f, 7.7f},  {299.1f, 0.329f, 0.463f, -4.3f},
	{311.0f, 0.332f, 0.471f, -0.7f}, {326.6f, 0.338f, 0.465f, -7.9f}, {346.6f, 0.332f, 0.460f, 3.8f},
};

enum { KIWI, SPIN, ANSWER };
static int state, answer = -1;
static float t;            /* s in the state */
static bool held;          /* fire was down last frame: an answer per press */

/* The answer's layout: its lines (in text, each ended by \0), their centres
 * and the cap height */
static char text[512];
static const char *line[TEXT_LINES];
static float line_y[TEXT_LINES], text_h;
static int lines;

static const char *answer_text(int i)
{
	const char *s = kiwi_answers;

	while (i-- > 0) s += strlen(s) + 1;
	return s;
}

/* The width line i of n may take at cap height h: the chord of the circle
 * at its glyphs' top or bottom (umlauts above, descenders below), whichever
 * is further out */
static float line_width(int i, int n, float h)
{
	float y = 0.5f * (TEXT_TOP + TEXT_BOTTOM) + ((float)(n - 1) * 0.5f - (float)i) * TEXT_PITCH * h;
	float e = fmaxf(fabsf(y + 0.75f * h), fabsf(y - 0.85f * h));
	float w = e < TEXT_R ? 2.0f * sqrtf(TEXT_R * TEXT_R - e * e) : 0.0f;

	return fminf(w, TEXT_W);
}

/* Greedy word wrap of s into n lines at cap height h, each at most k times
 * its width; true if it fits. With out, the lines go into text and line[]. */
static bool wrap(const char *s, int n, float h, float k, bool out)
{
	char buf[512];
	int li = 0, used = 0;

	buf[0] = 0;
	while (*s) {
		while (*s == ' ') s++;
		const char *e = s;
		while (*e && *e != ' ') e++;
		if (e == s) break;
		size_t bl = strlen(buf), wl = (size_t)(e - s);
		char try[512];
		if (bl + wl + 2 > sizeof try) return false;
		memcpy(try, buf, bl);
		if (bl) try[bl++] = ' ';
		memcpy(try + bl, s, wl);
		try[bl + wl] = 0;
		if (scope_text_width(try, h) <= k * line_width(li, n, h)) {
			memcpy(buf, try, bl + wl + 1);
			s = e;
			continue;
		}
		if (!buf[0] || li + 1 >= n) return false;   /* a word too wide for its line, or out of lines */
		if (out) {
			size_t l = strlen(buf) + 1;
			if (used + (int)l > (int)sizeof text) return false;
			memcpy(text + used, buf, l);
			line[li] = text + used;
			used += (int)l;
		}
		li++;
		buf[0] = 0;
	}
	if (out) {
		size_t l = strlen(buf) + 1;
		if (used + (int)l > (int)sizeof text) return false;
		memcpy(text + used, buf, l);
		line[li] = text + used;
		lines = li + 1;
	}
	return true;
}

/* The largest cap height at which s fits, in as few lines as it takes there,
 * the lines then made as even as they can be in that many */
static void layout(const char *s)
{
	for (float h = TEXT_H_MAX; h >= TEXT_H_MIN; h -= 0.005f) {
		for (int n = 1; n <= TEXT_LINES; n++) {
			if ((float)(n - 1) * TEXT_PITCH * h + 1.6f * h > TEXT_TOP - TEXT_BOTTOM) break;
			if (!wrap(s, n, h, 1.0f, false)) continue;
			float lo = 0.3f, hi = 1.0f;   /* the narrowest that still fits in n lines */
			for (int j = 0; j < 12; j++) {
				float k = 0.5f * (lo + hi);
				if (wrap(s, n, h, k, false)) hi = k;
				else lo = k;
			}
			wrap(s, n, h, hi, true);
			text_h = h;
			for (int i = 0; i < lines; i++)
				line_y[i] = 0.5f * (TEXT_TOP + TEXT_BOTTOM) + ((float)(lines - 1) * 0.5f - (float)i) * TEXT_PITCH * h;
			return;
		}
	}
	/* Too long even at the smallest size (none of today's answers): its start */
	snprintf(text, sizeof text, "%.40s ...", s);
	line[0] = text;
	line_y[0] = 0.5f * (TEXT_TOP + TEXT_BOTTOM);
	text_h = TEXT_H_MIN;
	lines = 1;
}

static void ask(void)
{
	int n = kiwi_answer_count, i = (int)(scope_rand() % (uint32_t)(n > 1 ? n - 1 : 1));

	if (n > 1 && answer >= 0 && i >= answer) i++;   /* never the same twice in a row */
	answer = n > 0 ? i : -1;
	if (answer >= 0) layout(answer_text(answer));
	state = SPIN;
	t = 0.0f;
}

void kiwi_reset(bool attract)
{
	(void)attract;   /* nothing plays by itself: the kiwi waits */
	state = KIWI;
	t = 0.0f;
	held = true;     /* the press that picked the game doesn't ask yet */
}

void kiwi_update(float dt, struct scope_input in)
{
	t += dt;
	if (in.fire && !held && kiwi_answer_count > 0) ask();
	held = in.fire;
	if (state == SPIN && t >= KIWI_SPIN) {
		state = answer >= 0 ? ANSWER : KIWI;
		t = 0.0f;
		scope_sfx(SCOPE_SFX_SQUISH);   /* someone stepped on the kiwi */
	} else if (state == ANSWER && t >= KIWI_SHOW) {
		state = KIWI;
		t = 0.0f;
	}
}

void kiwi_show(int i)
{
	if (i < 0 || i >= kiwi_answer_count) return;
	answer = i;
	layout(answer_text(i));
	state = ANSWER;
	t = 0.0f;
}

/* One seed: lines along its axis side by side, the outer ones shorter: a
 * filled oval with round ends */
static void seed(struct scope_dl *dl, const float *s, float turn)
{
	const float deg = SCOPE_TAU / 360.0f;
	float a = s[0] * deg + turn, ux = cosf(a + s[3] * deg), uy = sinf(a + s[3] * deg);   /* along */
	float mid = 0.5f * (s[1] + s[2]) * KIWI_R, half = 0.5f * (s[2] - s[1]) * KIWI_R;
	float mx = KIWI_X + mid * cosf(a), my = KIWI_Y + mid * sinf(a);

	for (int i = 0; i < KIWI_SEED_LINES; i++) {
		float k = 2.0f * (float)i / (KIWI_SEED_LINES - 1) - 1.0f;   /* -1..1 across */
		float f = 0.8f * k, l = half * sqrtf(1.0f - f * f);
		float cx = mx - uy * k * KIWI_SEED_W, cy = my + ux * k * KIWI_SEED_W;
		scope_line(dl, cx - ux * l, cy - uy * l, cx + ux * l, cy + uy * l);
	}
}

/* A filled ring from r0 to r1 (r0 0: a disc): circles evenly spaced, at
 * most KIWI_FILL apart, the first and last half a spot inside the edges */
static void fill(struct scope_dl *dl, float r0, float r1)
{
	float a = r0 > 0.0f ? r0 + 0.5f * KIWI_FILL : 0.0f, b = r1 - 0.5f * KIWI_FILL;
	int n = (int)ceilf((b - a) / KIWI_FILL);

	for (int i = 0; i <= n; i++) scope_circle(dl, KIWI_X, KIWI_Y, b - (b - a) * (float)i / (float)n, 0xFF);
}

void kiwi_draw(struct scope_dl *dl)
{
	scope_text(dl, "KIWI DES SCHICKSALS", 0.0f, 0.82f, 0.1f);

	if (state == ANSWER) {
		for (int i = 0; i < lines; i++) scope_text(dl, line[i], 0.0f, line_y[i], text_h);
		return;
	}
	float turn = 0.0f;   /* fast at first, slowing to a stop: 1 - (1 - t/T)^3 */
	if (state == SPIN) {
		float u = 1.0f - fminf(t / KIWI_SPIN, 1.0f);
		turn = -KIWI_TURNS * SCOPE_TAU * (1.0f - u * u * u);   /* clockwise */
	}
	fill(dl, KIWI_SKIN * KIWI_R, KIWI_R);   /* skin */
	fill(dl, 0.0f, KIWI_CORE * KIWI_R);     /* core, down to a dot */
	for (int i = 0; i < 24; i++) seed(dl, seeds[i], turn);
}
