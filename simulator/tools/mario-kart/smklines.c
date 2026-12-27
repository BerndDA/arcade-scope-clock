/* Super Mario Kart as strokes, see smklines.h */
#include "smklines.h"
#include "smkdrivers.h"

#include <math.h>
#include <string.h>

#define N 128          /* tiles a side */
#define TILE 8.0f

/* ---- The track, once: the edges between kinds of ground, a tile map's stairs made smooth lines */

/* The game's surfaces: below 0x20 things on the road, 0x20 to 0x2F the end of the world (pits, deep water, out of
 * bounds), 0x40 to 0x4F roads, 0x50 to 0x5F slow ground, 0x80 and up walls */
static bool road(uint8_t s) { return s < 0x20 || (s >= 0x40 && s < 0x50); }
static bool ground(uint8_t s) { return s < 0x20 || (s >= 0x40 && s < 0x80); }
#define ITEM 0x14
#define GOLD 0x1A
static bool mark(uint8_t s) { return s < 0x20 && s != 0x1E && s != ITEM && s != GOLD; }

static const uint8_t *map, *surf;
static uint8_t at(int x, int y) { return x < 0 || y < 0 || x >= N || y >= N ? 0x26 : surf[map[N * y + x]]; }

/* What is traced: 1 inside, 0 outside; the road smoothed, so that its diagonal edges come out straight */
static float field(int kind, int x, int y)
{
	if (kind == SMK_WALL) return ground(at(x, y)) ? 1.0f : 0.0f;
	if (kind == SMK_MARK) return mark(at(x, y)) ? 1.0f : 0.0f;
	static const float w[3] = {0.25f, 0.5f, 0.25f};
	float s = 0.0f;
	for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (road(at(x + i, y + j))) s += w[i + 1] * w[j + 1];
	return s;
}

/* Marching squares between the tiles' middles: each cell's edge pieces, followed from cell to cell. used: bit 0
 * and 1, the piece(s) of a cell already in a line */
static uint8_t used[N + 1][N + 1];

struct cross { int cx, cy, side; };   /* a cell (its upper left tile cx - 1, cy - 1) and its side 0 up, 1 right, 2 down, 3 left */

static void corners(int kind, int cx, int cy, float c[4])
{
	c[0] = field(kind, cx - 1, cy - 1);
	c[1] = field(kind, cx, cy - 1);
	c[2] = field(kind, cx, cy);
	c[3] = field(kind, cx - 1, cy);
}

/* From the side the line comes in by to the one it leaves by, the inside on its right; -1: none */
static int leave(const float c[4], int in)
{
	bool a[4];
	for (int k = 0; k < 4; k++) a[k] = c[k] >= 0.5f;
	/* a side s lies between the corners s and s + 1; walk round from it until the next change */
	for (int k = 1; k < 4; k++) {
		int s = (in + 4 - k) % 4;   /* anticlockwise: keeps to the inside's corner */
		if (a[s] != a[(s + 1) % 4]) return s;
	}
	return -1;
}

static void place(const float c[4], const struct cross *p, bool sharp, float *x, float *y)
{
	const float a = c[p->side], b = c[(p->side + 1) % 4];
	float f = sharp ? 0.5f : (0.5f - a) / (b - a);
	const float x0 = ((float)p->cx - 0.5f) * TILE, y0 = ((float)p->cy - 0.5f) * TILE;
	switch (p->side) {
	case 0: *x = x0 + f * TILE; *y = y0; break;
	case 1: *x = x0 + TILE; *y = y0 + f * TILE; break;
	case 2: *x = x0 + TILE - f * TILE; *y = y0 + TILE; break;
	default: *x = x0; *y = y0 + TILE - f * TILE; break;
	}
}

/* Ramer-Douglas-Peucker on a line's points, in place; returns how many stay */
#define PATH 2048
static float px[PATH], py[PATH];
static uint8_t keep[PATH];
static int thin(int n, float tol)
{
	static int16_t stack[64][2];
	int sp = 0, m = 0;
	memset(keep, 0, (size_t)n);
	keep[0] = keep[n - 1] = 1;
	stack[sp][0] = 0;
	stack[sp++][1] = (int16_t)(n - 1);
	while (sp) {
		const int a = stack[--sp][0], b = stack[sp][1];
		const float dx = px[b] - px[a], dy = py[b] - py[a], l = sqrtf(dx * dx + dy * dy);
		float far = tol;
		int k = -1;
		for (int i = a + 1; i < b; i++) {
			const float ex = px[i] - px[a], ey = py[i] - py[a];
			const float d = l > 0.01f ? fabsf(ex * dy - ey * dx) / l : sqrtf(ex * ex + ey * ey);
			if (d > far) { far = d; k = i; }
		}
		if (k < 0 || sp > 61) continue;
		keep[k] = 1;
		stack[sp][0] = (int16_t)a; stack[sp++][1] = (int16_t)k;
		stack[sp][0] = (int16_t)k; stack[sp++][1] = (int16_t)b;
	}
	for (int i = 0; i < n; i++) if (keep[i]) { px[m] = px[i]; py[m++] = py[i]; }
	return m;
}

static bool add(struct smk_track *t, int kind, int n)
{
	if (t->n >= SMK_LINES || t->verts + n > SMK_VERTS) return false;
	t->line[t->n].from = t->verts;
	t->line[t->n].n = (uint16_t)n;
	t->line[t->n++].kind = (uint8_t)kind;
	memcpy(t->x + t->verts, px, (size_t)n * sizeof *px);
	memcpy(t->y + t->verts, py, (size_t)n * sizeof *py);
	t->verts = (uint16_t)(t->verts + n);
	return true;
}

static bool contours(struct smk_track *t, int kind)
{
	bool ok = true;
	memset(used, 0, sizeof used);
	for (int cy = 0; cy <= N; cy++) for (int cx = 0; cx <= N; cx++) for (int side = 0; side < 4; side++) {
		float c[4];
		corners(kind, cx, cy, c);
		/* a start: a piece that comes in by this side with the inside on its right */
		if (!(c[side] < 0.5f && c[(side + 1) % 4] >= 0.5f) || used[cy][cx] >> side & 1) continue;
		struct cross p = {cx, cy, side};
		int n = 0;
		for (;;) {
			if (used[p.cy][p.cx] >> p.side & 1) break;   /* round */
			used[p.cy][p.cx] |= (uint8_t)(1u << p.side);
			corners(kind, p.cx, p.cy, c);
			if (n < PATH - 2) { place(c, &p, kind != SMK_ROAD, &px[n], &py[n]); n++; }
			const int o = leave(c, p.side);
			if (o < 0) break;
			p.cx += o == 1 ? 1 : o == 3 ? -1 : 0;
			p.cy += o == 2 ? 1 : o == 0 ? -1 : 0;
			p.side = (o + 2) % 4;
			if (p.cx < 0 || p.cy < 0 || p.cx > N || p.cy > N) break;
		}
		if (n < 3) continue;
		px[n] = px[0]; py[n] = py[0]; n++;
		/* a ring: cut at its farthest point, so its start is no corner by chance */
		n = thin(n, kind == SMK_ROAD ? 2.5f : kind == SMK_WALL ? 5.0f : 3.0f);
		if (n >= 3) ok &= add(t, kind, n);
	}
	return ok;
}

