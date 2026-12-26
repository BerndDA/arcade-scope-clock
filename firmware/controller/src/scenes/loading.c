/* See loading.h */
#include "loading.h"

#include <math.h>

#ifdef PICO_BUILD
#include "pico.h"
#define RAM_FUNC(f) __no_inline_not_in_flash_func(f)
#else
#define RAM_FUNC(f) f
#endif

#define BARS  5
#define COINS 2
#define TURN  5.0f              /* the coin, radians a second */
#define LATER 1.15f             /* a mark is aimed at so much later than expected: the bar slows down before it rather than stops */

/* What moves: where it is in the list, and its codes when it is whole */
static int first;
static uint16_t bar_size, bar_left, bar_mid, coin_size[COINS];
static uint8_t bar_orbits;
/* The bar: where it is (core 1's) and where it is going */
static float at, turn_c, turn_s;
static uint32_t last;
static volatile float goal;
static volatile uint32_t due;

void loading_begin(void)
{
	at = goal = 0.0f;
	turn_c = 1.0f;
	turn_s = 0.0f;
	last = due = 0;
}

void loading_mark(uint32_t done, uint32_t next, uint32_t of, uint32_t now, uint32_t us)
{
	due = now + (uint32_t)((float)us * LATER);
	goal = (float)(next > done ? next : done) / (float)of;
}

/* The bar and the coin as they are now */
static void RAM_FUNC(set)(struct scope_dl *dl)
{
	struct scope_orbit *o = dl->items + first;
	const float c = turn_c < 0.0f ? -turn_c : turn_c;

	for (int i = 0; i < COINS; i++, o++) o->sx = (uint16_t)(c * (float)coin_size[i]);
	const int n = (int)(at * (float)bar_orbits + 0.5f);
	for (int i = 0; i < BARS; i++, o++) {
		o->sx = (uint16_t)(at * (float)bar_size);
		o->px = (uint16_t)((float)bar_left + at * (float)((int)bar_mid - (int)bar_left));
		o->orbits = (uint8_t)(n < 1 ? 1 : n);     /* as bright, however long */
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
	/* a turn by a small angle, its length kept at 1 */
	const float a = TURN * 1e-6f * (float)us, x = turn_c - a * turn_s, y = turn_s + a * turn_c, k = 1.5f - 0.5f * (x * x + y * y);
	turn_c = x * k;
	turn_s = y * k;
	set(dl);
}

void loading_draw(struct scope_dl *dl, const char *name)
{
	const float L = -.72f, R = .72f, T = -.42f, B = -.6f;

	scope_text(dl, name, 0, -.1f, .16f);
	scope_text(dl, "LOADING", 0, -.77f, .08f);
	scope_line(dl, L, T, R, T);
	scope_line(dl, R, T, R, B);
	scope_line(dl, R, B, L, B);
	scope_line(dl, L, B, L, T);
	first = dl->n;
	scope_ellipse(dl, 0, .46f, .24f, .3f, 0xFF);
	scope_ellipse(dl, 0, .46f, .11f, .17f, 0xFF);
	const float l = L + .03f, r = R - .03f;
	for (int i = 0; i < BARS; i++) {
		const float y = B + (T - B) * ((float)i + 1.0f) / (float)(BARS + 1);
		scope_line(dl, l, y, r, y);
	}
	for (int i = 0; i < COINS; i++) coin_size[i] = dl->items[first + i].sx;
	const struct scope_orbit *b = &dl->items[first + COINS];
	bar_size = b->sx;
	bar_mid = b->px;
	bar_orbits = b->orbits;
	scope_line(dl, l, 0, l + .001f, 0);      /* only its place: where the bars begin */
	bar_left = dl->items[--dl->n].px;
	set(dl);
}
