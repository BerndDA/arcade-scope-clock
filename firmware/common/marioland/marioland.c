/*
 * Super Mario Land as strokes, see marioland.h.
 *
 * The rules hold for all four worlds, though each has its own tiles: from $60 on a tile is solid (the game's own
 * test), so the masses get their outline, whatever they are made of; below that is what one walks in front of, line
 * art, whose dark pixels are followed as strokes, once per tile; the letters come in the clock's font. The hero and
 * the first world's walkers are drawings of our own, posed by the game's tile numbers; other sprites are traced.
 */
#include "marioland.h"

#include <math.h>
#include <string.h>

/* The whole playfield without the status bar: the ground low, so all of it is as large as the round screen takes */
#define SCALE 0.015f                 /* picture units a pixel */
#define MID_X 80.0f
#define MID_Y 88.0f
/* On a scope: 160 x 128 pixels are its 10 x 8 cm, so the playfield fills the screen, its corners too */
#define SCOPE_GAIN (2.0f * SCOPE_SCREEN_X / (160.0f * SCALE))
#define SCOPE_MID_Y 80.0f            /* rows 2 to 17 */
#define SCOPE_TITLE 0.8f             /* the title's gain: it is laid out for the round screen */

/* The game's own notes, at $FF00 on */
#define SCROLL_X 0xA4                /* for the next frame */
#define STATE 0xB3
#define STATE_TITLE 0x0F
#define WORLD 0xB4                   /* and level: $11 to $43 */
#define SCY 0x42
#define LCDC 0x40

#define ART 0x60                     /* tiles below: not solid */
#define SEGS 8
enum { ANY, UPRIGHT, LEVEL, RISES, FALLS };   /* the last four go through the whole tile: joined from tile to tile */
struct art {
	uint32_t key;
	bool full;                       /* no line art but a surface (a column, water): it gets an outline */
	uint8_t n;
	struct seg { uint8_t kind, x1, y1, x2, y2; } s[SEGS];   /* half pixels */
};
static struct mem {
	struct art art[ART];
	uint8_t map[18][24];             /* the tiles on the screen, a column more on each side */
} *m;
static struct gameboy_view gb;
static uint8_t scroll;
static uint32_t frame;
static const uint8_t *map;           /* the game's 32 x 32 tiles, a ring */
static float left;                   /* the first column's place */
static struct scope_dl *dl;
static float mid_y;                  /* the pixel row in the screen's middle */

bool marioland_is(const uint8_t *rom, uint32_t size) { return size >= 0x10000 && !memcmp(rom + 0x134, "SUPER MARIOLAND", 15); }
size_t marioland_size(void) { return sizeof *m; }

void marioland_start(void *mem)
{
	m = mem;
	memset(m, 0, sizeof *m);
	scroll = 0;
	frame = 0;
}

void marioland_before(void)
{
	gb = gameboy_look();
	scroll = gb.high[SCROLL_X];
	frame++;
}

/* ---------------------------------------------------------------- strokes, in the Game Boy's pixels */

static float px(float x) { return (x - MID_X) * SCALE; }
static float py(float y) { return (mid_y - y) * SCALE; }
static void stroke(float x1, float y1, float x2, float y2) { scope_line(dl, px(x1), py(y1), px(x2), py(y2)); }
static void arc(float x, float y, float rx, float ry, uint8_t mask) { scope_ellipse(dl, px(x), py(y), rx * SCALE, ry * SCALE, mask); }
#define TOP 0x0F
#define BOTTOM 0xF0

/* What one walks in front of is dim: short strokes only on some passes */
static void near(float bright) { dl->bright = bright; dl->thin = 0; }
static void far(void) { dl->bright = 0.8f; dl->thin = 3; }

/* ---------------------------------------------------------------- a tile of line art */

static bool full(const uint8_t *row, int kind, int at)
{
	for (int i = 0; i < 8; i++) {
		const int x = kind == UPRIGHT ? at : kind == RISES ? 7 - i : i, y = kind == LEVEL ? at : i;
		if (!(row[y] >> x & 1)) return false;
	}
	return true;
}

static void put(struct art *a, int kind, int x1, int y1, int x2, int y2)
{
	if (a->n < SEGS) a->s[a->n++] = (struct seg){(uint8_t)kind, (uint8_t)x1, (uint8_t)y1, (uint8_t)x2, (uint8_t)y2};
}

struct dot { int8_t x, y; };

