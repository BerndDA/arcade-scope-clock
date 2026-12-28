/*
 * Display list: lines, ellipses and text become orbits with their DAC codes.
 * See scope.h.
 */
#include "scope.h"

#include <math.h>

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
/* Math.round: half up */
static inline int round_half_up(float v) { return (int)floorf(v + 0.5f); }

static uint16_t size_code(float a) { return (uint16_t)clampf((float)round_half_up(a / SCOPE_SIZE_FULL * 65535.0f), 0.0f, 65535.0f); }
static uint16_t pos_code(float v) { return (uint16_t)clampf((float)round_half_up((v + 1.0f) / 2.0f * 4095.0f), 0.0f, 4095.0f); }

void scope_dl_begin(struct scope_dl *dl, float ox, float oy)
{
	dl->ox = ox;
	dl->oy = oy;
	dl->bright = 1.0f;
	dl->thin = 0;
	dl->text_thin = SCOPE_TEXT_THIN;
	dl->text_window = 0;
	dl->text_bright = 1.0f;
	dl->n = 0;
	dl->dropped = 0;
	dl->phase = 0;
	dl->phase_from = 0;
	dl->phase_nowait = false;
}

void scope_dl_round(struct scope_dl *dl, float r) { dl->round_r = r > 0.0f ? r : 0.0f; }

void scope_dl_box(struct scope_dl *dl, float x, float y)
{
	dl->box_x = x;
	dl->box_y = y;
}

void scope_dl_gain(struct scope_dl *dl, float gx, float gy)
{
	dl->gain_x = gx;
	dl->gain_y = gy;
}

float scope_dl_reach(const struct scope_dl *dl, float tube)
{
	return dl->box_x > 0.0f ? dl->box_x / (dl->gain_x > 0.0f ? dl->gain_x : 1.0f) - 0.05f : tube;   /* (the drift: 0.03) */
}

static float gain_x(const struct scope_dl *dl) { return dl->gain_x > 0.0f ? dl->gain_x : 1.0f; }
static float gain_y(const struct scope_dl *dl) { return dl->gain_y > 0.0f ? dl->gain_y : 1.0f; }

void scope_dl_thin_limit(struct scope_dl *dl, int max_orbits)
{
	if (scope_dl_orbits(dl) <= max_orbits) {
		return;
	}
	for (int i = 0; i < dl->n; i++) {
		dl->items[i].every = 1;
	}
}

int scope_dl_orbits(const struct scope_dl *dl)
{
	int n = 0;
	for (int i = 0; i < dl->n; i++) {
		n += dl->items[i].orbits;
	}
	return n;
}

void scope_dl_fill(struct scope_dl *dl, int orbits)
{
	for (int left = orbits - scope_dl_orbits(dl); left > 0 && dl->n < SCOPE_DL_MAX; left -= 16) {
		struct scope_orbit *o = &dl->items[dl->n++];
		*o = (struct scope_orbit){ .px = 2048, .py = 2048, .mux = SCOPE_MUX_ZERO, .orbits = (uint8_t)(left < 16 ? left : 16) };
		scope_orbit_set_phase(o, dl->phase);
	}
}

/* Orbits for the cosine filter to follow a change of phase from p0 to p1 (scope_orbit_phase) on a
 * shape amp high (output units): what's left of the step, amp |e^(i delta) - 1|, falls by e every
 * Q / pi orbits, down to SCOPE_PHASE_TOL */
static int settle_orbits(unsigned p0, unsigned p1, float amp)
{
	float delta = ((float)p1 - (float)p0) * SCOPE_TAU / (float)SCOPE_PHASE_UNITS;
	float err = amp * 2.0f * fabsf(sinf(delta / 2.0f));
	return err > SCOPE_PHASE_TOL ? (int)ceilf(SCOPE_FILTER_Q / 3.14159265f * logf(err / SCOPE_PHASE_TOL)) : 0;
}

/* The orbits from i on (shapes on the sine, dark orbits) as the time the cosine square switches
 * to phase p: their orbits. One lit on one pass in every (thin) is left out on the others: it
 * doesn't count. (Windowed later, a line's orbits change: scope_dl_window before a tilted ellipse.) */
static int phase_tail(struct scope_dl *dl, int i, unsigned p)
{
	int have = 0;
	for (; i < dl->n; i++) {
		scope_orbit_set_phase(&dl->items[i], p);
		if (dl->items[i].every <= 1) {
			have += dl->items[i].orbits;
		}
	}
	return have;
}

/* Dark orbits at the centre while the filter settles to phase p */
static void dark_orbits(struct scope_dl *dl, int orbits, unsigned p)
{
	for (; orbits > 0 && dl->n < SCOPE_DL_MAX; orbits -= 16) {
		struct scope_orbit *o = &dl->items[dl->n++];
		*o = (struct scope_orbit){ .px = pos_code(0.0f), .py = pos_code(0.0f), .mux = SCOPE_MUX_ZERO, .orbits = (uint8_t)(orbits < 16 ? orbits : 16) };
		scope_orbit_set_phase(o, p);
	}
}

/* Before a shape on the cosine with phase p, amp high: the orbits since the last one switch the
 * square wave early, dark orbits make up what they don't cover */
static void phase_to(struct scope_dl *dl, unsigned p, float amp)
{
	if (p == dl->phase) {
		return;
	}
	if (dl->phase_nowait) {
		dl->phase = (uint16_t)p;   /* the square wave switches with the shape: the filter catches up while it's drawn */
		return;
	}
	int need = settle_orbits(dl->phase, p, amp);
	int have = phase_tail(dl, dl->phase_from, p);
	dark_orbits(dl, need - have, p);
	dl->phase = (uint16_t)p;
}

