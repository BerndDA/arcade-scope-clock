/*
 * A C64 sprite as strokes: the borders between its colours, followed over the pixels' corners through the middles
 * of their edges (a staircase becomes a slope) and thinned (Ramer-Douglas-Peucker), as VICE's scopegame.c traces
 * Giana's enemies. Small spots inside (eyes, holes) become ellipses. The outline is told apart from the borders
 * inside, so they can be dimmer. What comes out is kept for the last few sprites: tracing takes a small machine
 * a few ms, and a figure shows the same few pictures over and over. Kept by which pixels share a colour, not by
 * the colours themselves, as the shapes don't depend on those.
 */
#include <math.h>
#include <string.h>

#include "scope.h"

#define W 24
#define H 21
#define SPOT 14               /* a region this small (pixels) inside the sprite is a spot */
#define KEPT 16             /* a miss: about 1 ms on the Pico (26 µs on a Mac) */

static int8_t px[H][W];       /* colour, -1: nothing */
static struct scope_sprite_shape *out;
static int out_n, out_max;

static void put(uint8_t kind, float a, float b, float c, float d)
{
	if (out_n >= out_max) { out_n++; return; }   /* counted: too many, traced again coarser */
	struct scope_sprite_shape *s = &out[out_n++];

	s->kind = kind;
	s->v[0] = (uint8_t)lroundf(a * 4.0f);
	s->v[1] = (uint8_t)lroundf(b * 4.0f);
	s->v[2] = (uint8_t)lroundf(c * 4.0f);
	s->v[3] = (uint8_t)lroundf(d * 4.0f);
}

static int8_t at(int x, int y) { return x < 0 || y < 0 || x >= W || y >= H ? -1 : px[y][x]; }

/* ---------------------------------------------------------------- regions */

static const int8_t dir4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
static uint8_t region[H][W];  /* which region, from 1 */
static uint16_t q[W * H];

/* The region at x, y into q: its size; touch[c + 1]: its edges against colour c (0: nothing or the border), edge:
   whether it reaches the sprite's border */
static int flood(int x0, int y0, uint8_t id, int touch[17], bool *edge)
{
	const int8_t c = px[y0][x0];
	int n = 1;

	q[0] = (uint16_t)(y0 * W + x0);
	region[y0][x0] = id;
	*edge = false;
	for (int j = 0; j < n; j++) {
		for (int k = 0; k < 4; k++) {
			const int x = q[j] % W + dir4[k][0], y = q[j] / W + dir4[k][1];

			if (x < 0 || y < 0 || x >= W || y >= H) {
				*edge = true;
				touch[0]++;
			} else if (px[y][x] != c) {
				touch[px[y][x] + 1]++;
			} else if (!region[y][x]) {
				region[y][x] = id;
				q[n++] = (uint16_t)(y * W + x);
			}
		}
	}
	return n;
}

/* Regions smaller than min go to the colour they share the longest edge with */
static void despeckle(int min)
{
	for (int round = 0; round < 40; round++) {
		bool changed = false;

		memset(region, 0, sizeof region);
		for (int i = 0, id = 1; i < W * H; i++) {
			int touch[17] = { 0 }, to = 1;
			bool edge;

			if (region[i / W][i % W]) continue;
			const int n = flood(i % W, i / W, (uint8_t)id++, touch, &edge);
			if (n >= min || px[i / W][i % W] < 0) continue;
			for (int k = 1; k < 17; k++) to = touch[k] > touch[to] ? k : to;
			if (!touch[to]) continue;
			for (int j = 0; j < n; j++) px[q[j] / W][q[j] % W] = (int8_t)(to - 1);
			changed = true;
			break;
		}
		if (!changed) return;
	}
}

/* Spots: small holes that don't reach the border, and small regions of colour with colour all round, as ellipses round their pixels; then
   they take the colour around them, so no border is traced round them */
static void spots(int most)
{
	for (int round = 0; round < most; round++) {
		bool found = false;

		memset(region, 0, sizeof region);
		for (int i = 0, id = 1; i < W * H && !found; i++) {
			int touch[17] = { 0 }, to = 0;
			bool edge;

			if (region[i / W][i % W]) continue;
			const int n = flood(i % W, i / W, (uint8_t)id++, touch, &edge);
			if (n > SPOT || (px[i / W][i % W] < 0 ? edge : touch[0] > 0)) continue;   /* a hole, or colour in colour */
			int x0 = W, x1 = 0, y0 = H, y1 = 0;
			for (int j = 0; j < n; j++) {
				const int x = q[j] % W, y = q[j] / W;

				x0 = x < x0 ? x : x0; x1 = x > x1 ? x : x1;
				y0 = y < y0 ? y : y0; y1 = y > y1 ? y : y1;
			}
			const float w = (float)(x1 - x0 + 1), h = (float)(y1 - y0 + 1);
			if (w > 3.0f * h || h > 3.0f * w || (float)n < 0.45f * w * h) continue;   /* a line or a hook isn't a spot */
			for (int k = 1; k < 17; k++) to = touch[k] > touch[to] ? k : to;
			put(SCOPE_SPRITE_SPOT, (float)x0 + w / 2.0f, (float)y0 + h / 2.0f, w / 2.0f, h / 2.0f);
			for (int j = 0; j < n; j++) px[q[j] / W][q[j] % W] = (int8_t)(to - 1);
			found = true;
		}
		if (!found) return;
	}
}

