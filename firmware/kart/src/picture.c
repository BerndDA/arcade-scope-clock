/* The game's strokes (scene.c) into the clock's display lists, which ../controller/src/output/beam.c shows */
#include "picture.h"

#include <stdio.h>

#include "beam.h"
#include "scope.h"
#include "settings.h"

#include <scene.h>      /* F-Zero (../../fzero) has its own */
#include "usbview.h"

#define BRIGHT 3.0f             /* the strokes' repeats, times the usual; the dim ones 1, dim ellipses 2: as in the clock's VIDEO scene */
#define LEAST  0.5f
#ifndef PIC_ORBITS              /* Kart and Super Mario World have more: their CMakeLists.txt */
#define PIC_ORBITS 490          /* 60 pictures a second have 520; a longer one is shown fewer times a second, the game runs on */
#endif

bool picture_wide;
static struct scope_dl *dl;
static const struct scope_dl *last;
static int most_strokes, most_orbits, darker;

static void begin(void)
{
	scope_dl_begin(dl, 0.0f, 0.0f);
	scope_dl_round(dl, picture_wide ? 0.0f : SCOPE_TUBE_R);
	if (settings.round) scope_dl_gain(dl, SCOPE_TUBE_GAIN_X, SCOPE_TUBE_GAIN_Y);
	else scope_dl_gain(dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
}
static void take(void) { dl = beam_frame_begin(); usbview_reuse(dl); }

/* smkmenus.c's letters, as shapes, by way of the list that is filled afterwards */
struct scope_dl *picture_list(void) { return dl; }

/* The list's orbits, with its bright strokes that bright */
static int as_bright(float bright)
{
	int orbits = 0;

	for (int i = 0; i < dl->n; i++) {
		struct scope_orbit *o = &dl->items[i];
		if (o->every) {
			const float r = o->path_len * (1.0f / SCOPE_LREF) * bright + 0.5f;
			o->orbits = (uint8_t)(r < 1.0f ? 1.0f : r > 16.0f ? 16.0f : r);
		}
		orbits += o->orbits;
	}
	return orbits;
}

/* Full of strokes: the bright ones darker, as little as makes the frame fit, in eighths */
static void fit(void)
{
	int orbits = scope_dl_orbits(dl);

	if (orbits > PIC_ORBITS) {
		int fits = (int)(LEAST * 8.0f), not = (int)(BRIGHT * 8.0f);     /* (the least is taken, fitting or not) */
		darker++;
		while (not - fits > 1) {
			const int k = (fits + not) / 2;
			if (as_bright((float)k / 8.0f) <= PIC_ORBITS) fits = k; else not = k;
		}
		orbits = as_bright((float)fits / 8.0f);
	}
	for (int i = 0; i < dl->n; i++) dl->items[i].every = 1;
	if (orbits > most_orbits) most_orbits = orbits;
}

void picture_frame(struct console *c)
{
	static struct smk_shape s[SMK_SHAPES];

	take();
	const int n = scene_draw(c, picture_wide, s, SMK_SHAPES);
	begin();
	for (int i = 0; i < n; i++) {
		const bool dim = s[i].part == SMK_BACK;
		const int k = dl->n;
		dl->bright = !dim ? BRIGHT : s[i].kind == SMK_LINE ? 1.0f : 2.0f;
		if (s[i].kind == SMK_LINE) scope_line(dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3]);
		else scope_ellipse(dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3], s[i].mask);
#ifdef PIC_DIM_SHORT      /* Super Mario World (../../marioworld): a short line dim, too, as in VIDEO */
		if (dim) scope_dl_window_short(dl, k);
#endif
		for (int j = k; j < dl->n; j++) dl->items[j].every = !dim;   /* until fit() is done */
	}
	fit();
	if (settings_edge()) scope_edge_mark(dl, settings.round);
	beam_frame_publish(dl);
	usbview_frame(dl, picture_wide);
	last = dl;
	if (n > most_strokes) most_strokes = n;
}

void picture_text(const char *line1, const char *line2)
{
	take();
	begin();
	scope_text(dl, line1, 0.0f, 0.1f, 0.14f);
	scope_text(dl, line2, 0.0f, -0.15f, 0.075f);
	beam_frame_publish(dl);
	last = dl;
}

void picture_stats(int *strokes, int *orbits, int *dark)
{
	*strokes = most_strokes; *orbits = most_orbits; *dark = darker;
	most_strokes = most_orbits = darker = 0;
}

void picture_print(void)
{
	if (!last) return;
	printf("picture %d %d %d\n", last->n, last->dropped, scope_dl_orbits(last));
	for (int i = 0; i < last->n; i++) {
		const struct scope_orbit *o = &last->items[i];
		float cx, cy, rx, ry;
		scope_orbit_shape(last, o, &cx, &cy, &rx, &ry);
		printf("%d %d %d %d %d %d %d %d\n", (int)(cx * 1e4f), (int)(cy * 1e4f), (int)(rx * 1e4f), (int)(ry * 1e4f), SCOPE_MUX_SEL(o->mux), o->mask, o->orbits, o->every);
	}
	printf("end\n");
}