void scope_dl_settle(struct scope_dl *dl)
{
	int first = 0;
	while (first < dl->n && SCOPE_MUX_SEL(dl->items[first].mux) != SCOPE_MUX_COS) {
		first++;
	}
	if (first == dl->n || dl->phase_nowait) {
		return;   /* nothing on the cosine, or no waiting */
	}
	const struct scope_orbit *f = &dl->items[first];
	unsigned p = scope_orbit_phase(f);
	if (p == dl->phase) {
		return;
	}
	/* The orbits before the first shape already have its phase (phase_to) */
	int head = 0;
	for (int i = 0; i < first; i++) {
		head += dl->items[i].every <= 1 ? dl->items[i].orbits : 0;
	}
	int need = settle_orbits(dl->phase, p, (float)f->sy / 65535.0f * SCOPE_SIZE_FULL);
	int have = phase_tail(dl, dl->phase_from, p) + head;
	dark_orbits(dl, need - have, p);
	dl->phase = (uint16_t)p;
	dl->phase_from = dl->n;
}

/* A line as scope_dl_window makes it; false if it stays as it is */
static bool window_one(const struct scope_dl *dl, const struct scope_orbit *in, int pref, struct scope_orbit *o)
{
	if (SCOPE_MUX_SEL(in->mux) == SCOPE_MUX_COS || in->mask != 0xFF) {
		return false;   /* an ellipse, a dark orbit, or windowed already */
	}
	float cx, cy, rx, ry;
	scope_orbit_shape(dl, in, &cx, &cy, &rx, &ry);
	float len = 2.0f * hypotf(rx, ry);
	if (len < 1e-4f) {
		return false;   /* a point: nothing to window */
	}
	/* Lit 2w steps of 64 over the stroke, once an orbit: w * orbits = 32 len / LREF, times bright */
	float want = 32.0f * len / SCOPE_LREF * (dl->bright > 0.0f ? dl->bright : 1.0f);
	int orbits = (int)clampf((float)round_half_up(want / (float)pref), 1.0f, 16.0f);
	int w = (int)clampf((float)round_half_up(want / (float)orbits), 1.0f, (float)SCOPE_WIN_MAX);
	float k;
	for (;;) {   /* the longer swing must fit the size DACs: else a wider window */
		k = 1.0f / sinf((float)w * 3.14159265f / 32.0f);
		if (w >= SCOPE_WIN_MAX || ((float)in->sx * k <= 65535.0f && (float)in->sy * k <= 65535.0f)) {
			break;
		}
		w++;
		orbits = (int)clampf((float)round_half_up(want / (float)w), 1.0f, 16.0f);
	}
	*o = *in;
	o->sx = (uint16_t)clampf((float)in->sx * k + 0.5f, 0.0f, 65535.0f);
	o->sy = (uint16_t)clampf((float)in->sy * k + 0.5f, 0.0f, 65535.0f);
	o->mask = (uint8_t)w;
	o->orbits = (uint8_t)orbits;
	o->path_len = 2.0f * len * k;   /* the wider swing, out and back (the simulator's segments) */
	float over = (float)(w * orbits) / want;   /* > 1: brighter than a long shape */
	o->every = (uint8_t)clampf((float)round_half_up(over), 1.0f, 4.0f);
	return true;
}

static int clamp_pref(int pref) { return pref < 1 ? 1 : pref > SCOPE_WIN_MAX ? SCOPE_WIN_MAX : pref; }

void scope_dl_window(struct scope_dl *dl, int from, int pref)
{
	pref = clamp_pref(pref);
	for (int i = from < 0 ? 0 : from; i < dl->n; i++) {
		struct scope_orbit o;
		if (window_one(dl, &dl->items[i], pref, &o)) {
			dl->items[i] = o;
		}
	}
}

void scope_dl_window_short(struct scope_dl *dl, int from)
{
	for (int i = from < 0 ? 0 : from; i < dl->n; i++) {
		struct scope_orbit o;
		if (dl->items[i].path_len * dl->bright < SCOPE_LREF && window_one(dl, &dl->items[i], SCOPE_WIN_MAX, &o)) {
			dl->items[i] = o;
		}
	}
}

/* On one pass in how many a shape that wants this many orbits is lit (dl->thin) */
static uint8_t every_for(const struct scope_dl *dl, float want)
{
	if (dl->thin <= 1 || want >= 1.0f) {
		return 1;
	}
	float e = want > 0.0f ? 1.0f / want : (float)dl->thin;
	return (uint8_t)clampf((float)round_half_up(e), 1.0f, (float)(dl->thin < 255 ? dl->thin : 255));
}

/* mux: SCOPE_MUX_*; phase: the cosine square's (scope_orbit_phase), for a shape on the cosine */
static void push(struct scope_dl *dl, uint8_t mux, unsigned phase, uint16_t sx, uint16_t sy, float cx, float cy,
		 uint8_t mask, float path_len)
{
	if (mux == SCOPE_MUX_COS) {
		/* The filter's phase: settled before the shape, and from its end on free to change */
		phase_to(dl, phase, (float)sy / 65535.0f * SCOPE_SIZE_FULL);
	}
	if (dl->n >= SCOPE_DL_MAX) {
		dl->dropped++;
		return;
	}
	struct scope_orbit *o = &dl->items[dl->n++];
	o->sx = sx;
	o->sy = sy;
	o->px = pos_code((cx + dl->ox) * gain_x(dl));
	o->py = pos_code((cy + dl->oy) * gain_y(dl));
	o->mux = mux;
	o->mask = mask;
	/* Repeat long shapes so every shape gets about the same beam time per unit length */
	float want = path_len / SCOPE_LREF * dl->bright;
	o->orbits = (uint8_t)clampf((float)round_half_up(want), 1.0f, 16.0f);
	o->every = every_for(dl, want);   /* less than one orbit: on one pass in every */
	o->path_len = path_len;
	scope_orbit_set_phase(o, dl->phase);   /* a line: the square wave keeps its phase */
	if (mux == SCOPE_MUX_COS) {
		dl->phase_from = dl->n;
	}
}