/* ---------------------------------------------------------------- borders */

struct point { uint8_t x, y; };   /* half pixels */
static uint8_t edge[H + 1][W + 1][2];   /* from the corner x, y: [0] to the right, [1] down; 1: to follow, 2: done */

static uint8_t *edge_at(int x, int y, int d)
{
	switch (d) {
	case 0: return x < W ? &edge[y][x][0] : NULL;
	case 1: return y < H ? &edge[y][x][1] : NULL;
	case 2: return x > 0 ? &edge[y][x - 1][0] : NULL;
	default: return y > 0 ? &edge[y - 1][x][1] : NULL;
	}
}

static int edges(int x, int y, bool all)
{
	int n = 0;

	for (int d = 0; d < 4; d++) {
		const uint8_t *e = edge_at(x, y, d);

		n += e != NULL && (*e == 1 || (all && *e == 2));
	}
	return n;
}

#define X(i) ((float)p[i].x / 2.0f)
#define Y(i) ((float)p[i].y / 2.0f)

static void simplify(const struct point *p, int a, int b, float eps, uint8_t kind)
{
	const float dx = X(b) - X(a), dy = Y(b) - Y(a), l = hypotf(dx, dy);
	float far = 0.0f;
	int i, m = a;

	for (i = a + 1; i < b; i++) {
		const float d = l > 0.0f ? fabsf(dx * (Y(a) - Y(i)) - (X(a) - X(i)) * dy) / l : hypotf(X(i) - X(a), Y(i) - Y(a));

		if (d > far) { far = d; m = i; }
	}
	if (far <= eps) {
		put(kind, X(a), Y(a), X(b), Y(b));
	} else {
		simplify(p, a, m, eps, kind);
		simplify(p, m, b, eps, kind);
	}
}

static void follow(int x, int y, int d, float eps)
{
	static const int8_t sx[4] = { 1, 0, -1, 0 }, sy[4] = { 0, 1, 0, -1 };
	static struct point p[2 * (W + 1) * (H + 1) + 4];
	const int x0 = x, y0 = y;
	int n = 1;
	/* the two sides of the first edge: the outline is where one of them is nothing */
	const int8_t a = d == 0 ? at(x, y - 1) : d == 1 ? at(x - 1, y) : d == 2 ? at(x - 1, y - 1) : at(x - 1, y - 1);
	const int8_t b = d == 0 ? at(x, y) : d == 1 ? at(x, y) : d == 2 ? at(x - 1, y) : at(x, y - 1);
	const uint8_t kind = a < 0 || b < 0 ? SCOPE_SPRITE_OUTLINE : SCOPE_SPRITE_INNER;

	p[0].x = (uint8_t)(2 * x);
	p[0].y = (uint8_t)(2 * y);
	for (;;) {
		*edge_at(x, y, d) = 2;
		p[n].x = (uint8_t)(2 * x + sx[d]);
		p[n++].y = (uint8_t)(2 * y + sy[d]);
		x += sx[d];
		y += sy[d];
		if ((x == x0 && y == y0) || edges(x, y, true) != 2 || edges(x, y, false) != 1) break;
		for (d = 0; edge_at(x, y, d) == NULL || *edge_at(x, y, d) != 1; d++) {}
	}
	if (x == x0 && y == y0) {   /* closed: in two halves, split at the point furthest away */
		int far = 1;
		float fd = -1.0f;

		p[n] = p[1];
		for (int i = 1; i < n; i++) {
			const float l = hypotf(X(i) - X(1), Y(i) - Y(1));

			if (l > fd) { fd = l; far = i; }
		}
		simplify(p, 1, far, eps, kind);
		simplify(p, far, n, eps, kind);
	} else {
		p[n].x = (uint8_t)(2 * x);
		p[n].y = (uint8_t)(2 * y);
		simplify(p, 0, n, eps, kind);
	}
}