/* ---- What is painted on the road in white: from the tiles' pixels. Small shapes only, made strokes; the long
 * lines along the road are its edges, and already there */
static const uint16_t *tiles;
static bool bright[256];
static uint8_t check[256];   /* by tile: the chequered start line */

static uint8_t pixel(int tile, int x, int y) { return (uint8_t)(tiles[64 * tile + 8 * y + x] >> 8); }
static bool white(int x, int y)
{
	if (x < 0 || y < 0 || x >= 8 * N || y >= 8 * N) return false;
	const uint8_t m = map[N * (y >> 3) + (x >> 3)];
	return surf[m] >= 0x40 && surf[m] < 0x50 && !check[m] && bright[pixel(m, x & 7, y & 7)];
}

static bool chequered(int m)
{
	for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
		const bool b = bright[pixel(m, x, y)];
		if ((x < 6 && bright[pixel(m, x + 2, y)] == b) || (y < 6 && bright[pixel(m, x, y + 2)] == b)) return false;
	}
	return true;
}

#define SHAPE 48                          /* pixels: what is larger is no marking */
static uint8_t blob[SHAPE][2 * SHAPE];    /* around its first pixel, which is at 0, SHAPE; 1: in it, 2: in a stroke, too */

static bool stroke(struct smk_track *t, int kind, float x1, float y1, float x2, float y2)
{
	px[0] = x1; py[0] = y1; px[1] = x2; py[1] = y2;
	return add(t, kind, 2);
}

/* The shape whose first pixel, row by row, is x0, y0; its bars become strokes */
static bool marking(struct smk_track *t, int x0, int y0)
{
	static uint8_t sx[2 * SHAPE * SHAPE], sy[2 * SHAPE * SHAPE];
	int n = 1, total = 0;
	bool ok = true;

	memset(blob, 0, sizeof blob);
	blob[0][SHAPE] = 1;
	sx[0] = SHAPE; sy[0] = 0;
	while (n) {
		const int x = sx[--n], y = sy[n];
		total++;
		for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
			const int u = x + i, v = y + j;
			if (!white(x0 + u - SHAPE, y0 + v)) continue;
			if (v < 0 || (v == 0 && u < SHAPE) || v >= SHAPE || u < 0 || u >= 2 * SHAPE) return true;   /* not its first pixel, or too large */
			if (blob[v][u]) continue;
			blob[v][u] = 1;
			sx[n] = (uint8_t)u;
			sy[n++] = (uint8_t)v;
		}
	}
	if (total < 8) return true;
	/* bars: at least 5 long and twice as long as wide; across, then down */
#define IN(d, a, b) ((d) ? blob[a][b] : blob[b][a])
	for (int d = 0; d < 2; d++) {
		const int A = d ? SHAPE : 2 * SHAPE, B = d ? 2 * SHAPE : SHAPE;
		for (int b = 0; b < B; b++) for (int a = 0; a < A; a++) {
			if (!IN(d, a, b)) continue;
			int e = a, w = 1, fresh = 0;
			while (e < A && IN(d, e, b)) fresh += IN(d, e++, b) == 1;
			const int len = e - a;
			if (len >= 5 && 2 * fresh > len) {
				for (; b + w < B; w++) {
					int in = 0;
					for (int k = a; k < e; k++) in += IN(d, k, b + w) != 0;
					if (in < len - 1) break;
				}
				if (2 * w <= len) {
					for (int j = 0; j < w; j++) for (int k = a; k < e; k++) if (IN(d, k, b + j)) { if (d) blob[k][b + j] = 2; else blob[b + j][k] = 2; }
					const float m = (float)b + 0.5f * (float)w, p = (float)a + 0.5f, q = (float)e - 0.5f;
					const float ox = (float)(x0 - SHAPE), oy = (float)y0;
					ok &= d ? stroke(t, SMK_PAINT, ox + m, oy + p, ox + m, oy + q) : stroke(t, SMK_PAINT, ox + p, oy + m, ox + q, oy + m);
				}
			}
			a = e;
		}
	}
#undef IN
	return ok;
}

/* The item panels, 2 x 2 tiles each, and the coins, a tile each. The question mark stands the way the track runs:
 * of its four turns the one that lies best on the panel's own (in the frame's colour) */
static bool things(struct smk_track *t, const uint16_t *vram)
{
	static const float sign[8][2] = {{0, -1.5f}, {-0.3f, 0.4f}, {-2.5f, 1.2f}, {-2.5f, 3.2f}, {-1.3f, 4}, {1.8f, 4}, {2.9f, 3}, {2.9f, 1.6f}};
	static const float dot[2][2] = {{0, -4.8f}, {0, -3.4f}};
	static uint8_t taken[N / 8][N];   /* a bit a tile */
	bool ok = true;
	tiles = vram;
	memset(taken, 0, sizeof taken);
#define FREE(x, y) (at(x, y) == ITEM && !(taken[(y) >> 3][x] >> ((y) & 7) & 1))
	for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
		const float l = TILE * (float)x, u = TILE * (float)y;
		if (at(x, y) == GOLD) { px[0] = l + 3.5f; py[0] = u + 3.0f; ok &= add(t, SMK_COIN, 1); }
		if (!FREE(x, y)) continue;
		const bool whole = FREE(x + 1, y) && FREE(x, y + 1) && FREE(x + 1, y + 1);
		const float w = whole ? 15.5f : 7.5f;
		for (int j = 0; whole && j < 4; j++) taken[(y + (j >> 1)) >> 3][x + (j & 1)] |= (uint8_t)(1u << ((y + (j >> 1)) & 7));
		for (int j = 0; j < 5; j++) { px[j] = j == 1 || j == 2 ? l + w : l + 0.5f; py[j] = j == 2 || j == 3 ? u + w : u + 0.5f; }
		ok &= add(t, SMK_PANEL, 5);
		if (!whole || !vram) continue;
		int turn = 0, best = -1;
		for (int r = 0; r < 4; r++) {
			int hits = 0;
			for (int j = 0; j < 10; j++) {
				float a = j < 8 ? sign[j][0] : dot[j - 8][0], b = j < 8 ? sign[j][1] : dot[j - 8][1];
				for (int k = 0; k < r; k++) { const float c = a; a = -b; b = c; }
				const int p = (int)(8.0f + a), q = (int)(8.0f + b);
				hits += pixel(map[N * (y + (q >> 3)) + x + (p >> 3)], p & 7, q & 7) == pixel(map[N * y + x], 0, 0);
			}
			if (hits > best) { best = hits; turn = r; }
		}
		for (int j = 0; j < 10; j++) {
			float a = j < 8 ? sign[j][0] : dot[j - 8][0], b = j < 8 ? sign[j][1] : dot[j - 8][1];
			for (int k = 0; k < turn; k++) { const float c = a; a = -b; b = c; }
			const int o = j < 8 ? j : j - 8;
			px[o] = l + 8.0f + a;
			py[o] = u + 8.0f + b;
			if (j == 7) ok &= add(t, SMK_GLYPH, 8);
		}
		ok &= add(t, SMK_GLYPH, 2);
	}