static void simplify(struct art *a, const struct dot *p, int i, int j)
{
	const float dx = (float)(p[j].x - p[i].x), dy = (float)(p[j].y - p[i].y), l = hypotf(dx, dy);
	float most = 0.0f;
	int k = i;

	for (int n = i + 1; n < j; n++) {
		const float ex = (float)(p[n].x - p[i].x), ey = (float)(p[n].y - p[i].y);
		const float d = l > 0.0f ? fabsf(dx * ey - ex * dy) / l : hypotf(ex, ey);
		if (d > most) { most = d; k = n; }
	}
	if (most > 0.8f) {
		simplify(a, p, i, k);
		simplify(a, p, k, j);
	} else put(a, ANY, 2 * p[i].x + 1, 2 * p[i].y + 1, 2 * p[j].x + 1, 2 * p[j].y + 1);
}

static const struct dot way[8] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
static bool dark(const uint8_t *row, int x, int y) { return x >= 0 && y >= 0 && x < 8 && y < 8 && (row[y] >> x & 1); }

/* The dark pixels as strokes: first the lines right through the tile, then what is left followed from its ends */
static void trace(struct art *a, const uint8_t *t)
{
	uint8_t row[8];
	int n = 0, light = 0;

	a->n = 0;
	for (int i = 0; i < 64; i++) light += !((t[i / 8 * 2] | t[i / 8 * 2 + 1]) >> (i % 8) & 1);
	a->full = light <= 12 && light > 0;   /* (all of one shade: the sky's band) */
	if (light <= 12) return;
	for (int shade = 2; shade > 0 && !n; shade--)   /* the two dark shades; a tile without them: the light one */
		for (int y = 0; y < 8; y++) {
			const uint8_t v = shade == 2 ? t[2 * y + 1] : t[2 * y];
			row[y] = 0;
			for (int x = 0; x < 8; x++) if (v >> (7 - x) & 1) { row[y] |= (uint8_t)(1u << x); n++; }
		}
	int lines = 0;
	for (int y = 0; y < 8; y++) lines += row[y] == 0xFF;
	if (n > 40 || lines > 2) return;     /* (the sky's stripes) */
	uint8_t rest[8];
	memcpy(rest, row, 8);
	for (int kind = UPRIGHT; kind <= FALLS; kind++)
		for (int i = 0; i < (kind <= LEVEL ? 8 : 1); i++) {
			if (!full(row, kind, i)) continue;
			for (int k = 0; k < 8; k++) {
				const int x = kind == UPRIGHT ? i : kind == RISES ? 7 - k : k, y = kind == LEVEL ? i : k;
				rest[y] &= (uint8_t)~(1u << x);
			}
			if (kind == UPRIGHT) put(a, kind, 2 * i + 1, 0, 2 * i + 1, 16);
			else if (kind == LEVEL) put(a, kind, 0, 2 * i + 1, 16, 2 * i + 1);
			else if (kind == RISES) put(a, kind, 0, 16, 16, 0);
			else put(a, kind, 0, 0, 16, 16);
		}
	for (int loops = 0; loops < 2; loops++)
		for (int i = 0; i < 64; i++) {
			struct dot p[64];
			int x = i % 8, y = i / 8, ends = 0, d = -1;

			if (!dark(rest, x, y)) continue;
			for (int k = 0; k < 8; k++) ends += dark(rest, x + way[k].x, y + way[k].y);
			if (!loops && ends > 1) continue;   /* (then the closed ones) */
			for (n = 0;;) {
				p[n++] = (struct dot){(int8_t)x, (int8_t)y};
				rest[y] &= (uint8_t)~(1u << x);
				int best = -1, score = -9;
				for (int k = 0; k < 8; k++) {
					if (!dark(rest, x + way[k].x, y + way[k].y)) continue;
					const int s = d < 0 ? 0 : 2 * (way[k].x * way[d].x + way[k].y * way[d].y) + (k < 4);
					if (s > score) { score = s; best = k; }
				}
				if (best < 0) break;
				d = best;
				x += way[d].x;
				y += way[d].y;
			}
			if (n == 1) put(a, ANY, 2 * p[0].x, 2 * p[0].y + 1, 2 * p[0].x + 2, 2 * p[0].y + 1);
			else simplify(a, p, 0, n - 1);
		}
}

static const uint8_t *bg_tile(uint8_t t) { return gb.vram + (gb.high[LCDC] & 0x10 ? 16 * t : 0x1000 + 16 * (int8_t)t); }

static const struct art *art(uint8_t t)
{
	struct art *a = &m->art[t];
	const uint8_t *d = bg_tile(t);
	uint32_t key = 2166136261u;

	for (int i = 0; i < 16; i++) key = (key ^ d[i]) * 16777619u;
	if (a->key != key) {
		a->key = key;
		trace(a, d);
	}
	return a;
}

/* ---------------------------------------------------------------- the playfield */