void scope_orbit_shape(const struct scope_dl *dl, const struct scope_orbit *o, float *cx, float *cy, float *rx, float *ry)
{
	*rx = (float)o->sx / 65535.0f * SCOPE_SIZE_FULL / gain_x(dl);
	*ry = (float)o->sy / 65535.0f * SCOPE_SIZE_FULL / gain_y(dl);
	*cx = ((float)SCOPE_POS(o->px) / 4095.0f * 2.0f - 1.0f) / gain_x(dl) - dl->ox;
	*cy = ((float)SCOPE_POS(o->py) / 4095.0f * 2.0f - 1.0f) / gain_y(dl) - dl->oy;
}

/* Beyond the scope's screen? x, y with the drift. (A hair of room: what lies on its edge stays) */
#define BOX_ROOM 1.001f
static bool out_of_box(const struct scope_dl *dl, float x, float y)
{
	return dl->box_x > 0.0f && (fabsf(x) * gain_x(dl) > dl->box_x * BOX_ROOM || fabsf(y) * gain_y(dl) > dl->box_y * BOX_ROOM);
}

void scope_ellipse(struct scope_dl *dl, float cx, float cy, float rx, float ry, uint8_t mask)
{
	/* The round screen: an octant whose middle lies beyond its edge is dropped
	 * (the hardware blanks whole octants). Octant k runs from phase k·45°, the
	 * beam at (−cos φ, sin φ): octant 0 starts at the leftmost point. */
	if (dl->round_r > 0.0f || dl->box_x > 0.0f) {
		float r2 = dl->round_r > 0.0f ? dl->round_r * dl->round_r : 1e9f;
		for (int k = 0; k < 8; k++) {
			if (!(mask >> k & 1)) {
				continue;
			}
			float phi = ((float)k + 0.5f) * 0.78539816f;
			float x = cx + dl->ox - rx * cosf(phi), y = cy + dl->oy + ry * sinf(phi);
			if (x * x + y * y > r2 || out_of_box(dl, x, y)) {
				mask &= (uint8_t)~(1u << k);
			}
		}
	}
	if (!mask) {
		return;
	}
	/* Ramanujan's perimeter */
	float per = 3.14159265f * (3.0f * (rx + ry) - sqrtf((3.0f * rx + ry) * (rx + 3.0f * ry)));
	push(dl, SCOPE_MUX_COS, 0, size_code(rx * gain_x(dl)), size_code(ry * gain_y(dl)), cx, cy, mask, per);
}

void scope_circle(struct scope_dl *dl, float cx, float cy, float r, uint8_t mask)
{
	scope_ellipse(dl, cx, cy, r, r, mask);
}

void scope_spiral(struct scope_dl *dl, float cx, float cy, float r0, float r1, int turns)
{
	if (turns < 1) {
		return;
	}
	/* Upright: the cosine's usual phase, settled as for any ellipse */
	phase_to(dl, 0, r1 * gain_y(dl));
	if (dl->n + turns + 1 > SCOPE_DL_MAX) {
		dl->dropped++;   /* whole or not at all: the controller runs its sizes on to the end */
		return;
	}
	for (int k = 0; k <= turns; k++) {
		float r = r0 + (r1 - r0) * (float)k / (float)turns;
		struct scope_orbit *o = &dl->items[dl->n++];
		o->sx = size_code(r * gain_x(dl));
		o->sy = size_code(r * gain_y(dl));
		o->px = pos_code((cx + dl->ox) * gain_x(dl));
		o->py = pos_code((cy + dl->oy) * gain_y(dl));
		o->mux = SCOPE_MUX_COS;
		o->mask = k < turns ? 0xFF : 0;   /* the last: dark, the end the sizes run to */
		o->orbits = 1;
		o->every = 1;
		o->path_len = k < turns ? SCOPE_TAU * r : 0.0f;
		if (k < turns) {
			o->px |= SCOPE_POS_SPIRAL;
		}
		scope_orbit_set_phase(o, dl->phase);
	}
	dl->phase_from = dl->n;
}

void scope_ellipse_tilted(struct scope_dl *dl, float cx, float cy, float a, float b, float angle, uint8_t mask)
{
	/* Clockwise, as the hardware runs: p(s) = a cos s u - b sin s v, u along angle, v across.
	 * X = ax sin(s + alpha), Y = ay sin(s + beta); the beam's t = s + alpha, so Y = ay sin(t + psi),
	 * psi = beta - alpha, 90° for an upright one. */
	float c = cosf(angle), sn = sinf(angle);
	float ax = hypotf(a * c, b * sn), alpha = atan2f(a * c, b * sn);
	float ay = hypotf(a * sn, b * c), beta = atan2f(a * sn, -b * c);
	const float step = SCOPE_TAU / (float)SCOPE_PHASE_UNITS;
	int d = round_half_up((beta - alpha - SCOPE_TAU / 4.0f) / step);
	d = ((d % SCOPE_PHASE_UNITS) + SCOPE_PHASE_UNITS) % SCOPE_PHASE_UNITS;
	if (d == 0 || ax < 1e-6f || ay < 1e-6f) {
		scope_ellipse(dl, cx, cy, ax, ay, mask);   /* upright after all, or a line */
		return;
	}
	float psi = SCOPE_TAU / 4.0f + (float)d * step;
	if (dl->round_r > 0.0f || dl->box_x > 0.0f) {   /* as scope_ellipse: octant k from t = k 45° - 90° */
		float r2 = dl->round_r > 0.0f ? dl->round_r * dl->round_r : 1e9f;
		for (int k = 0; k < 8; k++) {
			float t = ((float)k + 0.5f) * 0.78539816f - SCOPE_TAU / 4.0f;
			float x = cx + dl->ox + ax * sinf(t), y = cy + dl->oy + ay * sinf(t + psi);
			if ((mask >> k & 1) && (x * x + y * y > r2 || out_of_box(dl, x, y))) {
				mask &= (uint8_t)~(1u << k);
			}
		}
	}
	if (!mask) {
		return;
	}
	float per = 3.14159265f * (3.0f * (a + b) - sqrtf((3.0f * a + b) * (a + 3.0f * b)));
	push(dl, SCOPE_MUX_COS, (unsigned)d, size_code(ax * gain_x(dl)), size_code(ay * gain_y(dl)), cx, cy, mask, per);
}