#undef FREE
	return ok;
}

static void white_of(const uint16_t *color)   /* bright and check; tiles is set */
{
	for (int c = 0; c < 256; c++) bright[c] = c && (color[c] & 31) >= 22 && (color[c] >> 5 & 31) >= 22 && (color[c] >> 10 & 31) >= 22;
	for (int m = 0; m < 256; m++) check[m] = chequered(m);
}

static bool paint(struct smk_track *t, const uint16_t *vram, const uint16_t *color)
{
	bool ok = true;
	tiles = vram;
	white_of(color);
	for (int y = 0; y < 8 * N; y++) for (int x = 0; x < 8 * N; x++) {
		if (!(x & 7) && (surf[map[N * (y >> 3) + (x >> 3)]] & 0xF0) != 0x40) { x += 7; continue; }
		if (white(x, y) && !white(x - 1, y) && !white(x - 1, y - 1) && !white(x, y - 1) && !white(x + 1, y - 1)) ok &= marking(t, x, y);
	}
	/* The start line: a ladder over the chequered tiles, side by side in a row */
	for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
		int e = x;
		while (e < N && check[map[N * y + e]]) e++;
		if (e - x >= 3) {
			const float l = TILE * (float)x, r = TILE * (float)e, u = TILE * (float)y;
			ok &= stroke(t, SMK_START, l, u + 0.5f * TILE, r, u + 0.5f * TILE);   /* for the map */
			ok &= stroke(t, SMK_PAINT, l, u, r, u);
			ok &= stroke(t, SMK_PAINT, l, u + TILE, r, u + TILE);
			for (int k = x + 1; k < e; k++) ok &= stroke(t, SMK_PAINT, TILE * (float)k, u, TILE * (float)k, u + TILE);
		}
		if (e > x) x = e;
	}
	return ok;
}

/* Mean colours, the squared distance */
static float apart(const float a[3], const float b[3])
{
	float s = 0.0f;
	for (int k = 0; k < 3; k++) s += (a[k] - b[k]) * (a[k] - b[k]);
	return s;
}

void smk_guess(uint8_t surface[256], const uint8_t *m, const uint16_t *vram, const uint16_t *color)
{
	static float mean[256][3];
	static uint16_t near[256], all[256];
	bool any = false;

	tiles = vram;
	white_of(color);
	memset(near, 0, sizeof near);
	memset(all, 0, sizeof all);
	for (int i = 0; i < 256; i++) {
		mean[i][0] = mean[i][1] = mean[i][2] = 0.0f;
		for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
			const uint16_t c = color[pixel(i, x, y)];
			for (int k = 0; k < 3; k++) mean[i][k] += (float)(c >> 5 * k & 31) / 64.0f;
		}
	}
	for (int i = 0; i < N * N; i++) {   /* the tiles before and behind the start line */
		if (all[m[i]] < 0xFFFF) all[m[i]]++;
		if (!check[m[i]]) continue;
		any = true;
		for (int d = -6; d <= 6; d++) {
			const int j = i + N * d;
			if (j >= 0 && j < N * N && !check[m[j]]) near[m[j]]++;
		}
	}
	/* no line to be seen (Bowser's castle): what there is most of, without the very first, the world around */
	uint16_t *const count = any ? near : all;
	int like[3], n = 0;
	for (int k = any ? 0 : -1; k < 3; k++) {
		int best = 0;
		for (int i = 1; i < 256; i++) if (count[i] > count[best]) best = i;
		if (!count[best]) break;
		if (k >= 0) like[n++] = best;
		count[best] = 0;
	}
	for (int i = 0; i < 256; i++) {
		surface[i] = check[i] ? 0x40 : 0x54;
		for (int k = 0; k < n; k++) if (apart(mean[i], mean[like[k]]) < 25.0f) surface[i] = 0x40;
	}
}

/* The small map: each of its strokes, however short, takes a whole orbit. So for it as few lines as stay within
 * SMALL_OFF map pixels of the edge (1 is 0.02 mm on a scope), from some of its points to others, and no islands */
#ifndef SMALL_OFF
#define SMALL_OFF 16.0f
#endif
#define SMALL_ISLAND 80.0f
static bool chord(const float *x, const float *y, int a, int b)
{
	const float dx = x[b] - x[a], dy = y[b] - y[a], l = dx * dx + dy * dy;
	for (int i = a + 1; i < b; i++) {
		const float px = x[i] - x[a], py = y[i] - y[a];
		float s = l > 0.0f ? (px * dx + py * dy) / l : 0.0f;
		s = s < 0.0f ? 0.0f : s > 1.0f ? 1.0f : s;
		const float ex = px - s * dx, ey = py - s * dy;
		if (ex * ex + ey * ey > SMALL_OFF * SMALL_OFF) return false;
	}
	return true;
}
static void small_map(struct smk_track *t)
{
	static uint16_t pieces[SMK_VERTS], before[SMK_VERTS];   /* up to each point: how many at least, and from where the last */
	memset(t->small, 0, sizeof t->small);
	t->by_hand = 0;
	for (int i = 0; i < t->n; i++) {
		const int from = t->line[i].from, last = t->line[i].n - 1;
		const float *x = t->x + from, *y = t->y + from;
		if (t->line[i].kind != SMK_ROAD && t->line[i].kind != SMK_START) continue;
		float far = 0.0f;
		for (int j = 1; j <= last; j++) far = fmaxf(far, fabsf(x[j] - x[0]) + fabsf(y[j] - y[0]));
		if (last < 1 || (t->line[i].kind == SMK_ROAD && far < SMALL_ISLAND)) continue;
		for (int j = 1; j <= last; j++) pieces[j] = 0xFFFF;
		pieces[0] = 0;
		for (int a = 0; a < last; a++) for (int b = a + 1, no = 0; b <= last && no < 12; b++) {   /* (round a bend it won't fit again) */
			if (!chord(x, y, a, b)) { no++; continue; }
			no = 0;
			if (pieces[a] + 1 < pieces[b]) { pieces[b] = (uint16_t)(pieces[a] + 1); before[b] = (uint16_t)a; }
		}
		for (int j = last;; j = before[j]) {
			t->small[(from + j) >> 3] |= (uint8_t)(1 << ((from + j) & 7));
			if (!j) break;
		}
	}
}