#define COLS 22                      /* the columns drawn: 1 to 22 of the map's 24 */
#define COIN 0xF4
#define BLOCK_ASKS 0x81
#define BLOCK_BRICK 0x82
#define PIPE_RIM 0x70

static uint8_t at(int c, int r) { return m->map[r < 0 ? 0 : r > 17 ? 17 : r][c < 0 ? 0 : c > 23 ? 23 : c]; }
static float col(int c) { return left + 8.0f * (float)c; }

static uint8_t ring(int c, int r) { return map[32 * ((r + gb.high[SCY] / 8) & 31) + ((c - 1 + scroll / 8) & 31)]; }

static bool blank(uint8_t t)
{
	const uint8_t *d = bg_tile(t);
	for (int i = 0; i < 16; i++) if (d[i]) return false;
	return true;
}

static bool solid(uint8_t t) { return t >= ART && t != COIN; }
static bool block(uint8_t t) { return t == 0x63 || t == 0x7F || (t >= 0x80 && t <= 0x82); }

static char letter(uint8_t t) { return t < 10 ? (char)('0' + t) : t < 36 ? (char)('A' + t - 10) : t == 0x29 ? '-' : 0; }

/* ---- clouds: each world has its own tiles for them. from .. to: all of a cloud's; first, last: the ends of the row
 * that tells its width, the up-th from its top */
static const struct cloud { uint8_t from, to, first, last, up, rows; } clouds[4] = {
	{0x41, 0x47, 0x44, 0x47, 1, 2}, {0x31, 0x37, 0x34, 0x37, 1, 2}, {0x46, 0x48, 0x46, 0x48, 0, 1}, {0x52, 0x59, 0x52, 0x55, 0, 2},
};

static const struct cloud *clouds_here(void)
{
	switch (gb.high[WORLD]) {
	case 0x11: case 0x12: return &clouds[0];
	case 0x31: case 0x33: return &clouds[1];
	case 0x42: return &clouds[2];
	case 0x43: return &clouds[3];
	default: return NULL;
	}
}

/* As GIANA SISTERS' clouds: three puffs and a flat belly; a small one has two. w: columns */
static void cloud(float x, float y, int w, float h)
{
	if (w <= 2) {
		arc(x + 5.0f, y + 9.5f * h, 4.5f, 4.5f * h, 0xC3);
		arc(x + 10.5f, y + 7.5f * h, 5.0f, 6.0f * h, 0x3F);
		arc(x + 8.0f, y + 11.5f * h, 6.0f, 2.5f * h, 0x60);
		return;
	}
	const float s = (float)w / 4.0f;
	arc(x + 7.0f * s, y + 10.0f * h, 6.5f * s, 5.0f * h, 0xC3);
	arc(x + 15.0f * s, y + 7.0f * h, 7.5f * s, 6.5f * h, 0x07);
	arc(x + 24.0f * s, y + 9.0f * h, 7.0f * s, 5.5f * h, 0x3E);
	arc(x + 15.0f * s, y + 12.0f * h, 10.0f * s, 3.0f * h, 0x60);
}

static void sky(void)
{
	const struct cloud *k = clouds_here();

	if (!k) return;
	near(1.6f);                          /* as bright as the mountains */
	for (int r = 2; r < 18; r++)
		for (int c = -4; c < COLS; c++) {
			int w = 1;
			if (c == -4) {       /* here the ring already has what comes next; the widest one still shows its end */
				const uint8_t t = ring(-3, r);
				if (!k->up || ring(1, r) != k->last || t < k->from || t > k->to || t == k->first) continue;
				w = 6;
			} else if (ring(c, r) != k->first) continue;
			while (w < 6 && ring(c + w - 1, r) != k->last) w++;
			cloud(col(c), 8.0f * (float)(r - k->up), w, (float)k->rows / 2.0f);
		}
}

static bool has(int c, int r, int kind, int x1)
{
	const uint8_t t = at(c, r);
	if (c < 0 || c > 23 || r < 0 || r > 17 || t >= ART || letter(t)) return false;
	const struct art *a = art(t);
	for (int i = 0; i < a->n; i++) if (a->s[i].kind == kind && (kind != UPRIGHT || a->s[i].x1 == x1) && (kind != LEVEL || a->s[i].y1 == x1)) return true;
	return false;
}