/* The part of a line inside the round screen: false if none. The line
 * p1 + t (p2 − p1), t in 0..1, meets the circle where |p + t d|² = r². */
static bool clip_round(const struct scope_dl *dl, float *x1, float *y1, float *x2, float *y2)
{
	float px = *x1 + dl->ox, py = *y1 + dl->oy, dx = *x2 - *x1, dy = *y2 - *y1;
	float a = dx * dx + dy * dy, b = 2.0f * (px * dx + py * dy), c = px * px + py * py - dl->round_r * dl->round_r;

	if (a < 1e-12f) {
		return c <= 0.0f;   /* a point */
	}
	float disc = b * b - 4.0f * a * c;
	if (disc <= 0.0f) {
		return false;   /* passes outside */
	}
	float sq = sqrtf(disc), t0 = (-b - sq) / (2.0f * a), t1 = (-b + sq) / (2.0f * a);
	if (t0 < 0.0f) {
		t0 = 0.0f;
	}
	if (t1 > 1.0f) {
		t1 = 1.0f;
	}
	if (t0 >= t1) {
		return false;
	}
	float ox1 = *x1, oy1 = *y1;
	*x1 = ox1 + t0 * dx;
	*y1 = oy1 + t0 * dy;
	*x2 = ox1 + t1 * dx;
	*y2 = oy1 + t1 * dy;
	return true;
}

/* The part of a line between -m and m on one axis (a; b is the other); o: that axis' drift */
static bool clip_axis(float *a1, float *b1, float *a2, float *b2, float o, float m)
{
	float t0 = 0.0f, t1 = 1.0f;
	const float a = *a1 + o, d = *a2 - *a1, b = *b1, e = *b2 - *b1;

	if (fabsf(d) < 1e-6f) {
		return fabsf(a) <= m;
	}
	const float u = (-m - a) / d, v = (m - a) / d;
	t0 = fmaxf(t0, fminf(u, v));
	t1 = fminf(t1, fmaxf(u, v));
	if (t0 >= t1) {
		return false;
	}
	if (t0 > 0.0f) {
		*a1 = a - o + t0 * d;
		*b1 = b + t0 * e;
	}
	if (t1 < 1.0f) {
		*a2 = a - o + t1 * d;
		*b2 = b + t1 * e;
	}
	return true;
}

void scope_line(struct scope_dl *dl, float x1, float y1, float x2, float y2)
{
	if (dl->box_x > 0.0f && (!clip_axis(&x1, &y1, &x2, &y2, dl->ox, dl->box_x * BOX_ROOM / gain_x(dl)) ||
	                         !clip_axis(&y1, &x1, &y2, &x2, dl->oy, dl->box_y * BOX_ROOM / gain_y(dl)))) {
		return;
	}
	if (dl->round_r > 0.0f && !clip_round(dl, &x1, &y1, &x2, &y2)) {
		return;
	}
	float dx = (x2 - x1) / 2.0f, dy = (y2 - y1) / 2.0f;
	uint16_t sx = size_code(fabsf(dx) * gain_x(dl)), sy = size_code(fabsf(dy) * gain_y(dl));
	uint8_t mux;
	/* Below one DAC step an axis is zero: no slope to choose */
	if (!sy) {
		mux = SCOPE_MUX_ZERO;
	} else if (!sx || (dx > 0.0f) == (dy > 0.0f)) {
		mux = SCOPE_MUX_SIN;
	} else {
		mux = SCOPE_MUX_NSIN;
	}
	/* Lit all orbit: the beam runs out and back, 2 × length per orbit */
	push(dl, mux, 0, sx, sy, (x1 + x2) / 2.0f, (y1 + y2) / 2.0f, 0xFF, 4.0f * hypotf(dx, dy));
}

void scope_edge_mark(struct scope_dl *dl, bool round)
{
	const float bright = dl->bright, gx = dl->gain_x, gy = dl->gain_y, round_r = dl->round_r;
	const int thin = dl->thin;

	dl->thin = 0;   /* on every pass */
	if (round) {
		const float r = SCOPE_TUBE_R * SCOPE_EDGE_IN;
		dl->bright = (float)SCOPE_EDGE_ORBITS * SCOPE_LREF / (SCOPE_TAU * r);
		scope_circle(dl, -dl->ox, -dl->oy, r, 0xFF);
	} else {
		/* Each side in halves, an orbit each: a whole one is longer than a size goes (SCOPE_SIZE_FULL) */
		const float x = SCOPE_SCREEN_X * SCOPE_EDGE_IN, y = SCOPE_SCREEN_Y * SCOPE_EDGE_IN;
		dl->bright = 0.0f;
		dl->round_r = 0.0f;
		dl->gain_x = dl->gain_y = 1.0f;
		for (int i = 0; i < 4; i++) {
			const float sx = i & 1 ? -x : x, sy = i & 2 ? -y : y;
			scope_line(dl, -dl->ox, sy - dl->oy, sx - dl->ox, sy - dl->oy);
			scope_line(dl, sx - dl->ox, -dl->oy, sx - dl->ox, sy - dl->oy);
		}
		dl->round_r = round_r;
		dl->gain_x = gx;
		dl->gain_y = gy;
	}
	dl->thin = thin;
	dl->bright = bright;
}

void scope_radio_mark(struct scope_dl *dl, float x, float y, float h, bool rune, int waves)
{
	float a = h / 2.0f, b = h / 4.0f;
	int was = dl->thin, from = dl->n;

	if (waves > 0) x -= 0.4f * h;
	/* Short strokes, like text's: on one pass in up to text_thin, else much brighter than the rest */
	if (dl->text_thin > dl->thin) dl->thin = dl->text_thin;
	if (rune) {
		scope_line(dl, x - b, y + b, x + b, y - b);
		scope_line(dl, x + b, y - b, x, y - a);
		scope_line(dl, x, y - a, x, y + a);
		scope_line(dl, x, y + a, x + b, y + b);
		scope_line(dl, x + b, y + b, x - b, y - b);
	} else if (waves > 0) {
		scope_circle(dl, x, y, 0.1f * h, 0xFF);
	}
	/* Each wave is an ellipse round the rune, lit only on the right */
	for (int i = 0; i < waves && i < 3; i++) {
		scope_ellipse(dl, x, y, h * (0.55f + 0.25f * (float)i), h * (0.34f + 0.2f * (float)i), 0x18);
	}
	dl->thin = was;
	if (dl->text_window > 0) {
		scope_dl_window(dl, from, dl->text_window);   /* and windowed like text */
	}
}

