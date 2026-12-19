/* The strokes' test page, see strokes.h. */
#include "strokes.h"

#include <stdio.h>

static const int lengths[] = {0, 200, 312, 416, 625};   /* 0: as drawn */
#define N_LENGTHS ((int)(sizeof lengths / sizeof lengths[0]))

static int win = 5, len_i;     /* the window's steps each side; the list as drawn */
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
		for (int r = 0; r < N_ROWS; r++) {
			scope_text(dl, rows[r].s, x, y, rows[r].h);
			y -= rows[r].h + 0.14f;
		}
		for (int k = 0; k < N_STROKES; k++, y -= 0.09f) scope_line(dl, x - strokes[k] / 2, y, x + strokes[k] / 2, y);
		dl->thin = 0;
		if (c == WINDOW) scope_dl_window(dl, from, win);
		col_orbits[c] = orbits_from(dl, from);
	}

	/* The headings and the numbers always as before (no thin) */
	dl->text_thin = 0;
	snprintf(t, sizeof t, "WINDOW %d", win);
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
	if (lengths[len_i]) snprintf(t, sizeof t, "LIST %d: %d ORBITS %d HZ", lengths[len_i], (int)(pass_orbits + 0.5f), (int)(hz + 0.5f));
	else snprintf(t, sizeof t, "AS DRAWN: %d ORBITS %d HZ", (int)(pass_orbits + 0.5f), (int)(hz + 0.5f));
	scope_text(dl, t, 0.0f, -0.82f, 0.05f);
	if (lengths[len_i]) scope_dl_fill(dl, lengths[len_i]);
	pass_orbits = orbits_from(dl, 0);
}

bool strokes_arrow(int c)
{
	int w = win, l = len_i;

	if (c == 'C' && win < SCOPE_WIN_MAX) win++;
	else if (c == 'D' && win > 1) win--;
	else if (c == 'A' && len_i > 0) len_i--;
	else if (c == 'B' && len_i + 1 < N_LENGTHS) len_i++;
	if (w == win && l == len_i) return false;
	strokes_print();
	return true;
}

void strokes_print(void)
{
	printf("strokes: window %d steps each side (right column), list %s%d\n", win, lengths[len_i] ? "padded to " : "as drawn, ",
	       lengths[len_i] ? lengths[len_i] : (int)(pass_orbits + 0.5f));
}