static void scenery(int c, int r, uint8_t t)
{
	static const struct dot next[5] = {{0, 0}, {0, 1}, {1, 0}, {1, -1}, {1, 1}};
	const struct art *a = art(t);

	for (int i = 0; i < a->n; i++) {
		const struct seg *s = &a->s[i];
		const float x = col(c), y = 8.0f * (float)r;
		int n = 0;

		if (s->kind != ANY) {        /* from its first tile right to its last */
			const int dx = next[s->kind].x, dy = next[s->kind].y, id = s->kind == UPRIGHT ? s->x1 : s->y1;
			if (has(c - dx, r - dy, s->kind, id)) continue;
			while (has(c + (n + 1) * dx, r + (n + 1) * dy, s->kind, id)) n++;
			stroke(x + (float)s->x1 / 2.0f, y + (float)s->y1 / 2.0f, x + (float)s->x2 / 2.0f + 8.0f * (float)(n * dx), y + (float)s->y2 / 2.0f + 8.0f * (float)(n * dy));
		} else stroke(x + (float)s->x1 / 2.0f, y + (float)s->y1 / 2.0f, x + (float)s->x2 / 2.0f, y + (float)s->y2 / 2.0f);
	}
}

enum edge { NONE, SKIN, JOINT, SOFT };     /* between two tiles: a mass's outline; two blocks' joint */
static enum edge between(uint8_t a, uint8_t b)
{
	const bool sa = solid(a) && !blank(a), sb = solid(b) && !blank(b);
	return sa != sb ? SKIN : sa && (block(a) || block(b)) ? JOINT : NONE;
}

static bool open(int c, int r) { return !solid(at(c, r)); }
static bool surface(int c, int r) { const uint8_t t = at(c, r); return t < ART && !letter(t) && art(t)->full; }

/* Between the tiles c, r and the one before (dx or dy 1). In a thick wall the blocks' joints would be a grid: only
 * where they come to its surface. SOFT: a surface that is no obstacle */
static enum edge edge(int c, int r, int dx, int dy)
{
	const enum edge e = between(at(c - dx, r - dy), at(c, r));

	if (e == JOINT && !open(c + dy, r + dx) && !open(c - dy, r - dx) && !open(c + dy - dx, r + dx - dy) && !open(c - dy - dx, r - dx - dy)) return NONE;
	if (e == NONE && surface(c, r) != surface(c - dx, r - dy) && !solid(at(c, r)) && !solid(at(c - dx, r - dy))) return SOFT;
	return e;
}

static void masses(void)
{
	for (int pass = SKIN; pass <= SOFT; pass++) {
		if (pass == SKIN) near(2.0f);
		else far();
		for (int r = 3; r < 18; r++)
			for (int c = 0; c < COLS + 2; c++) {
				int e = c;
				while (e < COLS + 2 && (int)edge(e, r, 0, 1) == pass) e++;
				if (e > c) stroke(col(c), 8.0f * (float)r, col(e), 8.0f * (float)r);
				c = e;
			}
		for (int c = 1; c < COLS + 2; c++)
			for (int r = 2; r < 18; r++) {
				int e = r;
				while (e < 18 && (int)edge(c, e, 1, 0) == pass) e++;
				if (e > r) stroke(col(c), 8.0f * (float)r, col(c), 8.0f * (float)e);
				r = e;
			}
	}
}

static void write(char c, float x, float y, float size)
{
	const char s[2] = {c, 0};
	scope_text(dl, s, px(x), py(y), size * SCALE);
}

static void playfield(int from)
{
	const struct cloud *k = clouds_here();

	for (int r = from; r < 18; r++)
		for (int c = 0; c < COLS + 2; c++) {
			const uint8_t t = at(c, r);
			const float x = col(c), y = 8.0f * (float)r;

			if (t < ART) {
				if (letter(t)) {
					near(1.0f);
					write(letter(t), x + 4.0f, y + 4.0f, 6.0f);
				} else if (!k || t < k->from || t > k->to) {
					far();
					scenery(c, r, t);
				}
			} else if (t == COIN) {      /* it turns */
				near(1.5f);
				arc(x + 4.0f, y + 4.0f, 0.8f + 2.2f * fabsf(sinf((float)(frame % 126) * (SCOPE_TAU / 126.0f) + 0.4f * (float)c)), 3.4f, 0xFF);
			} else if (t == BLOCK_ASKS) {
				near(1.0f);
				write('?', x + 4.0f, y + 4.0f, 5.0f);
			} else if (t == BLOCK_BRICK) {
				far();
				stroke(x + 2.5f, y + 2.5f, x + 5.5f, y + 2.5f);
				stroke(x + 2.5f, y + 2.5f, x + 2.5f, y + 5.5f);
			} else if (t == PIPE_RIM) {
				near(1.5f);
				stroke(x, y + 7.0f, x + 16.0f, y + 7.0f);
			}
		}
}

/* ---------------------------------------------------------------- the figures */

static float hx, hy, hf, hs;         /* the hero: the middle between his feet, facing (1: right), size */
static void limb(float x1, float y1, float x2, float y2) { stroke(hx + x1 * hf * hs, hy + y1 * hs, hx + x2 * hf * hs, hy + y2 * hs); }
static void bow(float x, float y, float rx, float ry, uint8_t mask) { arc(hx + x * hf * hs, hy + y * hs, rx * hs, ry * hs, mask); }