/* ---- Font ---------------------------------------------------------------- */

struct glyph_op {
	char t;                 /* 'L' line a,b → c,d; 'A' arc: centre a,b, radii c,d */
	float a, b, c, d;
	uint8_t mask;
};

struct glyph {
	uint32_t cp;
	float w;
	uint8_t n;
	const struct glyph_op *ops;
};

#define L(x1, y1, x2, y2)     { 'L', x1, y1, x2, y2, 0 }
#define A(cx, cy, rx, ry, m)  { 'A', cx, cy, rx, ry, m }
#define OPS(...)              ((const struct glyph_op[]){ __VA_ARGS__ })
#define NOPS(...)             (uint8_t)(sizeof(OPS(__VA_ARGS__)) / sizeof(struct glyph_op))
#define G(cp, w, ...)         { cp, w, NOPS(__VA_ARGS__), OPS(__VA_ARGS__) }

static const struct glyph font[] = {
	G('0', 1, A(.5, 1, .5, 1, 0xFF)),
	G('1', 1, L(.5, 0, .5, 2), L(.2, 1.7, .5, 2)),
	G('2', 1, A(.5, 1.5, .5, .5, 0x1E), L(.854, 1.146, 0, 0), L(0, 0, 1, 0)),
	G('3', 1, A(.5, 1.5, .5, .5, 0x3E), A(.5, .5, .5, .5, 0x7C)),
	G('4', 1, L(.7, 0, .7, 2), L(.7, 2, 0, .6), L(0, .6, 1, .6)),
	G('5', 1, L(.9, 2, .15, 2), L(.15, 2, .15, 1.03), A(.5, .6, .5, .6, 0x7E)),
	G('6', 1, A(.5, .5, .5, .5, 0xFF), A(.5, 1, .5, 1, 0x87)),
	G('7', 1, L(0, 2, 1, 2), L(1, 2, .3, 0)),
	G('8', 1, A(.5, 1.55, .45, .45, 0xFF), A(.5, .55, .5, .55, 0xFF)),
	G('9', 1, A(.5, 1.5, .5, .5, 0xFF), A(.5, 1, .5, 1, 0x78)),
	G(':', .4, A(.2, .55, .08, .08, 0xFF), A(.2, 1.45, .08, .08, 0xFF)),
	G('.', .4, A(.2, .08, .08, .08, 0xFF)),
	G('-', 1, L(.15, 1, .85, 1)),
	G('#', 1, L(.3, 0, .45, 2), L(.6, 0, .75, 2), L(0, .65, 1, .65), L(0, 1.35, 1, 1.35)),
	G('+', 1, L(.5, .5, .5, 1.5), L(0, 1, 1, 1)),
	G('/', 1, L(0, 0, 1, 2)),
	G('_', 1, L(0, 0, 1, 0)),
	G(',', 1, L(.3, .15, .15, -.25)),
	G('\'', 1, L(.5, 1.5, .5, 2)),
	G('!', 1, L(.5, .6, .5, 2), A(.5, .08, .08, .08, 0xFF)),
	G('?', 1, A(.5, 1.5, .5, .5, 0x1E), L(.854, 1.146, .5, .85), L(.5, .85, .5, .55), A(.5, .08, .08, .08, 0xFF)),
	G(';', .4, A(.2, 1.45, .08, .08, 0xFF), L(.3, .6, .15, .2)),
	G('"', .65, L(.2, 1.5, .2, 2), L(.45, 1.5, .45, 2)),
	G(0x20AC, 1.1, A(.6, 1, .5, 1, 0xE7), L(0, 1.2, .75, 1.2), L(0, .8, .7, .8)),   /* € */
	G('(', 1, A(1, 1, .7, 1, 0xC3)),
	G(')', 1, A(0, 1, .7, 1, 0x3C)),
	G('A', 1, L(0, 0, .5, 2), L(.5, 2, 1, 0), L(.25, 1, .75, 1)),
	G('B', 1, L(0, 0, 0, 2), L(0, 2, .5, 2), L(0, 1, .5, 1), L(0, 0, .5, 0), A(.5, 1.5, .5, .5, 0x3C), A(.5, .5, .5, .5, 0x3C)),
	G('C', 1, A(.5, 1, .5, 1, 0xE7)),
	G('D', 1, L(0, 0, 0, 2), A(0, 1, 1, 1, 0x3C)),
	G('E', 1, L(0, 0, 0, 2), L(0, 2, 1, 2), L(0, 1, .7, 1), L(0, 0, 1, 0)),
	G('F', 1, L(0, 0, 0, 2), L(0, 2, 1, 2), L(0, 1, .7, 1)),
	G('G', 1, A(.5, 1, .5, 1, 0xF7), L(.55, 1, 1, 1)),
	G('H', 1, L(0, 0, 0, 2), L(1, 0, 1, 2), L(0, 1, 1, 1)),
	G('I', 1, L(.5, 0, .5, 2), L(.2, 2, .8, 2), L(.2, 0, .8, 0)),
	G('J', 1, L(1, 2, 1, .5), A(.5, .5, .5, .5, 0x70)),
	G('K', 1, L(0, 0, 0, 2), L(0, .7, 1, 2), L(.35, 1.15, 1, 0)),
	G('L', 1, L(0, 2, 0, 0), L(0, 0, 1, 0)),
	G('M', 1, L(0, 0, 0, 2), L(0, 2, .5, 1), L(.5, 1, 1, 2), L(1, 2, 1, 0)),
	G('N', 1, L(0, 0, 0, 2), L(0, 2, 1, 0), L(1, 0, 1, 2)),
	G('O', 1, A(.5, 1, .5, 1, 0xFF)),
	G('P', 1, L(0, 0, 0, 2), L(0, 2, .5, 2), L(0, 1, .5, 1), A(.5, 1.5, .5, .5, 0x3C)),
	G('Q', 1, A(.5, 1, .5, 1, 0xFF), L(.6, .4, 1.05, -.1)),
	G('R', 1, L(0, 0, 0, 2), L(0, 2, .5, 2), L(0, 1, .5, 1), A(.5, 1.5, .5, .5, 0x3C), L(.45, 1, 1, 0)),
	G('S', 1, A(.5, 1.5, .5, .5, 0xC7), A(.5, .5, .5, .5, 0x7C)),
	G('T', 1, L(0, 2, 1, 2), L(.5, 2, .5, 0)),
	G('U', 1, L(0, 2, 0, .5), L(1, 2, 1, .5), A(.5, .5, .5, .5, 0xF0)),
	G('V', 1, L(0, 2, .5, 0), L(.5, 0, 1, 2)),
	G('W', 1, L(0, 2, .25, 0), L(.25, 0, .5, 1.3), L(.5, 1.3, .75, 0), L(.75, 0, 1, 2)),
	G('X', 1, L(0, 0, 1, 2), L(0, 2, 1, 0)),
	G('Y', 1, L(0, 2, .5, 1), L(1, 2, .5, 1), L(.5, 1, .5, 0)),
	G('Z', 1, L(0, 2, 1, 2), L(1, 2, 0, 0), L(0, 0, 1, 0)),
	/* Lowercase: x-height 1.2, ascenders to 2, descenders to -0.7. Bowls are one ellipse. */
	G('a', 1, A(.5, .6, .5, .6, 0xFF), L(1, 0, 1, 1.2)),
	G('b', 1, L(0, 0, 0, 2), A(.5, .6, .5, .6, 0xFF)),
	G('c', 1, A(.5, .6, .5, .6, 0xE7)),
	G('d', 1, L(1, 0, 1, 2), A(.5, .6, .5, .6, 0xFF)),
	G('e', 1, L(0, .6, 1, .6), A(.5, .6, .5, .6, 0xEF)),
	G('f', .9, L(.35, 0, .35, 1.6), A(.75, 1.6, .4, .4, 0x07), L(.05, 1.2, .7, 1.2)),
	G('g', 1, A(.5, .6, .5, .6, 0xFF), L(1, 1.2, 1, -.2), A(.5, -.2, .5, .5, 0x70)),
	G('h', 1, L(0, 0, 0, 2), A(.5, .7, .5, .5, 0x0F), L(1, .7, 1, 0)),
	G('i', .6, L(.3, 0, .3, 1.2), A(.3, 1.6, .08, .08, 0xFF)),
	G('j', .8, L(.6, 1.2, .6, -.2), A(.2, -.2, .4, .5, 0x70), A(.6, 1.6, .08, .08, 0xFF)),
	G('k', 1, L(0, 0, 0, 2), L(0, .45, .9, 1.2), L(.3, .7, .9, 0)),
	G('l', .6, L(.3, 0, .3, 2)),
	G('m', 1.3, L(0, 0, 0, 1.2), A(.325, .8, .325, .4, 0x0F), L(.65, 0, .65, .8), A(.975, .8, .325, .4, 0x0F), L(1.3, .8, 1.3, 0)),
	G('n', 1, L(0, 0, 0, 1.2), A(.5, .7, .5, .5, 0x0F), L(1, .7, 1, 0)),
	G('o', 1, A(.5, .6, .5, .6, 0xFF)),
	G('p', 1, L(0, -.7, 0, 1.2), A(.5, .6, .5, .6, 0xFF)),
	G('q', 1, L(1, -.7, 1, 1.2), A(.5, .6, .5, .6, 0xFF)),
	G('r', .9, L(0, 0, 0, 1.2), A(.5, .7, .5, .5, 0x07)),
	G('s', 1, A(.5, .9, .45, .3, 0xC7), A(.5, .3, .45, .3, 0x7C)),
	G('t', .9, L(.35, .3, .35, 1.7), A(.65, .3, .3, .3, 0xE0), L(0, 1.2, .8, 1.2)),
	G('u', 1, L(0, 1.2, 0, .5), A(.5, .5, .5, .5, 0xF0), L(1, 1.2, 1, 0)),
	G('v', 1, L(0, 1.2, .5, 0), L(.5, 0, 1, 1.2)),
	G('w', 1.2, L(0, 1.2, .3, 0), L(.3, 0, .6, .9), L(.6, .9, .9, 0), L(.9, 0, 1.2, 1.2)),
	G('x', 1, L(0, 0, 1, 1.2), L(0, 1.2, 1, 0)),
	G('y', 1, L(0, 1.2, .46, 0), L(1, 1.2, .15, -.7)),
	G('z', 1, L(0, 1.2, 1, 1.2), L(1, 1.2, 0, 0), L(0, 0, 1, 0)),
};

