/* See show.h */
#include "show.h"

#include "boot.h"
#include "hardware/timer.h"

#include "beam.h"
#include "calib.h"
#include "loading.h"
#include "settings.h"

struct shape { uint16_t sx, sy, px, py; uint8_t mux, mask, orbits, every; };
#include "pictures.h"

#define TEXTS 3
#define NAMES ((int)(sizeof ends / sizeof *ends) - 1 - TEXTS)
_Static_assert(sizeof shapes / sizeof *shapes <= SCOPE_DL_MAX, "a list has room for all");

static unsigned name;
static float gx, gy;
static int now = -1;
static bool started, begun;

static uint16_t centre(uint16_t c, float g) { return (uint16_t)(((float)c - 2047.5f) * g + 2048.0f); }
static void part(struct scope_dl *dl, int k)
{
	for (int i = k ? ends[k - 1] : 0; i < ends[k]; i++) {
		const struct shape *s = &shapes[i];
		dl->items[dl->n++] = (struct scope_orbit){.sx = (uint16_t)((float)s->sx * gx), .sy = (uint16_t)((float)s->sy * gy),
			.px = centre(s->px, gx), .py = centre(s->py, gy), .mux = s->mux, .mask = s->mask, .orbits = s->orbits, .every = s->every};
	}
}

void show(enum show what)
{
	if (!started || now == (int)what) return;
	now = (int)what;
	loading_search(what != SHOW_LOADS && !begun);
	struct scope_dl *dl = beam_frame_begin();
	dl->n = 0;
	part(dl, 0);
	part(dl, 1 + (int)name);
	part(dl, 1 + NAMES + (int)what);
	beam_frame_publish(dl);
}

void show_start(unsigned program)
{
	struct stream_cfg cfg;

	name = program < (unsigned)NAMES ? program : 0;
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
	show(SHOW_WIFI);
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