enum { STANDS, WALKS, WALKS_2, WALKS_3, JUMPS, TURNS, DUCKS, DIES };
enum { POCKET, DUMPLING, CLOUD_COURIER, LAMP_TINKER };
#ifndef MARIOLAND_STYLE
#define MARIOLAND_STYLE CLOUD_COURIER
#endif
_Static_assert(MARIOLAND_STYLE >= POCKET && MARIOLAND_STYLE <= LAMP_TINKER, "unknown plumber style");

/* A plumber of our own, about 13 pixels high: few strokes, as he is only 6 mm on the tube. Up is negative */
static void hero(int pose)
{
	const float low = pose == DUCKS ? 3.6f : 0.0f;

	if (MARIOLAND_STYLE == DUMPLING) {                              /* a cap in three puffs */
		bow(-4.1f, -9.0f + low, 1.7f, 2.6f, TOP);
		bow(-1.3f, -11.0f + low, 2.4f, 2.7f, TOP);
		bow(1.5f, -9.5f + low, 2.7f, 3.0f, TOP);
	} else if (MARIOLAND_STYLE == CLOUD_COURIER) {
		bow(-1.0f, -9.0f + low, 4.8f, 3.2f, TOP);
		limb(-5.8f, -9.0f + low, 5.5f, -10.3f + low);
		bow(-3.1f, -8.6f + low, 1.2f, 2.0f, BOTTOM);              /* ear flap */
	} else {
		bow(-1.0f, -9.0f + low, 4.8f, 3.9f, TOP);
		if (MARIOLAND_STYLE == LAMP_TINKER) {
			limb(-5.2f, -10.0f + low, 1.6f, -10.7f + low);
			bow(3.0f, -11.0f + low, 1.5f, 1.5f, 0xFF);
		}
	}
	limb(-5.8f, -9.0f + low, -3.8f, -8.1f + low);
	if (pose != DIES) {
		if (MARIOLAND_STYLE == CLOUD_COURIER) limb(5.5f, -10.3f + low, 3.5f, -9.0f + low);
		else limb(1.2f, -9.1f + low, 5.5f, -8.8f + low);
		bow(4.6f, -6.9f + low, 1.5f, 1.3f, 0xFF);
		limb(1.3f, -8.0f + low, 1.3f, -6.7f + low);
		if (MARIOLAND_STYLE == DUMPLING || MARIOLAND_STYLE == LAMP_TINKER)
			bow(3.1f, -5.9f + low, MARIOLAND_STYLE == DUMPLING ? 1.3f : 2.0f, 1.0f, BOTTOM);
	}
	else limb(3.8f, -9.0f + low, 4.2f, -8.2f + low);
	bow(0.2f, -8.2f + low, 4.0f, 3.7f, BOTTOM);                   /* the cheek */
	if (MARIOLAND_STYLE == CLOUD_COURIER) {
		const float tip = (pose == JUMPS || pose == WALKS) ? -8.0f : -6.3f;
		limb(-2.6f, -5.2f + low, -7.0f, tip + low);
		limb(-7.0f, tip + low, -5.4f, -4.8f + low);
		limb(-5.4f, -4.8f + low, -3.0f, -4.3f + low);
	}
	if (pose == DUCKS) {
		bow(-2.6f, -1.0f, 2.0f, 1.0f, 0xFF);
		bow(2.7f, -1.0f, 2.1f, 1.0f, 0xFF);
		return;
	}
	if (pose == DIES) {
		limb(-3.0f, -4.6f, -6.2f, -8.4f); limb(3.0f, -4.6f, 6.2f, -8.4f);
		limb(-1.6f, -4.4f, -3.8f, 0.0f); limb(1.6f, -4.4f, 3.8f, 0.0f);
		return;
	}
	limb(-2.0f, -4.6f, -2.6f, -2.4f);                             /* the body */
	limb(2.0f, -4.6f, 2.4f, -2.4f);
	if (MARIOLAND_STYLE == CLOUD_COURIER) {
		const float bag = pose == JUMPS ? -4.3f : -3.3f;
		limb(1.6f, -4.7f, -3.0f, bag + 0.5f);
		bow(-4.2f, bag, 1.8f, 1.3f, 0xFF);
	} else if (MARIOLAND_STYLE == LAMP_TINKER) {
		bow(-3.6f, -4.2f, 1.5f, 2.1f, 0xFF);
	} else if (MARIOLAND_STYLE == DUMPLING) {
		bow(0.1f, -3.8f, 2.2f, 1.2f, BOTTOM);                     /* the bib */
	}
	switch (pose) {
	case JUMPS:
		limb(2.2f, -4.2f, 6.0f, -10.6f);                          /* a fist up */
		limb(2.4f, -2.4f, 4.4f, -2.1f); bow(5.7f, -1.4f, 1.9f, 1.1f, 0xFF);
		limb(-2.6f, -2.4f, -4.2f, -1.3f); bow(-5.4f, -2.4f, 1.6f, 1.4f, 0xFF);
		break;
	case TURNS:
		limb(-2.2f, -4.2f, -5.4f, -5.2f);
		limb(2.4f, -2.4f, 5.4f, -0.2f); limb(5.4f, -0.2f, 6.8f, -1.8f);
		limb(-2.6f, -2.4f, 0.6f, 0.0f); limb(0.6f, 0.0f, 2.8f, 0.0f);
		break;
	default: {
		static const float front[4] = {2.0f, 4.4f, 0.8f, 3.0f}, back[4] = {-2.0f, -4.6f, 0.0f, -3.4f}, lift[4] = {0.0f, 1.6f, 0.0f, 0.8f};
		const float a = front[pose], b = back[pose], up = lift[pose];

		limb(2.2f, -4.2f, 4.0f + (b + 2.0f) * -0.3f, -2.4f);      /* the arm against the legs */
		limb(2.4f, -2.4f, a, -1.8f); bow(a + 0.8f, -1.0f, 2.1f, 1.0f, 0xFF);
		if (pose != WALKS_2) {
			limb(-2.6f, -2.4f, b, -1.8f - up);
			bow(b + (up ? -0.6f : 0.4f), -1.0f - up, up ? 1.5f : 1.9f, up ? 1.4f : 1.0f, 0xFF);
		}
	}
	}
}