/* German and French letters: a base letter plus an accent above (a cedilla
 * below). Accents sit over the glyph's middle, 0.2 above capitals and 0.25
 * above the x-height; one or two shapes each. */
enum { DIA, ACUTE, GRAVE, CIRC, CED };
struct accented { uint16_t cp; char base; uint8_t acc; };
static const struct accented accented[] = {
	{ 0xC4, 'A', DIA }, { 0xD6, 'O', DIA }, { 0xDC, 'U', DIA }, { 0xCB, 'E', DIA }, { 0xCF, 'I', DIA },
	{ 0x178, 'Y', DIA }, { 0xE4, 'a', DIA }, { 0xF6, 'o', DIA }, { 0xFC, 'u', DIA }, { 0xEB, 'e', DIA },
	{ 0xEF, 'i', DIA }, { 0xFF, 'y', DIA },
	{ 0xC9, 'E', ACUTE }, { 0xE9, 'e', ACUTE },
	{ 0xC0, 'A', GRAVE }, { 0xC8, 'E', GRAVE }, { 0xD9, 'U', GRAVE }, { 0xE0, 'a', GRAVE }, { 0xE8, 'e', GRAVE },
	{ 0xF9, 'u', GRAVE },
	{ 0xC2, 'A', CIRC }, { 0xCA, 'E', CIRC }, { 0xCE, 'I', CIRC }, { 0xD4, 'O', CIRC }, { 0xDB, 'U', CIRC },
	{ 0xE2, 'a', CIRC }, { 0xEA, 'e', CIRC }, { 0xEE, 'i', CIRC }, { 0xF4, 'o', CIRC }, { 0xFB, 'u', CIRC },
	{ 0xC7, 'C', CED }, { 0xE7, 'c', CED },
};
static const struct glyph_op dotless_i[] = { L(.3, 0, .3, 1.2) };