/* The maps drawn by hand, in the map's pixels; -1: the line's end. Koopa Beach 2, whose shallows are a tangle on so
 * small a map: the shore, the wall one drives round, the start */
static const int16_t KOOPA_2[][2] = {
	{250, 325}, {200, 312}, {122, 262}, {130, 195}, {185, 110}, {290, 76}, {365, 98}, {508, 60}, {625, 92}, {700, 150}, {705, 185},
	{768, 240}, {770, 285}, {895, 380}, {890, 435}, {937, 475}, {908, 545}, {952, 580}, {925, 640}, {938, 785}, {845, 840}, {765, 836}, {640, 777},
	{615, 800}, {615, 855}, {548, 860}, {540, 925}, {462, 957}, {412, 960}, {335, 913}, {295, 937}, {240, 910}, {145, 875}, {122, 835}, {150, 760},
	{235, 735}, {218, 690}, {290, 620}, {365, 600}, {350, 545}, {385, 490}, {390, 420}, {415, 380}, {370, 322}, {-1, -1},
	{218, 312}, {218, 240}, {240, 218}, {576, 218}, {600, 240}, {600, 532}, {854, 535}, {856, 676}, {418, 680}, {262, 835}, {-1, -1},
	{474, 680}, {473, 314}, {218, 312}, {-1, -1},
	{656, 284}, {770, 284}, {-1, -1},
};
void smk_map_by_hand(struct smk_track *t, int number) { t->by_hand = number == 6; }

bool smk_trace(struct smk_track *t, const uint8_t *m, const uint8_t *surface, const uint16_t *vram, const uint16_t *color)
{
	map = m;
	surf = surface;
	t->n = t->verts = 0;
	bool ok = contours(t, SMK_ROAD);
	ok &= contours(t, SMK_WALL);
	ok &= things(t, vram);
	ok &= contours(t, SMK_MARK);
	if (vram) ok &= paint(t, vram, color);
	small_map(t);
	return ok;
}

/* ---- The view: the DSP-1's own projection (its "parameter" and "project" commands) in float. Its units are a
 * quarter of a map pixel */

void smk_look(struct smk_view *v, const int16_t in[7])
{
	const float turn = 6.2831853f / 65536.0f, a = (float)in[5] * turn, z = (float)in[6] * turn, lfe = (float)in[3];

	v->nx = -sinf(z) * sinf(a);
	v->ny = sinf(z) * cosf(a);
	v->nz = cosf(z);
	v->hx = cosf(a);
	v->hy = sinf(a);
	v->vx = -cosf(z) * sinf(a);
	v->vy = cosf(z) * cosf(a);
	v->vz = -sinf(z);
	v->ex = (float)in[0] + lfe * v->nx;
	v->ey = (float)in[1] + lfe * v->ny;
	v->ez = (float)in[2] + lfe * v->nz;
	v->les = (float)in[4];
}

int smk_karts(struct smk_kart k[SMK_KARTS], const uint8_t *ram, const int16_t in[7])
{
	int hero = 0;
	float best = 0.0f;
	for (int i = 0; i < 8; i++) {
		const uint8_t *p = ram + 0x1000 + 0x100 * i;   /* + 18 x, 1C y, 20 the height (17, 1B, 1F their fractions), 2A the way it faces, 12 who */
#define W(o) (float)(int16_t)(p[o] | p[(o) + 1] << 8)
		k[i] = (struct smk_kart){W(0x18) + (float)p[0x17] / 256.0f, W(0x1C) + (float)p[0x1B] / 256.0f, W(0x20) + (float)p[0x1F] / 256.0f, W(0x2A) * (6.2831853f / 65536.0f), p[0x12] >> 1 & 7, false};
#undef W
		const float dx = 4.0f * k[i].x - (float)in[0], dy = 4.0f * k[i].y - (float)in[1], q = dx * dx + dy * dy;
		if (!i || q < best) { best = q; hero = i; }
	}
	k[hero].hero = true;
	/* The camera follows the player in whole quarters of a pixel: from exactly there the kart stands still in the picture */
	if (best < 2.0f) { k[hero].x = 0.25f * (float)in[0]; k[hero].y = 0.25f * (float)in[1]; }
	/* The track's objects: four of 128 bytes, laid out as the karts, the game puts the next ones in as the player
	 * comes round. 04: what it is, the address of its code */
	int n = 8;
	for (int i = 0; i < 4; i++) {
		const uint8_t *p = ram + 0x1800 + 0x80 * i;
		if (p[4] == 0xE7 && p[5] == 0xE4) k[n++] = (struct smk_kart){(float)(p[0x18] | p[0x19] << 8), (float)(p[0x1C] | p[0x1D] << 8), 0.0f, 0.0f, SMK_PIPE, false};
	}
	/* Thrown or dropped: the same again, 12: 0 when gone, 7C its picture, 14: 0600 a red shell */
	for (int i = 0; i < 4; i++) {
		const uint8_t *p = ram + 0x1A00 + 0x80 * i;
#define W(o) (p[o] | p[(o) + 1] << 8)
		if (W(0x04) != 0xF243 || !W(0x12)) continue;
		const int pic = W(0x7C);
		const uint8_t what = pic == 0x8000 ? 3 : pic == 0x8280 || pic == 0x8500 ? (W(0x14) & 0x600 ? 5 : 4) : pic == 0x8780 ? 0 : SMK_ITEMS;
		k[n++] = (struct smk_kart){(float)W(0x18) + (float)p[0x17] / 256.0f, (float)W(0x1C) + (float)p[0x1B] / 256.0f, (float)(int16_t)W(0x20) + (float)p[0x1F] / 256.0f, 0.0f, (uint8_t)(SMK_THROWN + what), false};
#undef W
	}
	return n;
}