/* His submarine and his plane: his head in it; the propeller turns */
static void craft(bool plane, bool turned)
{
	const float blade = turned ? 2.4f : 0.8f;

	bow(0.6f, -9.4f, 3.4f, 3.4f, TOP);                            /* the cap and its peak, the nose */
	limb(-2.8f, -9.4f, 5.8f, -9.4f);
	bow(4.4f, -7.8f, 1.1f, 1.0f, 0xFF);
	if (plane) {
		bow(0.0f, -6.0f, 6.4f, 5.0f, BOTTOM);
		limb(-6.4f, -6.0f, 6.4f, -6.0f);
		limb(-6.4f, -6.0f, -7.2f, -10.6f);                        /* the tail */
		limb(-2.6f, -3.6f, 2.6f, -3.6f);                          /* the wing */
		limb(8.0f, -4.6f - blade, 8.0f, -4.6f + blade);
	} else {
		bow(0.4f, -7.2f, 6.8f, 7.0f, 0xFF);
		limb(-5.8f, -4.0f, 6.4f, -4.0f);
		limb(-8.0f, -4.0f - blade, -8.0f, -4.0f + blade);
	}
}

/* The mushroom that walks: a hood, two eyes, two feet that take turns. x, y: the middle between them */
static void walker(float x, float y)
{
	const float step = frame / 8 & 1 ? 0.7f : -0.7f;

	arc(x, y - 3.6f, 4.4f, 4.4f, TOP);
	stroke(x - 4.4f, y - 3.6f, x + 4.4f, y - 3.6f);
	stroke(x - 1.4f, y - 6.2f, x - 1.4f, y - 4.8f);
	stroke(x + 1.4f, y - 6.2f, x + 1.4f, y - 4.8f);
	stroke(x - 2.0f, y - 3.6f, x - 1.6f, y - 1.2f);
	stroke(x + 2.0f, y - 3.6f, x + 1.6f, y - 1.2f);
	stroke(x - 3.6f + step, y, x - 0.8f + step, y);
	stroke(x + 0.8f + step, y, x + 3.6f + step, y);
}

static void flat(float x, float y)
{
	arc(x, y - 0.4f, 4.6f, 2.4f, TOP);
	stroke(x - 4.6f, y - 0.4f, x + 4.6f, y - 0.4f);
}

/* The first world's fly, from the front: it sits, wings up, and leaps, wings out */
static void fly(bool leaps)
{
	const float w = leaps ? -11.0f : -13.0f;

	bow(-5.2f, w, 2.6f, leaps ? 1.8f : 2.8f, 0xFF);
	bow(5.2f, w, 2.6f, leaps ? 1.8f : 2.8f, 0xFF);
	bow(0.0f, -7.0f, 3.2f, 3.4f, 0xFF);
	limb(-1.2f, -8.4f, -1.2f, -7.0f);
	limb(1.2f, -8.4f, 1.2f, -7.0f);
	for (float d = -1.0f; d < 2.0f; d += 2.0f) {
		limb(3.0f * d, -6.0f, 6.6f * d, leaps ? -4.0f : -5.4f);
		limb(2.0f * d, -4.4f, leaps ? 3.4f * d : 6.0f * d, 0.0f);
	}
}

