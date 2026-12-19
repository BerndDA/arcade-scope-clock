/* The strokes' test page, see strokes.h. */
#include "strokes.h"

#include <stdio.h>

static const float brights[] = {1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f};   /* WINDOW's text_bright */
#define N_BRIGHTS ((int)(sizeof brights / sizeof brights[0]))
#define LIST_ORBITS 312   /* padded to this, as judged on the HM 412 (2026-12-20) */

static int win = 5, bright_i;  /* the window's steps each side; WINDOW's brightness */
static float pass_orbits;      /* the last list's orbits per pass, on average */

static const struct {
	const char *s;
	float h;
} rows[] = {
	{"12:45", 0.12f},
	{"AEIX.1", 0.09f},
	{"WIFI 07.3", 0.06f},
};
#define N_ROWS ((int)(sizeof rows / sizeof rows[0]))

static const float strokes[] = {0.4f, 0.2f, 0.1f, 0.05f, 0.02f};   /* horizontal lines, these long */
#define N_STROKES ((int)(sizeof strokes / sizeof strokes[0]))

enum { OFF, THIN, WINDOW, N_COLS };
static const float col_x[N_COLS] = {-0.62f, 0.0f, 0.62f};

/* Orbits per pass from item from on: a shape lit on one pass in every counts that part */
static float orbits_from(const struct scope_dl *dl, int from)
{
	float n = 0.0f;

	for (int i = from; i < dl->n; i++) n += (float)dl->items[i].orbits / (float)(dl->items[i].every > 1 ? dl->items[i].every : 1);
	return n;
}

void strokes_draw(struct scope_dl *dl)
{
	char t[40];
	float col_orbits[N_COLS];

	for (int c = 0; c < N_COLS; c++) {
		int from = dl->n;
		float x = col_x[c], y = 0.6f;

		dl->text_thin = c == OFF ? 0 : SCOPE_TEXT_THIN;
		dl->thin = c == OFF ? 0 : SCOPE_TEXT_THIN;
		if (c == WINDOW) {   /* as a WINDOW build draws text (main.c list_begin) */
			dl->text_window = win;
			dl->text_bright = brights[bright_i];
		}
		for (int r = 0; r < N_ROWS; r++) {
			scope_text(dl, rows[r].s, x, y, rows[r].h);
			y -= rows[r].h + 0.14f;
		}
		int lines = dl->n;
		if (c == WINDOW) dl->bright = brights[bright_i];
		for (int k = 0; k < N_STROKES; k++, y -= 0.09f) scope_line(dl, x - strokes[k] / 2, y, x + strokes[k] / 2, y);
		if (c == WINDOW) scope_dl_window(dl, lines, win);
		dl->thin = 0;
		dl->bright = 1.0f;
		dl->text_window = 0;
		dl->text_bright = 1.0f;
		col_orbits[c] = orbits_from(dl, from);
	}

	/* The headings and the numbers always as before (no thin) */
	dl->text_thin = 0;
	snprintf(t, sizeof t, "WINDOW %d X%.3g", win, (double)brights[bright_i]);
	const char *head[N_COLS] = {"OFF", "THIN 4", t};
	for (int c = 0; c < N_COLS; c++) {
		char o[16];
		scope_text(dl, head[c], col_x[c], 0.84f, 0.055f);
		snprintf(o, sizeof o, "%d ORBITS", (int)(col_orbits[c] + 0.5f));
		scope_text(dl, o, col_x[c], -0.62f, 0.045f);
	}
	scope_line(dl, -0.31f, 0.78f, -0.31f, -0.56f);
	scope_line(dl, 0.31f, 0.78f, 0.31f, -0.56f);
	float hz = pass_orbits > 0.0f ? (float)SCOPE_ORBIT_HZ / pass_orbits : 0.0f;
	snprintf(t, sizeof t, "LIST %d: %d ORBITS %d HZ", LIST_ORBITS, (int)(pass_orbits + 0.5f), (int)(hz + 0.5f));
	scope_text(dl, t, 0.0f, -0.82f, 0.05f);
	scope_dl_fill(dl, LIST_ORBITS);
	pass_orbits = orbits_from(dl, 0);
}

bool strokes_arrow(int c)
{
	int w = win, b = bright_i;

	if (c == 'C' && win < SCOPE_WIN_MAX) win++;
	else if (c == 'D' && win > 1) win--;
	else if (c == 'A' && bright_i + 1 < N_BRIGHTS) bright_i++;
	else if (c == 'B' && bright_i > 0) bright_i--;
	if (w == win && b == bright_i) return false;
	strokes_print();
	return true;
}

void strokes_print(void)
{
	printf("strokes: window %d steps each side, brightness x%.2f (right column), list padded to %d, %d orbits a pass\n", win,
	       (double)brights[bright_i], LIST_ORBITS, (int)(pass_orbits + 0.5f));
}