void smk_status(struct smk_status *s, const struct smk_kart *karts, const uint8_t *ram)
{
	int h = 0;
	while (h < 7 && !karts[h].hero) h++;
	if (ram[0x10C1] >= 0x85 && ram[0x10C1] < 0xC0) h = 0;   /* the player is home and off the road: the nearest is somebody else */
	const uint8_t *p = ram + 0x1000 + 0x100 * h;   /* + 40 the place from 0, doubled; C1 the lap: 7F before the line, 80 the first */
	const int lap = p[0xC1] - 0x7F;
	s->place = (uint8_t)((p[0x40] >> 1 & 7) + 1);
	s->lap = (uint8_t)(lap < 1 ? 1 : lap > 5 ? 5 : lap);
	/* 0D70 the item, 0D71 its state: A0 the box still rolls, 80 it blinks (0D78 counts down), C0 it can be used */
	const uint8_t state = ram[0xD71];
	const bool dark = !(state & 0x80) || (!(state & 0x60) && ram[0xD78] & 8);
	s->item = dark || ram[0xD70] >= SMK_ITEMS ? -1 : (int8_t)ram[0xD70];
}

/* On the Pico: what a race's picture takes its time in, in the RAM */
#ifndef SMK_RAM
#define SMK_RAM
#endif
static struct smk_shape *out;
static int n_out, max_out;
static float SX, X_MAX, Y_LOW, Y_HIGH, Y0;   /* picture units per screen pixel, the picture's edges, the look-at's height */

/* What the karts drawn so far hide: boxes on the screen */
#define BOXES 40
static struct { float x0, x1, y0, y1; } box[BOXES];
static int n_box;
static int n_cover;   /* of them, the menus' over the race: they stay */
static int first_box;

/* The part a..b of a line that lies in a rectangle; false: none */
static SMK_RAM bool within(float x1, float y1, float dx, float dy, float x0, float xe, float y0, float ye, float *a, float *b)
{
	const float p[4] = {-dx, dx, -dy, dy}, q[4] = {x1 - x0, xe - x1, y1 - y0, ye - y1};
	for (int k = 0; k < 4; k++) {
		if (p[k] == 0.0f) { if (q[k] < 0.0f) return false; continue; }
		const float r = q[k] / p[k];
		if (p[k] < 0.0f) { if (r > *a) *a = r; } else if (r < *b) *b = r;
	}
	return *a < *b;
}

/* The part a..b of a line, without what the boxes from i on hide */
static SMK_RAM void shown(float x1, float y1, float dx, float dy, float a, float b, int i, int part)
{
	const float left = dx < 0.0f ? x1 + dx : x1, right = dx < 0.0f ? x1 : x1 + dx, low = dy < 0.0f ? y1 + dy : y1, high = dy < 0.0f ? y1 : y1 + dy;
	for (; i < n_box; i++) {
		if (right < box[i].x0 || left > box[i].x1 || high < box[i].y0 || low > box[i].y1) continue;   /* nearly all: not near it */
		float c = a, d = b;
		if (!within(x1, y1, dx, dy, box[i].x0, box[i].x1, box[i].y0, box[i].y1, &c, &d)) continue;
		if (c > a) shown(x1, y1, dx, dy, a, c, i + 1, part);
		if (d >= b) return;
		a = d;
	}
	if ((b - a) * (fabsf(dx) + fabsf(dy)) < 0.002f || n_out >= max_out) return;
	out[n_out++] = (struct smk_shape){SMK_LINE, 0xFF, (uint8_t)part, {x1 + a * dx, y1 + a * dy, x1 + b * dx, y1 + b * dy}};
}

static SMK_RAM void line(float x1, float y1, float x2, float y2, int part)
{
	float a = 0.0f, b = 1.0f;
	if ((x1 < -X_MAX && x2 < -X_MAX) || (x1 > X_MAX && x2 > X_MAX) || (y1 < Y_LOW && y2 < Y_LOW) || (y1 > Y_HIGH && y2 > Y_HIGH)) return;
	if (within(x1, y1, x2 - x1, y2 - y1, -X_MAX, X_MAX, Y_LOW, Y_HIGH, &a, &b)) shown(x1, y1, x2 - x1, y2 - y1, a, b, first_box, part);
}

static SMK_RAM void ellipse(float cx, float cy, float rx, float ry, uint8_t mask, int part)
{
	if (cx - rx < -X_MAX || cx + rx > X_MAX || cy - ry < Y_LOW || cy + ry > Y_HIGH || n_out >= max_out) return;
	static float c[8], s[8];
	if (c[0] == 0.0f) for (int k = 0; k < 8; k++) { const float t = ((float)k + 0.5f) * 0.78539816f; c[k] = cosf(t); s[k] = sinf(t); }
	for (int k = 0; k < 8; k++) {   /* its hidden eighths, by their middles */
		const float x = cx - rx * c[k], y = cy + ry * s[k];
		for (int i = first_box; i < n_box; i++)
			if (x > box[i].x0 && x < box[i].x1 && y > box[i].y0 && y < box[i].y1) mask &= (uint8_t)~(1u << k);
	}
	if (mask) out[n_out++] = (struct smk_shape){SMK_ELLIPSE, mask, (uint8_t)part, {cx, cy, rx, ry}};
}

#define NEAR 60.0f     /* DSP units before the eye */
struct cam { float d, h, v; };
static SMK_RAM struct cam to_cam(const struct smk_view *w, float x, float y, float z)   /* map pixels; z up */
{
	const float dx = 4.0f * x - w->ex, dy = 4.0f * y - w->ey, dz = 4.0f * z - w->ez;
	return (struct cam){-(dx * w->nx + dy * w->ny + dz * w->nz), dx * w->hx + dy * w->hy, dx * w->vx + dy * w->vy + dz * w->vz};
}

static SMK_RAM void seg3(const struct smk_view *w, struct cam a, struct cam b, int part)
{
	if (a.d < NEAR && b.d < NEAR) return;
	if (a.d < NEAR || b.d < NEAR) {
		const float f = (NEAR - a.d) / (b.d - a.d);
		const struct cam m = {NEAR, a.h + f * (b.h - a.h), a.v + f * (b.v - a.v)};
		if (a.d < NEAR) a = m; else b = m;
	}
	const float ka = w->les * SX / a.d, kb = w->les * SX / b.d;
	line(ka * a.h, Y0 - ka * a.v, kb * b.h, Y0 - kb * b.v, part);
}

/* Strokes drawn by hand (smkdrivers.h) at cx, cy, a unit h large; flip -1: mirrored; near: with the details */
static SMK_RAM void strokes(const int8_t *q, float cx, float cy, float h, float flip, bool near, int part)
{
	while (*q) {
		const int8_t op = *q++;
		if (op == SMK_D) {
			if (!near) break;
		} else if (op == SMK_P) {
			const int n = *q++;
			for (int j = 1; j < n; j++)
				line(cx + flip * h * (float)q[2 * j - 2], cy + h * (float)q[2 * j - 1], cx + flip * h * (float)q[2 * j], cy + h * (float)q[2 * j + 1], part);
			q += 2 * n;
		} else {
			uint8_t m = (uint8_t)q[4];
			if (flip < 0.0f) {   /* mirrored: eighth k becomes 3 - k */
				uint8_t t = 0;
				for (int j = 0; j < 8; j++) if (m >> j & 1) t |= (uint8_t)(1u << ((11 - j) & 7));
				m = t;
			}
			ellipse(cx + flip * h * (float)q[0], cy + h * (float)q[1], h * (float)q[2], h * (float)q[3], m, part);
			q += 5;
		}
	}
}