static void trace(float eps)
{
	memset(edge, 0, sizeof edge);
	for (int y = 0; y <= H; y++) {
		for (int x = 0; x <= W; x++) {
			edge[y][x][0] = x < W && at(x, y) != at(x, y - 1);
			edge[y][x][1] = y < H && at(x, y) != at(x - 1, y);
		}
	}
	for (int loops = 0; loops < 2; loops++) {
		for (int y = 0; y <= H; y++) {
			for (int x = 0; x <= W; x++) {
				for (int d = 0; d < 4; d++) {
					const uint8_t *e = edge_at(x, y, d);

					if (e != NULL && *e == 1 && (loops || edges(x, y, false) != 2)) follow(x, y, d, eps);
				}
			}
		}
	}
}

/* ---------------------------------------------------------------- kept */

static struct {
	uint32_t key, used;
	uint8_t n;
	struct scope_sprite_shape s[SCOPE_SPRITE_MAX];
} kept[KEPT];

/* The k-th kept: free for these pixels, traced coarser until it fits. min: smaller regions go to a neighbour */
static void fill(int k, uint32_t key, int min)
{
	static int8_t was[H][W];

	memcpy(was, px, sizeof was);
	for (float eps = 0.9f;; eps += 0.4f) {
		memcpy(px, was, sizeof px);
		out = kept[k].s;
		out_n = 0;
		out_max = SCOPE_SPRITE_MAX;
		despeckle(min);
		spots(6);
		trace(eps);
		if (out_n <= SCOPE_SPRITE_MAX || eps > 3.0f) break;
	}
	kept[k].n = (uint8_t)(out_n < SCOPE_SPRITE_MAX ? out_n : SCOPE_SPRITE_MAX);
	kept[k].key = key;
}

/* Where it is kept, or -1 - the one to give up for it */
static int look(uint32_t key)
{
	int old = 0;

	for (int k = 0; k < KEPT; k++) {
		if (kept[k].used && kept[k].key == key) return k;
		if (kept[k].used < kept[old].used) old = k;
	}
	return -1 - old;
}

static uint32_t now;

int scope_sprite_trace_pixels(const int8_t *pixels, const struct scope_sprite_shape **shapes)
{
	uint32_t key = 84696351u;

	for (int i = 0; i < W * H; i++) key = (key ^ (uint8_t)pixels[i]) * 16777619u;
	int k = look(key);
	if (k < 0) {
		k = -1 - k;
		memcpy(px, pixels, sizeof px);
		fill(k, key, 2);
	}
	kept[k].used = ++now;
	*shapes = kept[k].s;
	return kept[k].n;
}

int scope_sprite_trace(const uint8_t *data, bool multi, uint8_t colour, uint8_t mc1, uint8_t mc2, const struct scope_sprite_shape **shapes)
{
	uint32_t key = 2166136261u;

	for (int i = 0; i < 63; i++) key = (key ^ data[i]) * 16777619u;
	/* the shapes depend on which pixels share a colour, not on the colours: the same for a figure that blinks black */
	colour &= 15; mc1 &= 15; mc2 &= 15;
	key = (key ^ (uint32_t)(multi | (colour == mc1) << 1 | (colour == mc2) << 2 | (mc1 == mc2) << 3)) * 16777619u;
	int k = look(key);
	if (k < 0) {
		k = -1 - k;
		for (int y = 0; y < H; y++) {
			const uint32_t v = (uint32_t)data[3 * y] << 16 | (uint32_t)data[3 * y + 1] << 8 | data[3 * y + 2];

			for (int x = 0; x < W; x++) {
				const uint32_t b = multi ? v >> (22 - (x & ~1)) & 3 : (v >> (23 - x) & 1) * 2;

				px[y][x] = (int8_t)(!b ? -1 : b == 1 ? mc1 : b == 3 ? mc2 : colour);
			}
		}
		fill(k, key, multi ? 3 : 2);
	}
	kept[k].used = ++now;
	*shapes = kept[k].s;
	return kept[k].n;
}

void scope_sprite_draw(struct scope_dl *dl, const struct scope_sprite_shape *s, int n, float x, float y, float size, float inner)
{
	const float was = dl->bright, u = size / 4.0f;

	for (int i = 0; i < n; i++) {
		const float a = x + (float)s[i].v[0] * u, b = y - (float)s[i].v[1] * u;

		dl->bright = s[i].kind == SCOPE_SPRITE_INNER ? was * inner : was;
		if (s[i].kind == SCOPE_SPRITE_SPOT) scope_ellipse(dl, a, b, (float)s[i].v[2] * u, (float)s[i].v[3] * u, 0xff);
		else scope_line(dl, a, b, x + (float)s[i].v[2] * u, y - (float)s[i].v[3] * u);
	}
	dl->bright = was;
}
