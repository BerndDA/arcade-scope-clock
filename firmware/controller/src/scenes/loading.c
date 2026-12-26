/* See loading.h */
#include "loading.h"

#ifdef PICO_BUILD
#include "pico.h"
#define RAM_FUNC(f) __no_inline_not_in_flash_func(f)
#else
#define RAM_FUNC(f) f
#endif

#define BARS  LOADING_BARS
#define COINS LOADING_COINS
#define TURN  5.0f              /* the coin, radians a second */
#define LATER 1.15f             /* a mark is aimed at so much later than expected: the bar slows down before it rather than stops */
#define SWEEP 1.4f              /* searching: seconds from one end to the other */
#define PIECE 0.22f             /* and how much of the bar goes */

struct loading_moves loading_moves;
/* The bar: where it is (core 1's) and where it is going */
static float at, turn_c, turn_s, sweep;
static uint32_t last;
static volatile float goal;
static volatile uint32_t due;
static volatile bool searching;

void loading_begin(void)
{
	at = goal = 0.0f;
	turn_c = 1.0f;
	turn_s = sweep = 0.0f;
	last = due = 0;
	searching = false;
}

void loading_search(bool on) { searching = on; }

void loading_mark(uint32_t done, uint32_t next, uint32_t of, uint32_t now, uint32_t us)
{
	due = now + (uint32_t)((float)us * LATER);
	goal = (float)(next > done ? next : done) / (float)of;
}

/* The bar and the coin as they are now */
static void RAM_FUNC(set)(struct scope_dl *dl)
{
	const struct loading_moves *m = &loading_moves;
	struct scope_orbit *o = dl->items;
	const float c = turn_c < 0.0f ? -turn_c : turn_c;
	float from = 0.0f, part = at;

	if (searching) {
		const float s = sweep < 1.0f ? sweep : 2.0f - sweep;
		from = s * s * (3.0f - 2.0f * s) * (1.0f - PIECE);      /* slower at the ends */
		part = PIECE;
	}
	for (int i = 0; i < COINS; i++, o++) o->sx = (uint16_t)(c * (float)m->coin_size[i]);
	const int n = (int)(part * (float)m->bar_orbits + 0.5f);
	for (int i = 0; i < BARS; i++, o++) {
		o->sx = (uint16_t)(part * (float)m->bar_size);
		o->px = (uint16_t)((float)m->bar_left + (2.0f * from + part) * (float)((int)m->bar_mid - (int)m->bar_left));
		o->orbits = (uint8_t)(n < 1 ? 1 : n);     /* as bright, however long */
		o->mask = part < 0.004f ? 0 : 0xFF;       /* none yet: no dots */
	}
}

void RAM_FUNC(loading_tick)(struct scope_dl *dl, uint32_t now)
{
	uint32_t us = last ? now - last : 0;

	last = now;
	if (us > 50000) us = 50000;
	const int32_t left = (int32_t)(due - now);
	const float to = goal;
	if (to > at) at += left > (int32_t)us ? (to - at) * (float)us / (float)left : to - at;
	sweep += 1e-6f / SWEEP * (float)us;
	if (sweep >= 2.0f) sweep -= 2.0f;
	/* a turn by a small angle, its length kept at 1 */
	const float a = TURN * 1e-6f * (float)us, x = turn_c - a * turn_s, y = turn_s + a * turn_c, k = 1.5f - 0.5f * (x * x + y * y);
	turn_c = x * k;
	turn_s = y * k;
	set(dl);
}

void loading_frame(struct scope_dl *dl)
{
	const float L = -.72f, R = .72f, T = -.42f, B = -.6f, l = L + .03f, r = R - .03f;
	struct loading_moves m;

	dl->n = 0;
	scope_ellipse(dl, 0, .46f, .24f, .3f, 0xFF);
	scope_ellipse(dl, 0, .46f, .11f, .17f, 0xFF);
	for (int i = 0; i < BARS; i++) {
		const float y = B + (T - B) * ((float)i + 1.0f) / (float)(BARS + 1);
		scope_line(dl, l, y, r, y);
	}
	for (int i = 0; i < COINS; i++) m.coin_size[i] = dl->items[i].sx;
	m.bar_size = dl->items[COINS].sx;
	m.bar_mid = dl->items[COINS].px;
	m.bar_orbits = dl->items[COINS].orbits;
	scope_line(dl, l, 0, l + .001f, 0);      /* only its place: where the bars begin */
	m.bar_left = dl->items[--dl->n].px;
	loading_moves = m;
	scope_line(dl, L, T, R, T);
	scope_line(dl, R, T, R, B);
	scope_line(dl, R, B, L, B);
	scope_line(dl, L, B, L, T);
}
void loading_name(struct scope_dl *dl, const char *name) { scope_text(dl, name, 0, -.1f, .16f); }
void loading_text(struct scope_dl *dl, const char *text) { scope_text(dl, text, 0, -.77f, .08f); }

void loading_draw(struct scope_dl *dl, const char *name)
{
	loading_frame(dl);
	loading_name(dl, name);
	loading_text(dl, "LOADING");
	set(dl);
}