/* A circle lying flat at height z, or an arc of it */
static void flat(const struct smk_view *w, float x, float y, float z, float r, uint8_t mask, int part)
{
	const float fx = w->hy, fy = -w->hx;   /* ahead, on the ground */
	const struct cam m = to_cam(w, x, y, z), p = to_cam(w, x + r * fx, y + r * fy, z), q = to_cam(w, x - r * fx, y - r * fy, z);
	const float k = w->les * SX;
	if (q.d < NEAR) return;
	const float top = -p.v / p.d, low = -q.v / q.d;
	ellipse(k * m.h / m.d, Y0 + k * 0.5f * (top + low), 4.0f * k * r / m.d, fmaxf(k * 0.5f * (top - low), 0.003f), mask, part);
}

/* A pipe standing on the road, its rim wider: 6 map pixels across, 8.5 high */
static void pipe(const struct smk_view *w, const struct smk_kart *k)
{
	static const float r = 2.6f, rim = 3.1f, h = 8.5f, low = 5.6f;
	const struct cam foot = to_cam(w, k->x, k->y, 0.0f), under = to_cam(w, k->x, k->y, low), top = to_cam(w, k->x, k->y, h);
	if (foot.d < NEAR || under.d < NEAR || top.d < NEAR) return;
	const float s = w->les * SX, a = s / foot.d, b = s / under.d, c = s / top.d;
	const float y0 = Y0 - a * foot.v, y1 = Y0 - b * under.v, y2 = Y0 - c * top.v;
	const bool near = 34.0f * w->les / foot.d > 6.0f;   /* its height in the game's pixels */
	for (int i = -1; i <= 1; i += 2) {
		const float e = 4.0f * (float)i;
		line(a * (foot.h + e * r), y0, b * (under.h + e * r), y1, SMK_FIELD);
		if (near) line(b * (under.h + e * rim), y1, c * (top.h + e * rim), y2, SMK_FIELD);
	}
	flat(w, k->x, k->y, h, rim, 0xFF, SMK_FIELD);
	if (near) {
		flat(w, k->x, k->y, low, rim, 0xF0, SMK_FIELD);
		flat(w, k->x, k->y, 0.0f, r, 0xF0, SMK_FIELD);
	}
	if (n_box < BOXES) {
		box[n_box].x0 = b * (under.h - 4.0f * rim); box[n_box].x1 = b * (under.h + 4.0f * rim);
		box[n_box].y0 = y0; box[n_box++].y1 = y2;
	}
}

/* A kart: a solid with flat sides, wide and high at the back, map pixels: x right, y forward, z up */
static const float body[8][3] = {
	{-2.3f, -3.2f, 0.6f}, {2.3f, -3.2f, 0.6f}, {2.3f, -3.2f, 2.2f}, {-2.3f, -3.2f, 2.2f},
	{-1.5f, 3.6f, 0.6f}, {1.5f, 3.6f, 0.6f}, {1.5f, 3.6f, 1.4f}, {-1.5f, 3.6f, 1.4f},
};
static const uint8_t face[5][4] = {{0, 1, 2, 3}, {5, 4, 7, 6}, {1, 5, 6, 2}, {4, 0, 3, 7}, {3, 2, 6, 7}};   /* back, front, right, left, top */

static SMK_RAM void kart(const struct smk_view *w, const struct smk_kart *k)
{
	const float c = cosf(k->turn), s = sinf(k->turn);
	const int part = k->hero ? SMK_HERO : SMK_OTHERS;
	const struct cam mid = to_cam(w, k->x, k->y, k->z);
	if (mid.d < NEAR) return;
	const float unit = w->les * SX / mid.d, cx = unit * mid.h, cy = Y0 - unit * mid.v;   /* a sprite's pixel on the screen, and where it stands */
	const float px30 = 30.0f * w->les / mid.d;                                          /* its height in the game's pixels */
	const struct smk_driver *who = &smk_drivers[k->driver & 7];
	if (cx < -X_MAX - 20.0f * unit || cx > X_MAX + 20.0f * unit) return;
	if (px30 < 4.0f) {
		ellipse(cx, cy + 10.0f * unit, 5.0f * unit + 0.004f, 7.0f * unit + 0.004f, 0xFF, part);
		return;
	}
	/* From where it is seen: 0 from behind, a quarter: its right side points away, it goes to the right */
	float rel = k->turn - atan2f(w->hy, w->hx) - atan2f(mid.h, mid.d);
	rel -= 6.2831853f * floorf(rel / 6.2831853f + 0.5f);
	const float off = fabsf(rel);
	const int view = off < 0.6f ? SMK_BEHIND : off < 2.5f ? SMK_SIDE : SMK_FRONT;
	const float flip = view == SMK_SIDE && rel < 0.0f ? -1.0f : 1.0f;

#define AT(p, q, r) k->x + (p) * c + (q) * s, k->y + (p) * s - (q) * c, k->z + (r)
	/* the wheels: from behind the rear ones, from the front the front ones, in between all but the hidden one */
	const float thick = 0.45f, r = 1.15f, look = fabsf(sinf(rel));
	for (int i = 0; i < 4 && px30 > 7.0f; i++) {
		const bool right = i & 1, front = i & 2;
		if (off < 0.45f ? front : off > 2.69f ? !front : (right != (rel > 0.0f) && (front != (off > 1.5708f) || fabsf(off - 1.5708f) < 0.4f))) continue;
		const struct cam m = to_cam(w, AT(right ? 3.0f : -3.0f, front ? 2.6f : -2.6f, r));
		if (m.d < NEAR) continue;
		const float u = 4.0f * w->les * SX / m.d;
		ellipse(u * 0.25f * m.h, Y0 - u * 0.25f * m.v, u * (thick + (r - thick) * look), u * r, 0xFF, part);
	}
	/* the body: the edges of the sides that face the eye, each once */
	struct cam p[8];
	uint8_t done[8] = {0};
	for (int i = 0; i < 8; i++) p[i] = to_cam(w, AT(body[i][0], body[i][1], body[i][2]));
	for (int f = 0; f < 5 && px30 > 9.0f; f++) {
		const struct cam *a = &p[face[f][0]], *b = &p[face[f][1]], *e = &p[face[f][2]];
		if (a->d < NEAR || b->d < NEAR || e->d < NEAR) continue;
		const float ax = a->h / a->d, ay = -a->v / a->d, bx = b->h / b->d - ax, by = -b->v / b->d - ay, ex = e->h / e->d - ax, ey = -e->v / e->d - ay;
		if (bx * ey - by * ex <= 0.0f || f == 4) continue;   /* (the top: the driver sits there) */
		for (int j = 0; j < 4; j++) {
			const int m = face[f][j], n = face[f][(j + 1) & 3];
			if (done[m] >> n & 1) continue;
			done[m] |= (uint8_t)(1u << n);
			done[n] |= (uint8_t)(1u << m);
			seg3(w, p[m], p[n], part);
		}
	}
#undef AT
	/* the driver */
	const float h = 0.5f * unit;
	strokes(who->view[view], cx, cy, h, flip, px30 >= 19.0f, part);
	/* and what is behind it is hidden */
	if (n_box + 2 > BOXES) return;
	const float half = view == SMK_SIDE ? 15.0f : 13.0f;
	box[n_box].x0 = cx - half * unit; box[n_box].x1 = cx + half * unit;
	box[n_box].y0 = cy; box[n_box++].y1 = cy + 13.0f * unit;
	box[n_box].x0 = cx - h * (float)who->half; box[n_box].x1 = cx + h * (float)who->half;
	box[n_box].y0 = cy + 13.0f * unit; box[n_box++].y1 = cy + h * (float)who->top;
}