static const struct glyph extra[] = {
	G(0xDF, 1, L(0, 0, 0, 1.6), A(.4, 1.6, .4, .4, 0x0F), L(.8, 1.6, .45, 1.2), A(.45, .6, .5, .6, 0x7C)),   /* ß */
	G(0x152, 1.4, A(.6, 1, .6, 1, 0xC3), L(.6, 0, .6, 2), L(.6, 2, 1.4, 2), L(.6, 1, 1.2, 1), L(.6, 0, 1.4, 0)),   /* Œ */
	G(0x153, 1.6, A(.4, .6, .4, .6, 0xFF), L(.8, .6, 1.6, .6), A(1.2, .6, .4, .6, 0xEF)),   /* œ */
	G(0xC6, 1.5, L(0, 0, .7, 2), L(.28, .8, .7, .8), L(.7, 0, .7, 2), L(.7, 2, 1.5, 2), L(.7, 1, 1.3, 1), L(.7, 0, 1.5, 0)),   /* Æ */
	G(0xE6, 1.6, A(.4, .6, .4, .6, 0xFF), L(.8, 0, .8, 1.2), L(.8, .6, 1.6, .6), A(1.2, .6, .4, .6, 0xEF)),   /* æ */
	G(0xAB, 1, L(.5, 1.4, .15, 1), L(.15, 1, .5, .6), L(.9, 1.4, .55, 1), L(.55, 1, .9, .6)),   /* « */
	G(0xBB, 1, L(.1, 1.4, .45, 1), L(.45, 1, .1, .6), L(.5, 1.4, .85, 1), L(.85, 1, .5, .6)),   /* » */
};

#define COUNT(a) (int)(sizeof(a) / sizeof((a)[0]))

static const struct glyph *find_plain(uint32_t cp)
{
	for (int i = 0; i < COUNT(font); i++) {
		if (font[i].cp == cp) {
			return &font[i];
		}
	}
	for (int i = 0; i < COUNT(extra); i++) {
		if (extra[i].cp == cp) {
			return &extra[i];
		}
	}
	return 0;
}

static const struct accented *find_accented(uint32_t cp)
{
	for (int i = 0; i < COUNT(accented); i++) {
		if (accented[i].cp == cp) {
			return &accented[i];
		}
	}
	return 0;
}

static uint32_t to_upper(uint32_t cp)
{
	if ((cp >= 'a' && cp <= 'z') || (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7)) {
		return cp - 0x20;
	}
	if (cp == 0xFF) {
		return 0x178;
	}
	if (cp == 0x153) {
		return 0x152;
	}
	return cp;
}

/* The character's own width, as in the text's spacing */
float scope_font_width(uint32_t cp)
{
	if (cp == ' ') {
		return 0.6f;
	}
	const struct glyph *g = find_plain(cp);
	if (g) {
		return g->w;
	}
	const struct accented *a = find_accented(cp);
	if (a) {
		return find_plain((uint8_t)a->base)->w;
	}
	return 1.0f;
}

static bool has_exact(uint32_t cp) { return find_plain(cp) || find_accented(cp); }

bool scope_font_has(uint32_t cp)
{
	return has_exact(cp) || has_exact(to_upper(cp));
}

int scope_font_count(void)
{
	return COUNT(font) + COUNT(accented) + COUNT(extra);
}

uint32_t scope_font_cp(int i)
{
	if (i < 0) {
		return 0;
	}
	if (i < COUNT(font)) {
		return font[i].cp;
	}
	i -= COUNT(font);
	if (i < COUNT(accented)) {
		return accented[i].cp;
	}
	i -= COUNT(accented);
	return i < COUNT(extra) ? extra[i].cp : 0;
}

static void draw_ops(struct scope_dl *dl, const struct glyph_op *op, int n, float gx, float gy, float s)
{
	for (; n > 0; n--, op++) {
		if (op->t == 'L') {
			scope_line(dl, gx + op->a * s, gy + op->b * s, gx + op->c * s, gy + op->d * s);
		} else {
			scope_ellipse(dl, gx + op->a * s, gy + op->b * s, op->c * s, op->d * s, op->mask);
		}
	}
}

static int accent_ops(struct glyph_op *o, uint8_t acc, float cx, float y, float w)
{
	switch (acc) {
	case DIA: {
		float dx = 0.25f * fminf(1.0f, w + 0.2f);
		o[0] = (struct glyph_op)A(cx - dx, y + 0.1f, .08f, .08f, 0xFF);
		o[1] = (struct glyph_op)A(cx + dx, y + 0.1f, .08f, .08f, 0xFF);
		return 2;
	}
	case ACUTE:
		o[0] = (struct glyph_op)L(cx - 0.12f, y, cx + 0.14f, y + 0.32f);
		return 1;
	case GRAVE:
		o[0] = (struct glyph_op)L(cx - 0.14f, y + 0.32f, cx + 0.12f, y);
		return 1;
	case CIRC:
		o[0] = (struct glyph_op)L(cx - 0.22f, y, cx, y + 0.3f);
		o[1] = (struct glyph_op)L(cx, y + 0.3f, cx + 0.22f, y);
		return 2;
	default:   /* cedilla */
		o[0] = (struct glyph_op)L(cx, 0, cx, -.12f);
		o[1] = (struct glyph_op)A(cx - 0.05f, -.25f, .17f, .13f, 0x78);
		return 2;
	}
}

