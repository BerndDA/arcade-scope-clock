/* The letters' brightness test page, see letters.h. */
#include "letters.h"

#include <stdio.h>

static const int thins[] = {1, 2, 3, 4, 6, 8};
static const int lengths[] = {0, 200, 312, 416, 625};   /* 0: as drawn */
#define N_THINS   ((int)(sizeof thins / sizeof thins[0]))
#define N_LENGTHS ((int)(sizeof lengths / sizeof lengths[0]))

static int thin_i = 3, len_i;   /* thin 4 (SCOPE_TEXT_THIN), as drawn */
static float pass_orbits;      /* the last list's orbits per pass, on average */

static const struct {
	const char *s;
	float h;
} rows[] = {
	{"12:45", 0.19f},
	{"AEIX.1", 0.13f},
	{"WIFI: 07.3", 0.09f},
	{"THE QUICK FOX 1:2", 0.06f},
};
#define N_ROWS ((int)(sizeof rows / sizeof rows[0]))

void letters_draw(struct scope_dl *dl)
{
	char t[40];

	/* The headings and the numbers always as before (no thin) */
	dl->text_thin = 0;
	scope_text(dl, "AS BEFORE", -0.48f, 0.84f, 0.06f);
	if (thins[thin_i] > 1) snprintf(t, sizeof t, "THIN %d", thins[thin_i]);
	else snprintf(t, sizeof t, "THIN OFF");
	scope_text(dl, t, 0.48f, 0.84f, 0.06f);
	scope_line(dl, 0.0f, 0.75f, 0.0f, -0.72f);
	float hz = pass_orbits > 0.0f ? (float)SCOPE_ORBIT_HZ / pass_orbits : 0.0f;
	if (lengths[len_i]) snprintf(t, sizeof t, "LIST %d: %d ORBITS %d HZ", lengths[len_i], (int)(pass_orbits + 0.5f), (int)(hz + 0.5f));
	else snprintf(t, sizeof t, "AS DRAWN: %d ORBITS %d HZ", (int)(pass_orbits + 0.5f), (int)(hz + 0.5f));
	scope_text(dl, t, 0.0f, -0.86f, 0.055f);

	float y = 0.58f;
	for (int r = 0; r < N_ROWS; r++) {
		for (int side = 0; side < 2; side++) {
			dl->text_thin = side ? thins[thin_i] : 0;
			scope_text(dl, rows[r].s, side ? 0.48f : -0.48f, y, rows[r].h);
		}
		dl->text_thin = 0;
		y -= rows[r].h + 0.2f;
	}
	if (lengths[len_i]) scope_dl_fill(dl, lengths[len_i]);

	/* A pass's length on average: a shape lit on one pass in every counts that part */
	float n = 0.0f;
	for (int i = 0; i < dl->n; i++) n += (float)dl->items[i].orbits / (float)(dl->items[i].every > 1 ? dl->items[i].every : 1);
	pass_orbits = n;
}

bool letters_arrow(int c)
{
	int t = thin_i, l = len_i;

	if (c == 'C' && thin_i + 1 < N_THINS) thin_i++;
	else if (c == 'D' && thin_i > 0) thin_i--;
	else if (c == 'A' && len_i > 0) len_i--;
	else if (c == 'B' && len_i + 1 < N_LENGTHS) len_i++;
	if (t == thin_i && l == len_i) return false;
	letters_print();
	return true;
}

void letters_print(void)
{
	printf("letters: thin %d (right column), list %s%d\n", thins[thin_i], lengths[len_i] ? "padded to " : "as drawn, ",
	       lengths[len_i] ? lengths[len_i] : (int)(pass_orbits + 0.5f));
}