/* A thrown or dropped item: 16 of the game's pixels large, upright; a kind not known: a ring */
static void thrown(const struct smk_view *w, const struct smk_kart *k)
{
	const struct cam m = to_cam(w, k->x, k->y, k->z), foot = to_cam(w, k->x, k->y, 0.0f);
	if (m.d < NEAR || foot.d < NEAR) return;
	const float unit = w->les * SX / m.d, x = unit * m.h, y = Y0 - unit * m.v + 8.0f * unit, px16 = 16.0f * w->les / m.d;
	const int what = k->driver - SMK_THROWN;
	if (px16 < 4.0f || what >= SMK_ITEMS) ellipse(x, y, 5.0f * unit + 0.004f, 5.0f * unit + 0.004f, 0xFF, SMK_OTHERS);
	else strokes(smk_items[what], x, y, 0.62f * unit, 1.0f, px16 > 9.0f, SMK_OTHERS);
	if (n_box < BOXES && px16 >= 4.0f) {
		box[n_box].x0 = x - 6.0f * unit; box[n_box].x1 = x + 6.0f * unit;
		box[n_box].y0 = y - 6.0f * unit; box[n_box++].y1 = y + 6.0f * unit;
	}
	if (k->z > 2.0f) flat(w, k->x, k->y, 0.0f, 1.5f, 0xFF, SMK_BACK);   /* in the air: where it is on the road */
}

/* ---- For the menus (smkmenus.c): shapes by hand, and the karts anywhere */
void smk_begin(struct smk_shape *o, int max, float x, float y)
{
	out = o;
	n_out = 0;
	max_out = max;
	X_MAX = x;
	Y_HIGH = y;
	Y_LOW = -y;
	SX = 1.3f / 128.0f;                       /* the game's 256 pixels over the whole width */
	n_box = n_cover = 0;
}

int smk_end(void) { return n_out; }

void smk_line(float x1, float y1, float x2, float y2, int part) { line(x1, y1, x2, y2, part); }
void smk_ellipse(float cx, float cy, float rx, float ry, uint8_t mask, int part) { ellipse(cx, cy, rx, ry, mask, part); }
void smk_strokes(const int8_t *q, float cx, float cy, float h, float flip, int part) { strokes(q, cx, cy, h, flip, true, part); }

void smk_hide(float x0, float x1, float y0, float y1)
{
	if (n_box == BOXES) return;
	box[n_box].x0 = x0; box[n_box].x1 = x1;
	box[n_box].y0 = y0; box[n_box++].y1 = y1;
}

void smk_cover(float x0, float x1, float y0, float y1)
{
	if (n_cover == n_box) smk_hide(x0, x1, y0, y1);
	n_cover = n_box;
}

void smk_kart_at(float x, float y, float unit, float turn, int driver, int part)
{
	static struct smk_shape own[96];
	struct smk_shape *const o = out;
	const int n = n_out, max = max_out, boxes = n_box;
	const float xm = X_MAX, yl = Y_LOW, yh = Y_HIGH;
	/* a camera a little above, the kart in its middle */
	struct smk_view w;
	smk_look(&w, (const int16_t[7]){0, 0, 0, 400, 0, 0, 0x3680});
	w.les = 400.0f * unit / SX;
	Y0 = 0.0f;
	out = own; n_out = 0; max_out = 96;
	X_MAX = Y_HIGH = 9.0f; Y_LOW = -9.0f;
	first_box = n_box;   /* the picture's boxes are elsewhere */
	kart(&w, &(struct smk_kart){0.0f, 0.0f, 0.0f, turn, (uint8_t)driver, false});
	const int k = n_out, b = n_box;
	first_box = 0;
	n_box = boxes;
	out = o; n_out = n; max_out = max;
	X_MAX = xm; Y_LOW = yl; Y_HIGH = yh;
	for (int i = 0; i < k; i++) {
		const float *v = own[i].v;
		if (own[i].kind == SMK_LINE) line(x + v[0], y + v[1], x + v[2], y + v[3], part);
		else ellipse(x + v[0], y + v[1], v[2], v[3], own[i].mask, part);
	}
	for (int i = boxes; i < b; i++) smk_hide(x + box[i].x0, x + box[i].x1, y + box[i].y0, y + box[i].y1);
}

static const uint8_t *live_map, *live_surf;
void smk_live(const uint8_t *m, const uint8_t *surface) { live_map = m; live_surf = surface; }
/* Taken since the track was traced? By what the tile under it is now */
static bool taken(int kind, float x, float y)
{
	if (!live_map) return false;
	const uint8_t s = live_surf[live_map[N * ((int)y >> 3) + ((int)x >> 3)]];
	return s != (kind == SMK_COIN ? GOLD : ITEM);
}

