/* See show.h */
#include "show.h"

#include <string.h>

#include "boot.h"
#include "hardware/timer.h"

#include "beam.h"
#include "calib.h"
#include "loading.h"
#include "settings.h"

struct shape { uint16_t sx, sy, px, py; uint8_t mux, mask, orbits, every; };
#include "pictures.h"

static const char *name;
static float gx, gy;
static int now = -1;
static bool started, begun;

static uint16_t centre(uint16_t c, float g) { return (uint16_t)(((float)c - 2047.5f) * g + 2048.0f); }
/* right: so many codes */
static void part(struct scope_dl *dl, int k, float right)
{
	for (int i = k ? ends[k - 1] : 0; i < ends[k] && dl->n < SCOPE_DL_MAX; i++) {
		const struct shape *s = &shapes[i];
		dl->items[dl->n++] = (struct scope_orbit){.sx = (uint16_t)((float)s->sx * gx), .sy = (uint16_t)((float)s->sy * gy),
			.px = (uint16_t)(((float)s->px + right - 2047.5f) * gx + 2048.0f), .py = centre(s->py, gy), .mux = s->mux, .mask = s->mask, .orbits = s->orbits, .every = s->every};
	}
}
/* The name in the middle; a letter's shapes are where it would be if it began there */
static void letters(struct scope_dl *dl)
{
	const char *at;
	float w = -GAP;

	for (const char *c = name; *c; c++) w += (at = strchr(font, *c)) ? wide[at - font] : 0;
	w /= -2.0f;
	for (const char *c = name; *c; c++) {
		if (!(at = strchr(font, *c))) continue;
		part(dl, LETTERS + (int)(at - font), w);
		w += wide[at - font];
	}
}

void show_name(const char *n) { name = n; now = -1; }
void show(enum show what)
{
	if (!started || now == (int)what) return;
	now = (int)what;
	loading_search(what != SHOW_LOADS && !begun);
	struct scope_dl *dl = beam_frame_begin();
	dl->n = 0;
	part(dl, 0, 0);
	letters(dl);
	part(dl, 1 + (int)what, 0);
	beam_frame_publish(dl);
}

void show_start(const char *n)
{
	struct stream_cfg cfg;

	name = n;
	gx = settings.round ? SCOPE_TUBE_GAIN_X : SCOPE_FIT_GAIN;
	gy = settings.round ? SCOPE_TUBE_GAIN_Y : SCOPE_FIT_GAIN;
	loading_moves = moves;
	loading_moves.bar_size = (uint16_t)((float)moves.bar_size * gx);
	loading_moves.bar_left = centre(moves.bar_left, gx);
	loading_moves.bar_mid = centre(moves.bar_mid, gx);
	for (int i = 0; i < LOADING_COINS; i++) loading_moves.coin_size[i] = (uint16_t)((float)moves.coin_size[i] * gx);
	loading_begin();
	calib_cfg(&cfg);
	beam_animate(loading_tick);
	beam_start(&cfg);       /* before the Wi-Fi: it claims its PIO and DMA */
	started = true;
	show(SHOW_STICK);
}

void show_mark(uint32_t done, uint32_t next, uint32_t of, uint32_t us)
{
	begun = true;
	loading_mark(done, next, of, time_us_32(), us);
}

void show_end(void)
{
	struct beam_stats s;

	if (!started) return;
	beam_get_stats(&s, 0);
	BOOT_LATE = (s.fill_us > 0xFFFF ? 0xFFFF : s.fill_us) << 16 | (s.late > 0xFFFF ? 0xFFFF : s.late);
	beam_pause();
}