/* And its bee, from the side, a spear under it */
static void bee(bool beats)
{
	bow(4.4f, -10.0f, 3.4f, 3.4f, 0xFF);
	limb(5.6f, -11.0f, 5.6f, -9.4f);
	bow(-3.0f, -6.6f, 4.0f, 2.8f, 0xFF);
	limb(-2.6f, -9.2f, -2.6f, -4.0f);
	bow(-4.0f, beats ? -11.0f : -12.6f, 2.0f, beats ? 1.8f : 3.2f, 0xFF);
	limb(-7.0f, -1.6f, 7.6f, -1.6f);
	limb(7.6f, -1.6f, 5.2f, -3.2f);
}

#define WALKER 0x90                  /* the same in all worlds */
#define FLAT 0x91
#define FLY 0xA0                     /* two by two: A0 A1 over B0 B1, and + 2 as it leaps; the first world's only */
#define BEE 0xC0

struct sprite { int16_t x, y; uint8_t t, flags; bool done; };

/* Sprites that touch are one figure, up to the tracer's 24 x 21 pixels */
static void figure(struct sprite *s, int n, int first)
{
	static int8_t p[SCOPE_SPRITE_H][SCOPE_SPRITE_W];
	int x0 = s[first].x, y0 = s[first].y, x1 = x0 + 8, y1 = y0 + 8;
	uint64_t in = 1ull << first;

	for (bool more = true; more;) {
		more = false;
		for (int i = 0; i < n; i++) {
			if (s[i].done || in >> i & 1 || s[i].x > x1 || s[i].x + 8 < x0 || s[i].y > y1 || s[i].y + 8 < y0) continue;
			const int a = s[i].x < x0 ? s[i].x : x0, b = s[i].y < y0 ? s[i].y : y0;
			const int c = s[i].x + 8 > x1 ? s[i].x + 8 : x1, d = s[i].y + 8 > y1 ? s[i].y + 8 : y1;
			if (c - a > SCOPE_SPRITE_W || d - b > SCOPE_SPRITE_H) continue;
			x0 = a; y0 = b; x1 = c; y1 = d;
			in |= 1ull << i;
			more = true;
		}
	}
	memset(p, -1, sizeof p);
	for (int i = n - 1; i >= 0; i--) {   /* the first in the list on top */
		if (!(in >> i & 1)) continue;
		s[i].done = true;
		for (int y = 0; y < 8; y++) {
			const uint8_t *d = gb.vram + 16 * s[i].t + 2 * (s[i].flags & 0x40 ? 7 - y : y);
			for (int x = 0; x < 8; x++) {
				const int b = s[i].flags & 0x20 ? x : 7 - x, v = (d[0] >> b & 1) | (d[1] >> b & 1) << 1;
				if (v) p[s[i].y - y0 + y][s[i].x - x0 + x] = (int8_t)v;
			}
		}
	}
	const struct scope_sprite_shape *shape;
	const int k = scope_sprite_trace_pixels(&p[0][0], &shape);
	scope_sprite_draw(dl, shape, k, px((float)x0), py((float)y0), SCALE, 0.3f);
}