/* Draws cp if the font has it exactly; false if not */
static bool draw_exact(struct scope_dl *dl, uint32_t cp, float gx, float gy, float s)
{
	const struct glyph *g = find_plain(cp);
	if (g) {
		draw_ops(dl, g->ops, g->n, gx, gy, s);
		return true;
	}
	const struct accented *a = find_accented(cp);
	if (!a) {
		return false;
	}
	const struct glyph *b = find_plain((uint8_t)a->base);
	if (a->base == 'i') {
		draw_ops(dl, dotless_i, COUNT(dotless_i), gx, gy, s);
	} else {
		draw_ops(dl, b->ops, b->n, gx, gy, s);
	}
	struct glyph_op acc[2];
	bool upper = a->base >= 'A' && a->base <= 'Z';
	int n = accent_ops(acc, a->acc, b->w / 2.0f, upper ? 2.2f : 1.45f, b->w);
	draw_ops(dl, acc, n, gx, gy, s);
	return true;
}

/* Text's short strokes on fewer passes (text_thin); returns thin to put back */
static int text_thin_on(struct scope_dl *dl)
{
	int was = dl->thin;

	if (dl->text_thin > dl->thin) {
		dl->thin = dl->text_thin;
	}
	return was;
}

/* Text's lines from item from on lit only near their middle, if the list asks for it (text_window) */
static void window_text(struct scope_dl *dl, int from)
{
	if (dl->text_window > 0) {
		scope_dl_window(dl, from, dl->text_window);
	}
}

void scope_glyph(struct scope_dl *dl, uint32_t cp, float x0, float y0, float s)
{
	int was = text_thin_on(dl), from = dl->n;
	float bright = dl->bright;

	dl->bright *= dl->text_bright;
	if (!draw_exact(dl, cp, x0, y0, s)) {
		draw_exact(dl, to_upper(cp), x0, y0, s);
	}
	dl->thin = was;
	window_text(dl, from);
	dl->bright = bright;
}

static void mapped_line(struct scope_dl *dl, float x1, float y1, float x2, float y2, scope_map_fn map, const void *ctx)
{
	int n = dl->n;

	if (map) {
		map(ctx, &x1, &y1);
		map(ctx, &x2, &y2);
	}
	scope_line(dl, x1, y1, x2, y2);
	/* Too short for a whole orbit: lit on the way out only, so it isn't brighter than the rest;
	 * that halves it, so every from twice the orbits it wants */
	if (dl->n > n && dl->items[n].path_len * dl->bright < 0.75f * SCOPE_LREF) {
		dl->items[n].mask = 0x0F;
		dl->items[n].every = every_for(dl, 2.0f * dl->items[n].path_len / SCOPE_LREF * dl->bright);
	}
}

void scope_glyph_map(struct scope_dl *dl, uint32_t cp, float x0, float y0, float s, scope_map_fn map, const void *ctx)
{
	const struct glyph *g = find_plain(cp);
	int was = text_thin_on(dl), from = dl->n;
	float bright = dl->bright;

	dl->bright *= dl->text_bright;

	for (int i = 0; g && i < g->n; i++) {
		const struct glyph_op *op = &g->ops[i];
		if (op->t == 'L') {
			mapped_line(dl, x0 + op->a * s, y0 + op->b * s, x0 + op->c * s, y0 + op->d * s, map, ctx);
			continue;
		}
		if (!map) {
			for (int k = 0; k < 2; k++) {
				scope_ellipse(dl, x0 + op->a * s, y0 + op->b * s, op->c * s, op->d * s, op->mask);
			}
			continue;
		}
		for (int k = 0; k < 16; k++) {   /* two chords an octant */
			if (op->mask >> (k / 2) & 1) {
				float p = (float)k * SCOPE_TAU / 16.0f, q = p + SCOPE_TAU / 16.0f;
				mapped_line(dl, x0 + (op->a - op->c * cosf(p)) * s, y0 + (op->b + op->d * sinf(p)) * s,
					    x0 + (op->a - op->c * cosf(q)) * s, y0 + (op->b + op->d * sinf(q)) * s, map, ctx);
			}
		}
	}
	dl->thin = was;
	window_text(dl, from);
	dl->bright = bright;
}

uint32_t scope_utf8_next(const char **sp)
{
	const uint8_t *s = (const uint8_t *)*sp;
	uint32_t c = *s++;
	int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
	if (more) {
		uint32_t v = c & (0x3F >> more);
		const uint8_t *p = s;
		int k;
		for (k = 0; k < more && (*p & 0xC0) == 0x80; k++) {
			v = v << 6 | (*p++ & 0x3F);
		}
		if (k == more) {
			c = v;
			s = p;
		}
	}
	*sp = (const char *)s;
	return c;
}

float scope_text_width(const char *s, float h)
{
	float w = 0.0f;
	int n = 0;
	while (*s) {
		w += scope_font_width(scope_utf8_next(&s)) + 0.5f;
		n++;
	}
	return n ? (w - 0.5f) * h / 2.0f : 0.0f;
}

void scope_text(struct scope_dl *dl, const char *str, float x, float y, float h)
{
	float s = h / 2.0f;
	float gx = x - scope_text_width(str, h) / 2.0f, gy = y - h / 2.0f;
	while (*str) {
		uint32_t cp = scope_utf8_next(&str);
		scope_glyph(dl, cp, gx, gy, s);
		gx += (scope_font_width(cp) + 0.5f) * s;
	}
}

/* ---- PRNG ---------------------------------------------------------------- */

static uint32_t rng = 2463534242u;

void scope_srand(uint32_t seed) { rng = seed ? seed : 2463534242u; }

uint32_t scope_rand(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return rng;
}

float scope_randf(void) { return (float)(scope_rand() >> 8) / 16777216.0f; }