int SMK_RAM smk_draw(const struct smk_track *t, const struct smk_view *w, const struct smk_kart *karts, int n,
             const struct smk_status *status, bool wide, struct smk_shape *o, int max)
{
	out = o;
	n_out = 0;
	max_out = max;
	X_MAX = 1.3f;
	Y_HIGH = wide ? 1.04f : 1.3f;
	Y_LOW = -Y_HIGH;
	SX = 1.3f / 128.0f;                       /* the game's 256 pixels over the whole width */
	Y0 = wide ? -0.45f : -0.4f;
	n_box = n_cover;
	/* The karts and pipes from the nearest on: each hides what comes after it. What stands more than 14 of the
	 * game's pixels below the player is left out: it would cover the player; in the game the picture's edge cuts it */
	unsigned left = (1u << n) - 1;
	for (int h = 0; h < n; h++) for (int k = 0; karts[h].hero && k < n; k++)
		{
			const struct cam a = to_cam(w, karts[k].x, karts[k].y, 0.0f), b = to_cam(w, karts[h].x, karts[h].y, 0.0f);
			if (a.d < NEAR || w->les * (a.v / a.d - b.v / b.d) > 14.0f) left &= ~(1u << k);
		}
	while (left) {
		int near = -1;
		float d = 0.0f;
		for (int k = 0; k < n; k++) {
			const float e = to_cam(w, karts[k].x, karts[k].y, 0.0f).d;
			if (left >> k & 1 && (near < 0 || e < d)) { near = k; d = e; }
		}
		left &= ~(1u << near);
		if (karts[near].driver == SMK_PIPE) pipe(w, &karts[near]);
		else if (karts[near].driver >= SMK_THROWN) thrown(w, &karts[near]);
		else kart(w, &karts[near]);
	}

	/* The road first: if there is too much, walls and marks are left out, but not the map and what is beside it */
	if (max > 650) max_out = 650;
	for (int kind = SMK_ROAD; kind <= SMK_PAINT; kind++) for (int i = 0; i < t->n; i++) {
		if (t->line[i].kind != kind) continue;
		const float *x = t->x + t->line[i].from, *y = t->y + t->line[i].from;
		struct cam a = to_cam(w, x[0], y[0], 0.0f);
		if (a.d < NEAR && kind >= SMK_PANEL && kind <= SMK_GLYPH) continue;
		if (a.d < NEAR && kind == SMK_PAINT) continue;
		int part = kind <= SMK_GLYPH ? SMK_FIELD : SMK_BACK;
		if ((kind == SMK_COIN || kind == SMK_PANEL || kind == SMK_GLYPH) && taken(kind, x[0], y[0])) continue;
		if (kind == SMK_COIN) {   /* flat on the road */
			if (a.d >= NEAR && 12.0f * w->les * SX / a.d >= 0.005f) flat(w, x[0], y[0], 0.0f, 3.0f, 0xFF, SMK_FIELD);
			continue;
		}
		if (kind == SMK_PANEL || kind == SMK_GLYPH) {   /* the frame from far away, the sign only near */
			const float u = 4.0f * w->les * SX / a.d;
			if (a.d < NEAR || u * 15.0f < (kind == SMK_PANEL ? 0.03f : 0.3f)) continue;
			if (u * 15.0f < 0.16f) part = SMK_BACK;
		}
		for (int j = 1; j < t->line[i].n; j++) {
			const struct cam b = to_cam(w, x[j], y[j], 0.0f);
			if (kind == SMK_PAINT) {   /* too small to see: left out */
				if (a.d < NEAR || b.d < NEAR) break;
				const float ka = w->les * SX / a.d, kb = w->les * SX / b.d;
				if (fabsf(ka * a.h - kb * b.h) + fabsf(ka * a.v - kb * b.v) < 0.03f) break;
			}
			if ((kind == SMK_ROAD || kind == SMK_WALL) && j < t->line[i].n - 1 && a.d >= NEAR && b.d >= NEAR) {   /* far away: not each point */
				const float ka = w->les * SX / a.d, kb = w->les * SX / b.d;
				if (fabsf(ka * a.h - kb * b.h) + fabsf(ka * a.v - kb * b.v) < 0.03f) continue;
			}
			seg3(w, a, b, part);
			a = b;
		}
	}
	n_box = n_cover;
	max_out = max;
	/* The horizon, and above it the map with the karts' places, north up */
	const float hz = Y0 + w->les * SX * (w->nz / -w->vz);
	line(-X_MAX, hz, X_MAX, hz, SMK_BACK);
	const float ms = 0.62f / 1024.0f, mx = -0.31f, my = hz + 0.03f + 0.62f;
	if (t->by_hand) for (int i = 1; i < (int)(sizeof KOOPA_2 / sizeof *KOOPA_2); i++) {
		const int16_t *const a = KOOPA_2[i - 1], *const b = KOOPA_2[i];
		if (a[0] >= 0 && b[0] >= 0) line(mx + ms * (float)a[0], my - ms * (float)a[1], mx + ms * (float)b[0], my - ms * (float)b[1], SMK_BACK);
	}
	else for (int i = 0; i < t->n; i++) {
		const int from = t->line[i].from;
#define ON_IT(p) (t->small[(p) >> 3] >> ((p) & 7) & 1)
		if (!ON_IT(from)) continue;
		for (int j = from + 1, k = from; j < from + t->line[i].n; j++) {
			if (!ON_IT(j)) continue;
			line(mx + ms * t->x[k], my - ms * t->y[k], mx + ms * t->x[j], my - ms * t->y[j], SMK_BACK);
			k = j;
		}
#undef ON_IT
	}
	for (int k = 0; k < n && n_out < max_out; k++) {
		if (karts[k].driver >= SMK_THROWN) continue;
		const float r = karts[k].hero ? 0.022f : 0.01f;
		out[n_out++] = (struct smk_shape){SMK_ELLIPSE, 0xFF, karts[k].hero ? SMK_HERO : SMK_OTHERS, {mx + ms * karts[k].x, my - ms * karts[k].y, r, r}};
	}
	if (status) {   /* beside the map: the place and below it the lap of five; the item in its box */
		const float x = wide ? 0.92f : 0.80f, y = hz + (wide ? 0.40f : 0.26f), b = 0.19f;   /* (the round screen's edge) */
		strokes(smk_digits[status->place], -x, hz + (wide ? 0.29f : 0.24f), 0.015f, 1.0f, true, SMK_OTHERS);
		strokes(smk_digits[status->lap], -x - 0.09f, hz + 0.07f, 0.006f, 1.0f, true, SMK_FIELD);
		line(-x - 0.03f, hz + 0.06f, -x + 0.03f, hz + 0.20f, SMK_BACK);
		strokes(smk_digits[5], -x + 0.09f, hz + 0.07f, 0.006f, 1.0f, true, SMK_BACK);
		for (int k = -1; k <= 1; k += 2) {
			line(x - b, y + (float)k * b, x + b, y + (float)k * b, SMK_BACK);
			line(x + (float)k * b, y - b, x + (float)k * b, y + b, SMK_BACK);
		}
		if (status->item >= 0) strokes(smk_items[status->item], x, y, 0.0105f, 1.0f, true, SMK_FIELD);
	}
	n_cover = 0;
	return n_out;
}