static void figures(void)
{
	struct sprite s[40];
	int n = 0;
	const uint8_t *o = gb.oam;

	/* The hero: always the sprites 3 to 6, two by two */
	const uint8_t *h = o + 12;
	const bool there = h[0] > 8 && h[0] < 160 && h[1] && h[1] < 176;
	const uint8_t top = h[2], legs = h[10];
	bool ours = false;
	if (there && (top < 0x44 && (top == 0x0F || top == 0x40 || legs == top + 0x10 || legs == top + 0x16 || legs == top + 0x14))) {
		const bool big = top >= 0x20;
		const int pose = top == 0x0F ? DIES : top == 0x40 ? DUCKS : (legs & 15) == 0 ? STANDS : (legs & 15) == 2 ? WALKS : (legs & 15) == 4 ? WALKS_2
		               : (legs & 15) == 6 ? WALKS_3 : (legs & 15) == 8 ? JUMPS : TURNS;
		const uint8_t lx = h[1] < h[5] ? h[1] : h[5];
		ours = true;
		hf = h[3] & 0x20 ? -1.0f : 1.0f;
		hs = big ? 1.25f : 1.0f;
		hx = (float)lx;              /* (8 to the left in the list, 8 to the middle) */
		hy = (float)h[0];            /* 16 above in the list, 16 high */
		near(3.0f);
		hero(pose);
	} else if (there && (top == 0x63 || top == 0x70)) {   /* in the levels where he flies or dives */
		ours = true;
		hf = hs = 1.0f;
		hx = (float)h[1];
		hy = (float)h[0];
		near(3.0f);
		craft(top == 0x63, h[14] == 0x67 || legs == 0x74);
	}
	near(2.2f);
	for (int i = 0; i < 40; i++, o += 4) {
		if (ours && i >= 3 && i <= 6) continue;
		if (!o[0] || o[0] >= 160 || !o[1] || o[1] >= 168) continue;
		if (o[2] == WALKER) { walker((float)o[1] - 4.0f, (float)o[0] - 8.0f); continue; }
		if (o[2] == FLAT) { flat((float)o[1] - 4.0f, (float)o[0] - 8.0f); continue; }
		if (gb.high[WORLD] >> 4 == 1) {
			const uint8_t kind = o[2] & 0xEC;   /* (without the row and the pose) */
			if (kind == FLY || kind == BEE) {
				if (o[2] & 0x11) continue;   /* the upper left one stands for the four */
				const bool flip = o[3] & 0x20;
				hx = (float)o[1] - (flip ? 8.0f : 0.0f);
				hy = (float)o[0];
				hf = flip ? 1.0f : -1.0f;    /* they look to the left */
				hs = 1.0f;
				if (kind == FLY) fly(o[2] & 2);
				else bee(o[2] & 2);
				continue;
			}
		}
		s[n++] = (struct sprite){(int16_t)(o[1] - 8), (int16_t)(o[0] - 16), o[2], o[3], false};
	}
	dl->bright = 1.6f;                   /* many short strokes: dimmer, or it is a blob */
	dl->thin = 3;
	for (int i = 0; i < n; i++) if (!s[i].done) figure(s, n, i);
}

/* ---------------------------------------------------------------- the picture */

static void title(void)
{
	near(2.0f);
	scope_text(dl, "SUPER", 0.0f, 0.86f, 0.2f);
	scope_text(dl, "MARIO LAND", 0.0f, 0.53f, 0.2f);
	stroke(4.0f, 82.0f, 156.0f, 82.0f);
	hx = 80.0f; hy = 82.0f; hf = 1.0f; hs = 1.25f;
	near(3.0f);
	hero(STANDS);
	near(2.2f);
	walker(112.0f, 82.0f);
	near(1.0f);
	for (int r = 11; r < 18; r++) for (int c = 1; c <= COLS; c++) if (letter(at(c, r))) write(letter(at(c, r)), col(c) + 4.0f, 8.0f * (float)r + 4.0f, 6.0f);
	near(2.0f);                          /* the pointer: START, CONTINUE */
	for (const uint8_t *o = gb.oam; o < gb.oam + 160; o += 4) if (o[0] > 96 && o[0] < 160 && o[1] && o[1] < 168) arc((float)o[1] - 4.0f, (float)o[0] - 12.0f, 3.0f, 3.0f, 0xFF);
}

void marioland_draw(struct scope_dl *to)
{
	dl = to;
	gb = gameboy_look();
	const bool scope = !(dl->round_r > 0.0f), titled = gb.high[STATE] == STATE_TITLE;
	mid_y = scope && !titled ? SCOPE_MID_Y : MID_Y;
	if (scope) scope_dl_gain(dl, titled ? SCOPE_TITLE : SCOPE_GAIN, titled ? SCOPE_TITLE : SCOPE_GAIN);
	if (!(gb.high[LCDC] & 0x80)) return;   /* its screen is off */
	map = gb.vram + (gb.high[LCDC] & 8 ? 0x1C00 : 0x1800);
	left = -8.0f - (float)(scroll & 7);
	for (int r = 0; r < 18; r++)
		for (int c = 0; c < 24; c++) m->map[r][c] = ring(c, r);
	if (titled) title();
	else {
		masses();
		sky();
		playfield(2);
		figures();
	}
	/* The status bar isn't drawn; but when the time runs out one should know: the last 99, at the bottom */
	const uint8_t *t = map + 32 + 17;
	if (gb.high[STATE] == 0 && (t[0] == 0 || t[0] >= 10) && t[1] < 10 && t[2] < 10 && frame % 60 < 40) {
		const char s[] = {'T', 'I', 'M', 'E', ' ', (char)('0' + t[1]), (char)('0' + t[2]), 0};
		near(1.0f);
		scope_text(dl, s, 0.0f, scope ? -0.84f : -1.0f, 0.09f);   /* (on a scope in the ground: there is nothing below) */
	}
	near(1.0f);
}
