/* Super Mario World as strokes, see smwlines.h */
#include "smwlines.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "smwdraw.h"
#include "smwhero.h"
#include "smwmenus.h"

#define COUNT(a) ((int)(sizeof(a) / sizeof(a)[0]))
#define TAU 6.2831853f

static struct smw_src S;
static unsigned frame;
static unsigned w16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

/* ---- Colours: is one of the 256 as dark as the art's outlines? */
static uint32_t dark[8];
static void colours(void)
{
	memset(dark, 0, sizeof dark);
	for (int i = 0; i < 256; i++) {
		const unsigned c = S.color[i];
		if (2 * (c & 31) + 5 * (c >> 5 & 31) + (c >> 10 & 31) < 40) dark[i >> 5] |= 1u << (i & 31);   /* of 248 */
	}
}

/* A row of a character's eight pixels, bit 0 the leftmost: those that are something, those that are dark */
static uint8_t flip8(uint8_t b)
{
	b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
	b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
	return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
}
static void row8(unsigned at, int pal, int y, bool fx, bool fy, uint8_t *is, uint8_t *black)
{
	const uint16_t *t = S.vram + ((at + (unsigned)(fy ? 7 - y : y)) & 0x7FFF);
	const uint8_t p0 = (uint8_t)t[0], p1 = (uint8_t)(t[0] >> 8);
	const uint16_t hi = S.vram[((unsigned)(t - S.vram) + 8) & 0x7FFF];
	const uint8_t p2 = (uint8_t)hi, p3 = (uint8_t)(hi >> 8);
	uint8_t o = p0 | p1 | p2 | p3, b = 0;
	const unsigned d = dark[pal >> 1] >> (pal & 1 ? 16 : 0) & 0xFFFE;
	for (unsigned m = d; m; m &= m - 1) {
		const int c = __builtin_ctz(m);
		b |= (uint8_t)((c & 1 ? p0 : ~p0) & (c & 2 ? p1 : ~p1) & (c & 4 ? p2 : ~p2) & (c & 8 ? p3 : ~p3));
	}
	*is = fx ? o : flip8(o);
	*black = fx ? b : flip8(b);
}

/* ---- The level's blocks, 16 x 16 pixels each: $7EC800 the numbers, $7FC800 their high bytes; screens of 16 x 27, in a
 * tall level of 32 x 16. A second layer one can stand on has the upper half ($5B: tall 1, that layer tall 2, there 80) */
struct layer { int base, room; bool tall; float x, y; int w, h; };   /* x, y: the scroll; w, h: blocks */
static struct layer L;

static unsigned block(int bx, int by)
{
	if (by < 0 || bx >= L.w) return 0x25;
	if (bx < 0) bx = 0;   /* the level's edge isn't one */
	if (by >= L.h) by = L.h - 1;
	const int i = L.tall ? (by >> 4) * 0x200 + (bx >> 4) * 0x100 + (by & 15) * 16 + (bx & 15) : (bx >> 4) * 0x1B0 + by * 16 + (bx & 15);
	if (i >= L.room) return 0x25;
	return S.ram[0xC800 + L.base + i] | (S.ram[0x1C800 + L.base + i] & 1u) << 8;
}

/* A block's four characters: words in bank $0D, the pointers at $0FBE. Upper left, lower left, upper right, lower right */
static unsigned part_of(unsigned t, int k)
{
	const unsigned at = 0x68000 + (w16(S.ram + 0xFBE + 2 * t) & 0x7FFF) + 2 * (unsigned)k;
	return w16(S.rom + at);
}
static void block_row(unsigned t, int y, uint16_t *is, uint16_t *black)
{
	*is = *black = 0;
	for (int s = 0; s < 2; s++) {
		const unsigned w = part_of(t, 2 * s + (y >> 3));
		uint8_t a, b;
		row8((w & 0x3FF) * 16, w >> 10 & 7, y & 7, w & 0x4000, w & 0x8000, &a, &b);
		*is |= (uint16_t)(a << 8 * s);
		*black |= (uint16_t)(b << 8 * s);
	}
}

/* What a block is. From $100 on it holds the hero: to $110 only from above, to $16D all round, to $1D7 a slope */
enum { AIR, ART, FULL, LEDGE, SOLID, BLOCK, SLOPE };   /* ART: scenery; FULL: that without a hole, the earth */
static uint8_t kinds[512];   /* + 1; 0: not looked at yet */
static int kind(unsigned t)
{
	if (kinds[t]) return kinds[t] - 1;
	int k;
	if (t >= 0x1CA && t <= 0x1CD) k = ART;
	else if (t >= 0x16E && t < 0x1D8) k = t == 0x1B6 || t == 0x1B7 ? ART : SLOPE;
	else if (t >= 0x100 && t <= 0x110) k = LEDGE;
	else if (t >= 0x111 && t < 0x16E) k = t <= 0x140 || (t >= 0x153 && t <= 0x158) || t >= 0x16A ? BLOCK : SOLID;
	else {
		int n = 0;
		for (int y = 0; y < 16; y++) {
			uint16_t is, black;
			block_row(t, y, &is, &black);
			n += __builtin_popcount(is);
		}
		k = n > 250 ? FULL : n ? ART : AIR;
		if (t >= 0x1D8) k = t <= 0x1EB || k == FULL ? FULL : ART;
		else if (t < 6 || t == 0x25 || (t >= 0x2B && t <= 0x2E) || t == 0x38) k = AIR;   /* drawn by hand, below */
	}
	kinds[t] = (uint8_t)(k + 1);
	return k;
}
static bool firm(int k) { return k >= LEDGE; }

/* The blocks one sees and one more all round, looked up once a picture for each layer: number + 512 * what it is */
#define VIEW_W 20
#define VIEW_H 18
static uint16_t view[VIEW_H][VIEW_W];
static int view_x, view_y;
static void look(void)
{
	view_x = (int)floorf(L.x / 16.0f) - 1; view_y = (int)floorf(L.y / 16.0f) - 1;
	for (int y = 0; y < VIEW_H; y++) for (int x = 0; x < VIEW_W; x++) {
		const unsigned t = block(view_x + x, view_y + y);
		view[y][x] = (uint16_t)(t | (unsigned)kind(t) << 9);
	}
}
static inline unsigned seen(int bx, int by)
{
	const unsigned x = (unsigned)(bx - view_x), y = (unsigned)(by - view_y);
	if (x < VIEW_W && y < VIEW_H) return view[y][x];
	const unsigned t = block(bx, by);
	return t | (unsigned)kind(t) << 9;
}

/* ---- The scenery: its dark lines and its rims, followed once in pieces of the level and kept while they are near */
#ifndef PIECES
#define PIECES 8
#endif
#define PIECE_SEGS 260
struct piece {
	uint32_t key;
	int base, x, y;              /* in blocks; base -1: free */
	unsigned seen;
	int n;
	struct smw_seg s[PIECE_SEGS];
};
/* A level's pieces, or the map's lines: those shown and those being followed */
static union store {
	struct piece piece[PIECES];
	struct smw_seg map[2][PIECES * sizeof(struct piece) / (2 * sizeof(struct smw_seg))];
} store;
static struct piece *const piece = store.piece;
static uint32_t bits[320 / 32 * 288];   /* the largest: a part of the map */

/* Following takes the Pico many frames (a piece 4 to 30 ms, a map 120): there its other core does it, one at a time, and
 * what was there stays until the new lines are ready. Else at once. SMW_LATER(f): f is to be run, soon */
enum { IDLE, PAINT, BUSY, DONE };   /* PAINT: a piece's pixels aren't all there yet */
static struct {
	uint8_t state;
	bool map;
	int words, h, least, max, n;
	float tol;
	struct smw_seg *out;
	uint32_t key;
	int base, x, y;
} job;
static struct smw_seg fresh[PIECE_SEGS];
#define PATH 1200
static struct smw_dot long_path[PATH], short_path[500];
static struct smw_tracer tracer = {.path = long_path, .most = PATH}, figure_tracer = {.path = short_path, .most = 500};
static void job_run(void)
{
	job.n = smw_trace(&tracer, bits, job.words, job.h, job.tol, job.least, job.out, job.max);
	__atomic_store_n(&job.state, DONE, __ATOMIC_RELEASE);
}
#ifdef SMW_LATER
void SMW_LATER(void (*run)(void));
#else
#define SMW_LATER(run) run()
#endif
static bool job_free(void) { return __atomic_load_n(&job.state, __ATOMIC_ACQUIRE) == IDLE; }
static void job_start(void) { job.state = BUSY; __atomic_thread_fence(__ATOMIC_RELEASE); SMW_LATER(job_run); }
static void job_drop(void)   /* what it follows is of no use any more */
{
	tracer.stop = true;
	while (__atomic_load_n(&job.state, __ATOMIC_ACQUIRE) == BUSY) {}
	tracer.stop = false;
	job.state = IDLE;
}

#define NET(t) ((t) >= 0x07 && (t) <= 0x1D)   /* one climbs on it */
static bool scenery(int k, unsigned t) { return k == ART || (k == FULL && t < 0x100 && !(t >= 0x45 && t <= 0x47)); }

static void row(int qx, int qy, int w, int y, uint16_t *is, uint16_t *black)   /* a block more to each side */
{
	for (int i = -1; i <= w; i++) {
		const unsigned t = block(qx + i, qy + (y < 0 ? -1 : y >> 4));
		const int k = kind(t);
		uint16_t b = 0;
		if (k == ART || k == FULL) block_row(t, y & 15, &is[i + 1], &b);
		else is[i + 1] = k == AIR ? 0 : 0xFFFF;
		if (NET(t)) { is[i + 1] = 0xFFFF; b = 0; }   /* only round it */
		black[i + 1] = scenery(k, t) ? b : 0;
	}
}

static void piece_ready(void)
{
	if (job.map || __atomic_load_n(&job.state, __ATOMIC_ACQUIRE) != DONE) return;
	for (int i = 0; i < PIECES; i++) if (piece[i].base == job.base && piece[i].x == job.x && piece[i].y == job.y) {
		memcpy(piece[i].s, fresh, (size_t)job.n * sizeof fresh[0]);
		piece[i].n = job.n;
		piece[i].key = job.key;
	}
	job.state = IDLE;
}
/* A piece's pixels, so many rows a picture, then its lines */
#ifndef SMW_ROWS
#define SMW_ROWS 10000
#endif
static struct { struct layer in; int x, y, w, h, row; uint16_t is[3][34], black[3][34]; } paint;
static void paint_on(void)
{
	if (job.state != PAINT) return;
	const struct layer was = L;
	const int w = paint.w, words = w / 2;
	L = paint.in;
	for (int n = 0; n < SMW_ROWS && paint.row < 16 * paint.h; n++, paint.row++) {
		const int y = paint.row;
		const uint16_t *up = paint.is[(y + 2) % 3], *now = paint.is[y % 3], *low = paint.is[(y + 1) % 3];
		row(paint.x, paint.y, w, y + 1, paint.is[(y + 1) % 3], paint.black[(y + 1) % 3]);
		for (int i = 0; i < w; i++) {
			const unsigned t = block(paint.x + i, paint.y + (y >> 4));
			if (!scenery(kind(t), t)) continue;
			const uint32_t m = now[i + 1], l = m << 1 | now[i] >> 15, r = m >> 1 | (uint32_t)now[i + 2] << 15;
			const uint32_t rim = m & ~(l & r & up[i + 1] & low[i + 1]);
			bits[y * words + (i >> 1)] |= ((rim | paint.black[y % 3][i + 1]) & 0xFFFF) << 16 * (i & 1);
		}
	}
	L = was;
	if (paint.row < 16 * paint.h) return;
	job_start();
	piece_ready();
}
static void follow(struct piece *q, int w, int h, uint32_t key)
{
	memset(bits, 0, 4 * (size_t)(w / 2 * 16 * h));
	paint.in = L; paint.x = q->x; paint.y = q->y; paint.w = w; paint.h = h; paint.row = 0;
	row(q->x, q->y, w, -1, paint.is[2], paint.black[2]);
	row(q->x, q->y, w, 0, paint.is[0], paint.black[0]);
	job.map = false; job.words = w / 2; job.h = 16 * h; job.tol = 1.1f; job.least = 5; job.out = fresh; job.max = PIECE_SEGS;
	job.key = key; job.base = q->base; job.x = q->x; job.y = q->y;
	job.state = PAINT;
	paint_on();
}
static struct piece *piece_at(int qx, int py, int w, int h)   /* followed, or on its way; NULL: nothing in it */
{
	uint32_t key = 2166136261u;
	bool any = false;
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		const unsigned t = block(qx + x, py + y);
		const int k = kind(t);
		any |= scenery(k, t);
		key = mix(key, scenery(k, t) ? t : firm(k) ? 0x200u : 0x201u);
	}
	if (!any) return NULL;
	struct piece *q = NULL, *old = &piece[0];
	for (int i = 0; i < PIECES; i++) {
		if (piece[i].base == L.base && piece[i].x == qx && piece[i].y == py) q = &piece[i];
		if (piece[i].seen < old->seen) old = &piece[i];
	}
	if (!q) { q = old; q->base = L.base; q->x = qx; q->y = py; q->key = 0; q->n = 0; }
	q->seen = frame + 1;
	if (q->key != key && job_free()) follow(q, w, h, key);
	return q;
}

/* The next pieces to all sides, before one sees them */
static void ahead(void)
{
	const int w = L.tall ? 32 : 8, h = L.tall ? 9 : 27, x = (int)L.x / 16 / w * w, y = L.tall ? (int)L.y / 16 / h * h : 0;
	if (frame % 8 || !job_free() || L.x < 0.0f || L.y < 0.0f) return;
	const int to[2][2] = {{L.tall ? x : ((int)L.x / 16 + 16) / w * w + w, L.tall ? ((int)L.y / 16 + 15) / h * h + h : 0}, {L.tall ? x : x - w, L.tall ? y - h : 0}};
	for (int i = 0; i < 2; i++) if (to[i][0] >= 0 && to[i][0] < L.w && to[i][1] >= 0 && to[i][1] < L.h) piece_at(to[i][0], to[i][1], w, h);
}

static void scene(int part)
{
	const int w = L.tall ? 32 : 8, h = L.tall ? 9 : 27;   /* a piece, blocks */
	const int x0 = (int)L.x / 16, y0 = (int)L.y / 16;
	for (int py = L.tall ? y0 / h * h : 0; py < L.h && py <= y0 + 15; py += h) for (int qx = L.tall ? 0 : (x0 < 0 ? 0 : x0) / w * w; qx < L.w && qx <= x0 + 16; qx += w) {
		const struct piece *q = piece_at(qx, py, w, h);
		if (!q) continue;
		const float ox = 16.0f * (float)qx - L.x, oy = 16.0f * (float)py - L.y;
		for (int i = 0; i < q->n; i++) {
			const struct smw_seg *s = &q->s[i];
			const float ax = ox + 0.5f * (float)s->x1, bx = ox + 0.5f * (float)s->x2;
			if ((ax < 0.0f && bx < 0.0f) || (ax > 256.0f && bx > 256.0f)) continue;
			smw_line(ax, oy + 0.5f * (float)s->y1, bx, oy + 0.5f * (float)s->y2, part);
		}
	}
}

/* ---- What is far behind: the second layer's 512 x 512 pixels, the borders between its larger areas (Canny's way: blurred,
 * where the brightness changes most), once a level. Cut where the level is in front of it */
#define FAR 512
static const struct smw_seg *far;
static int far_n;
const uint32_t *smw_far_file;

bool smw_far_is(const uint8_t *ram, struct smw_far *is)
{
	*is = (struct smw_far){w16(ram + 0x68) | (uint32_t)ram[0x6A] << 16, (uint16_t)w16(ram + 0x701), ram[0x1931], ram[0x1930], 0, 0};
	return ram[0x6A] == 0x0C && (!(ram[0x5B] & 0x80) || ram[0x1403]);
}
/* The one of the file for this room; there with other colours, too, if with none the same */
static void far_look_up(void)
{
	static struct smw_far has;
	struct smw_far is;
	if (!smw_far_is(S.ram, &is)) { far_n = 0; has.from = 0; return; }
	if (!memcmp(&is, &has, sizeof is)) return;
	has = is;
	far_n = 0;
	const struct smw_far *f = (const struct smw_far *)(smw_far_file + 1);
	const struct smw_seg *lines = (const struct smw_seg *)(f + smw_far_file[0]);
	for (int i = 0, best = 0; i < (int)smw_far_file[0]; i++) {
		if (f[i].from != is.from) continue;
		const int like = 1 + 4 * (f[i].tiles == is.tiles) + 2 * (f[i].colours == is.colours) + (f[i].back == is.back);
		if (like > best) { best = like; far = lines + f[i].at; far_n = (int)f[i].n; }
	}
}

#ifndef SMW_FAR_FILE_ONLY
static struct smw_seg far_seg[SMW_FAR_SEGS];
static uint32_t far_key;
static int far_edges(int least, int length)   /* least: how much brighter or darker; shorter lines are left out */
{
	static uint8_t light[FAR][FAR], soft[FAR][FAR];
	static int16_t gx[FAR][FAR], gy[FAR][FAR];
	static uint32_t b[FAR * FAR / 32];
	const unsigned back = w16(S.ram + 0x701);
#define LIGHT(c) ((uint8_t)(2 * ((c) & 31) + 4 * ((c) >> 5 & 31) + 2 * ((c) >> 10 & 31)))
	for (int y = 0; y < FAR; y++) for (int x = 0; x < FAR; x++) {
		const unsigned w = S.vram[0x3000 + (y >> 8) * 0x800 + (x >> 8) * 0x400 + (y >> 3 & 31) * 32 + (x >> 3 & 31)];
		const unsigned at = (w & 0x3FF) * 16 + (unsigned)(w & 0x8000 ? 7 - (y & 7) : y & 7);
		const int s = w & 0x4000 ? x & 7 : 7 - (x & 7);
		const unsigned p = S.vram[at & 0x7FFF], q = S.vram[(at + 8) & 0x7FFF];
		const unsigned i = (p >> s & 1) | (p >> (s + 8) & 1) << 1 | (q >> s & 1) << 2 | (q >> (s + 8) & 1) << 3;
		const unsigned c = i ? S.color[(w >> 10 & 7) * 16 + i] : back;
		light[y][x] = LIGHT(c);
	}
	for (int y = 0; y < FAR; y++) for (int x = 0; x < FAR; x++) {   /* 5 x 5: the hatched shadows melt */
		static const uint8_t k[5] = {1, 4, 6, 4, 1};
		int n = 0;
		for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) n += k[j + 2] * k[i + 2] * light[(y + j) & (FAR - 1)][(x + i) & (FAR - 1)];
		soft[y][x] = (uint8_t)(n >> 8);
	}
	for (int y = 0; y < FAR; y++) for (int x = 0; x < FAR; x++) {
#define A(i, j) ((int)soft[(y + (j)) & (FAR - 1)][(x + (i)) & (FAR - 1)])
		gx[y][x] = (int16_t)(A(1, -1) + 2 * A(1, 0) + A(1, 1) - A(-1, -1) - 2 * A(-1, 0) - A(-1, 1));
		gy[y][x] = (int16_t)(A(-1, 1) + 2 * A(0, 1) + A(1, 1) - A(-1, -1) - 2 * A(0, -1) - A(1, -1));
	}
	memset(b, 0, sizeof b);
	for (int y = 1; y < FAR - 1; y++) for (int x = 1; x < FAR - 1; x++) {
		const int u = gx[y][x], v = gy[y][x], m = u * u + v * v;
		if (m < least * least) continue;
		const int dx = abs(u) * 5 > abs(v) * 2 ? (u > 0 ? 1 : -1) : 0, dy = abs(v) * 5 > abs(u) * 2 ? (v > 0 ? 1 : -1) : 0;
#define M(i, j) ((int)gx[y + (j)][x + (i)] * gx[y + (j)][x + (i)] + (int)gy[y + (j)][x + (i)] * gy[y + (j)][x + (i)])
		if (m >= M(dx, dy) && m > M(-dx, -dy)) b[y * FAR / 32 + (x >> 5)] |= 1u << (x & 31);
	}
	far_n = smw_trace(&tracer, b, FAR / 32, FAR, 1.8f, length, far_seg, SMW_FAR_SEGS);
	far = far_seg;
	return far_n;
}

static void far_trace(void)   /* a picture with little in it shows its fainter borders, too */
{
	static const struct { uint8_t least, length; } try[] = {{30, 28}, {42, 28}, {52, 40}, {60, 60}, {70, 80}, {80, 110}, {100, 150}, {170, 150}};
	for (int i = 0; i < COUNT(try) && far_edges(try[i].least, try[i].length) > 420; i++) {}
}
int smw_far_trace(const struct smw_src *src, struct smw_seg *out)
{
	S = *src;
	far_trace();
	memcpy(out, far, (size_t)far_n * sizeof *out);
	return far_n;
}
#endif

/* Is something of the level at this pixel of the screen? */
static bool SMW_HOT covered(float sx, float sy)
{
	const int x = (int)floorf(L.x + sx), y = (int)floorf(L.y + sy);
	const unsigned v = seen(x >> 4, y >> 4), t = v & 511;
	const int k = (int)(v >> 9);
	if (k == AIR) return false;
	if (k != ART && k != SLOPE) return true;
	const unsigned w = part_of(t, (x >> 3 & 1) * 2 + (y >> 3 & 1)), at = (w & 0x3FF) * 16 + (unsigned)(w & 0x8000 ? 7 - (y & 7) : y & 7);
	return ((S.vram[at & 0x7FFF] | S.vram[(at + 8) & 0x7FFF]) & 0x101u << (w & 0x4000 ? x & 7 : 7 - (x & 7))) != 0;
}

static void SMW_HOT behind(int part)
{
	const float sx = (float)(w16(S.ram + 0x1E) & (FAR - 1)), sy = (float)(w16(S.ram + 0x20) & (FAR - 1));
	for (int i = 0; i < far_n; i++) {
		const float x = 0.5f * (float)far[i].x1 - sx, y = 0.5f * (float)far[i].y1 - sy;
		const float dx = 0.5f * (float)(far[i].x2 - far[i].x1), dy = 0.5f * (float)(far[i].y2 - far[i].y1);
		for (int c = 0; c < 4; c++) {
			const float u = x + (c & 1 ? FAR : 0.0f), v = y + (c & 2 ? FAR : 0.0f);
			if (fmaxf(u, u + dx) < 0.0f || fminf(u, u + dx) > 256.0f || fmaxf(v, v + dy) < 0.0f || fminf(v, v + dy) > 224.0f) continue;
			const int n = 1 + (int)(fmaxf(fabsf(dx), fabsf(dy)) / 4.0f);
			int from = -1;
			for (int j = 0; j <= n; j++) {   /* the pieces that show */
				const bool see = j < n && !covered(u + dx * ((float)j + 0.5f) / (float)n, v + dy * ((float)j + 0.5f) / (float)n);
				if (see && from < 0) from = j;
				else if (!see && from >= 0) {
					const float a = (float)from / (float)n, e = (float)j / (float)n;
					smw_line(u + a * dx, v + a * dy, u + e * dx, v + e * dy, part);
					from = -1;
				}
			}
		}
	}
}

/* ---- The ground and the blocks */
static float X(int bx) { return 16.0f * (float)bx - L.x; }
static float Y(int by) { return 16.0f * (float)by - L.y; }

/* Between two blocks: a and b beside or above each other. 1 an edge, 2 a joint of two single blocks */
static int SMW_HOT edge(int bx, int by, int dx, int dy)
{
	const unsigned va = seen(bx - dx, by - dy), vb = seen(bx, by), ta = va & 511, tb = vb & 511;
	const int a = (int)(va >> 9), b = (int)(vb >> 9);
	if (a == BLOCK && b == BLOCK) return ta >= 0x133 && tb >= 0x133 && ta < 0x16A && tb < 0x16A ? 0 : 2;
	if (a == BLOCK || b == BLOCK) return 1;
	if (dy) {   /* a above b */
		if (firm(b) && b != SLOPE && !firm(a)) return b != SOLID || a != FULL;
		return a == SOLID && !firm(b) && b != FULL;
	}
	const bool ha = a == SOLID || a == LEDGE, hb = b == SOLID || b == LEDGE;
	return (ha && !firm(b) && b != FULL) || (hb && !firm(a) && a != FULL);
}

static void ground(int part)
{
	const int x0 = (int)floorf(L.x / 16.0f), y0 = (int)floorf(L.y / 16.0f);
	for (int pass = 1; pass <= 2; pass++) {
		const int to = pass == 1 ? part : SMW_BACK;
		for (int y = y0 + 1; y <= y0 + 15; y++) for (int x = x0; x <= x0 + 16; x++) {
			int e = x;
			while (e <= x0 + 16 && edge(e, y, 0, 1) == pass) e++;
			if (e > x) smw_line(X(x), Y(y), X(e), Y(y), to);
			x = e;
		}
		for (int x = x0; x <= x0 + 17; x++) for (int y = y0; y <= y0 + 15; y++) {
			int e = y;
			while (e <= y0 + 15 && edge(x, e, 1, 0) == pass) e++;
			if (e > y) smw_line(X(x), Y(y), X(x), Y(e), to);
			y = e;
		}
	}
	/* The slopes, as the feet feel them: $82 points to their forms, $E632 has 16 heights for each. From a slope's first
	 * block on along the ones that go on the same way. From $F0 on a ceiling's, from below */
	const uint8_t *forms = S.rom + (w16(S.ram + 0x82) & 0x7FFF), *heights = S.rom + 0x6632;
#define ENDS(bx, by, a, b) ({ const unsigned v_ = seen(bx, by), t_ = v_ & 511; bool ok_ = v_ >> 9 == SLOPE; if (ok_) { \
		const uint8_t *h_ = heights + 16 * forms[t_ - 0x16E]; const int l_ = h_[0] < 0xF0 ? h_[0] : 255 - h_[0], r_ = h_[15] < 0xF0 ? h_[15] : 255 - h_[15]; \
		ok_ = l_ < 16 && r_ < 16; const float up_ = l_ > r_ ? 1.0f : 0.0f; a = (float)l_ + up_; b = (float)r_ + 1.0f - up_; } ok_; })
	for (int y = y0; y <= y0 + 15; y++) for (int x = x0 - 1; x <= x0 + 16; x++) {
		float a = 0, b = 0, c = 0, d = 0;
		if (!ENDS(x, y, a, b)) continue;
		const float s = b - a;
		const int before = s < 0.0f ? (a > 15.5f ? 1 : 0) : (a < 0.5f ? -1 : 0);
		if (x > x0 - 1 && ENDS(x - 1, y + before, c, d) && fabsf(d - c - s) < 0.5f && fabsf(16.0f * (float)before + d - a) < 0.6f) continue;   /* it began before */
		int n = 1, v = y;
		float last = b;
		for (; x + n <= x0 + 17; n++) {
			const int to = s < 0.0f ? (last < 0.5f ? -1 : 0) : (last > 15.5f ? 1 : 0);
			if (!ENDS(x + n, v + to, c, d) || fabsf(d - c - s) > 0.5f || fabsf(16.0f * (float)to + c - last) > 0.6f) break;
			v += to;
			last = d;
		}
		smw_line(X(x), Y(y) + a, X(x + n), Y(v) + last, part);
	}
#undef ENDS
}

static void things(void)   /* what is in the blocks: coins, faces */
{
	const int x0 = (int)floorf(L.x / 16.0f), y0 = (int)floorf(L.y / 16.0f);
	const float turn = 0.6f + 3.6f * fabsf(cosf((float)(frame % 64) * (TAU / 128.0f)));
	for (int y = y0; y <= y0 + 15; y++) for (int x = x0; x <= x0 + 16; x++) {
		const unsigned t = seen(x, y) & 511;
		const float u = X(x), v = Y(y);
		if (t == 0x25) continue;
		if (NET(t)) { if ((x + y) & 1) smw_line(u, v + 16.0f, u + 16.0f, v, SMW_BACK); continue; }
		if (t < 2 || t == 4) {   /* the water's or the lava's surface: waves that run */
			const float f = 0.25f * (float)(frame % 64);
			const float a = 8.0f - f;
			for (int k = 0; k < 2; k++) smw_arc(u + a + 16.0f * (float)k - (a < 4.0f ? 0.0f : 0.0f), v + 5.0f, 4.0f, 2.0f, k ? 0 : SMW_TOP, t == 4 ? SMW_FIELD : SMW_BACK);
		} else if (t == 0x2B || t == 0x2C) smw_arc(u + 8.0f, v + 8.0f, turn, 6.5f, 0xFF, SMW_FIELD);
		else if (t == 0x2D) {
			smw_arc(u + 8.0f, v + 16.0f, 1.8f * turn, 13.0f, 0xFF, SMW_OTHERS);
			smw_arc(u + 8.0f, v + 16.0f, 1.1f * turn, 8.0f, 0xFF, SMW_BACK);
		} else if (t == 0x38) smw_line(u, v + 8.0f, u + 16.0f, v + 8.0f, SMW_OTHERS);
		else if (t >= 0x45 && t <= 0x47) smw_arc(u + 8.0f, v + 8.5f, 5.5f, 5.0f, 0xFF, SMW_FIELD);
		else if (t == 0x114 || (t >= 0x11F && t <= 0x128)) smw_text("?", u + 8.0f, v + 8.0f, 8.0f, SMW_FIELD);
		else if (t == 0x111 || t == 0x113 || t == 0x115 || t == 0x116) {
			smw_arc(u + 6.5f, v + 11.0f, 2.2f, 1.6f, 0xFF, SMW_FIELD);
			smw_line(u + 8.7f, v + 11.0f, u + 8.7f, v + 4.0f, SMW_FIELD);
			smw_line(u + 8.7f, v + 4.0f, u + 11.5f, v + 6.5f, SMW_FIELD);
		} else if (t == 0x112) smw_text(S.ram[0x14AF] ? "OFF" : "ON", u + 8.0f, v + 8.0f, S.ram[0x14AF] ? 5.0f : 6.5f, SMW_OTHERS);
		else if (t >= 0x16A && t <= 0x16D) smw_text("!", u + 8.0f, v + 8.0f, 9.0f, SMW_FIELD);
		else if ((t >= 0x117 && t <= 0x11E) || (t >= 0x129 && t <= 0x12B) || t == 0x12E) {   /* the block that turns: its eyes */
			smw_line(u + 6.0f, v + 5.5f, u + 6.0f, v + 9.5f, SMW_FIELD);
			smw_line(u + 10.0f, v + 5.5f, u + 10.0f, v + 9.5f, SMW_FIELD);
		} else if (t == 0x133 || t == 0x137 || t == 0x139) smw_line(u, v + 13.0f, u + 32.0f, v + 13.0f, SMW_FIELD);   /* a pipe's rim */
	}
}

/* ---- The figures, from the sprites' table: those that touch are followed as one, their lines kept */
#define KEPT 32
#define FIG_SEGS 72
static struct figure {
	uint32_t key;
	unsigned seen;
	int n, bands;
	struct { uint8_t x0, x1, y0, y1; } band[8];   /* what its pixels cover, from its corner */
	struct { uint8_t x1, y1, x2, y2; } s[FIG_SEGS];   /* half pixels, from a pixel outside its corner */
} kept[KEPT];
struct sprite { int16_t x, y; uint16_t t; uint8_t at, size; bool done; uint8_t of; };   /* of: whose it is */

static void figure(struct sprite *s, int n, int first, int part)
{
	int x0 = s[first].x, y0 = s[first].y, x1 = x0 + s[first].size, y1 = y0 + s[first].size;
	uint32_t in[4] = {0};
	in[first >> 5] |= 1u << (first & 31);
	for (bool more = true; more;) {
		more = false;
		for (int i = first + 1; i < n; i++) {
			if (s[i].done || s[i].of != s[first].of || in[i >> 5] >> (i & 31) & 1 || s[i].x >= x1 || s[i].x + s[i].size <= x0 || s[i].y > y1 || s[i].y + s[i].size < y0) continue;
			const int a = s[i].x < x0 ? s[i].x : x0, b = s[i].y < y0 ? s[i].y : y0;
			const int c = s[i].x + s[i].size > x1 ? s[i].x + s[i].size : x1, d = s[i].y + s[i].size > y1 ? s[i].y + s[i].size : y1;
			if (c - a > 62 || d - b > 62) continue;
			x0 = a; y0 = b; x1 = c; y1 = d;
			in[i >> 5] |= 1u << (i & 31);
			more = true;
		}
	}
	uint32_t key = 2166136261u;
	for (int i = first; i < n; i++) {
		if (!(in[i >> 5] >> (i & 31) & 1)) continue;
		s[i].done = true;
		key = mix(mix(key, s[i].t | (uint32_t)s[i].size << 16), (uint32_t)(s[i].x - x0) | (uint32_t)(s[i].y - y0) << 8 | (uint32_t)s[i].at << 16);
		for (int k = 0; k < 16; k += 3) key = mix(key, S.vram[(0x6000 + 16 * s[i].t + k) & 0x7FFF]);
	}
	struct figure *f = NULL, *old = &kept[0];
	for (int i = 0; i < KEPT; i++) {
		if (kept[i].key == key) f = &kept[i];
		if (kept[i].seen < old->seen) old = &kept[i];
	}
	if (!f) {
		static uint64_t is[66], black[66];
		static uint32_t b[2 * 64];
		f = old;
		f->key = key;
		memset(is, 0, sizeof is);
		memset(black, 0, sizeof black);
		for (int i = n - 1; i >= first; i--) {   /* the first in the table on top */
			if (!(in[i >> 5] >> (i & 31) & 1)) continue;
			const bool fx = s[i].at & 0x40, fy = s[i].at & 0x80;
			for (int y = 0; y < s[i].size; y++) for (int x = 0; x < s[i].size; x += 8) {
				const int u = fx ? s[i].size - 8 - x : x, v = fy ? s[i].size - 1 - y : y, at = 1 + s[i].y - y0 + y, l = 1 + s[i].x - x0 + x;
				uint8_t o, d;
				row8(0x6000u + 16u * (s[i].t + (unsigned)(u >> 3) + 16u * (unsigned)(v >> 3)), 8 + (s[i].at >> 1 & 7), v & 7, fx, false, &o, &d);
				is[at] |= (uint64_t)o << l;
				black[at] = (black[at] & ~((uint64_t)o << l)) | (uint64_t)d << l;
			}
		}
		for (int y = 0; y < 64; y++) {
			const uint64_t m = is[y], rim = m & ~(m << 1 & m >> 1 & (y ? is[y - 1] : 0) & is[y + 1]), all = rim | black[y];
			b[2 * y] = (uint32_t)all;
			b[2 * y + 1] = (uint32_t)(all >> 32);
		}
		static struct smw_seg found[FIG_SEGS];
		f->n = smw_trace(&figure_tracer, b, 2, 64, 0.9f, 2, found, FIG_SEGS);
		for (int i = 0; i < f->n; i++) { f->s[i].x1 = (uint8_t)found[i].x1; f->s[i].y1 = (uint8_t)found[i].y1; f->s[i].x2 = (uint8_t)found[i].x2; f->s[i].y2 = (uint8_t)found[i].y2; }
		f->bands = 0;
		for (int y = 0; y < 64; y += 8) {   /* 8 lines each: a sprite's empty part hides nothing */
			uint64_t m = 0;
			int top = -1, end = 0;
			for (int v = y; v < y + 8; v++) if (is[v + 1]) {
				m |= is[v + 1];
				if (top < 0) top = v;
				end = v + 1;
			}
			if (!m) continue;
			const int l = __builtin_ctzll(m) - 1, e = 63 - __builtin_clzll(m);
			const int k = f->bands - 1;
			if (k >= 0 && f->band[k].y1 == top && abs(f->band[k].x0 - l) <= 2 && abs(f->band[k].x1 - e) <= 2) {   /* as wide as the last */
				if (l > f->band[k].x0) f->band[k].x0 = (uint8_t)l;
				if (e < f->band[k].x1) f->band[k].x1 = (uint8_t)e;
				f->band[k].y1 = (uint8_t)end;
				continue;
			}
			f->band[f->bands].x0 = (uint8_t)l; f->band[f->bands].x1 = (uint8_t)e;
			f->band[f->bands].y0 = (uint8_t)top; f->band[f->bands++].y1 = (uint8_t)end;
		}
	}
	f->seen = frame + 1;
	const float ox = (float)x0 - 1.0f, oy = (float)y0 - 1.0f;
	for (int i = 0; i < f->n; i++) smw_line(ox + 0.5f * (float)f->s[i].x1, oy + 0.5f * (float)f->s[i].y1, ox + 0.5f * (float)f->s[i].x2, oy + 0.5f * (float)f->s[i].y2, part);
	if (x1 - x0 >= 12) for (int i = 0; i < f->bands; i++) {   /* a little inside its outline */
		const float a = (float)(x0 + f->band[i].x0) + 2.0f, c = (float)(x0 + f->band[i].x1) - 2.0f;
		const float t = (float)(y0 + f->band[i].y0) + (i ? 0.0f : 2.0f), e = (float)(y0 + f->band[i].y1) - (i < f->bands - 1 ? 0.0f : 3.0f);
		if (c - a >= 3.0f && e > t) smw_hide(a, t, c, e);
	}
}

static void figures(bool hero, int from)   /* from: this line of the screen on */
{
	static struct sprite s[128];
	const uint8_t *o = S.ram + 0x200, *high = S.ram + 0x400;
	int n = 0;
	/* In a level the enemies' sprites are in the table's second half, each one's from $15EA on. Two that touch stay two
	 * figures: as one, a heap of them would look new in each picture and be followed again */
	uint8_t of[128];
	memset(of, 0, sizeof of);
	if (S.ram[0x100] == 0x14) {
		for (int i = 0; i < 12; i++) if (S.ram[0x14C8 + i]) of[64 + (S.ram[0x15EA + i] >> 2)] = (uint8_t)(i + 1);
		for (int i = 65; i < 128; i++) if (!of[i]) of[i] = of[i - 1];
	}
	for (int i = 0; i < 128; i++, o += 4) {
		const unsigned h = high[i >> 2] >> 2 * (i & 3) & 3;
		const int x = o[0] - (h & 1 ? 256 : 0), size = h & 2 ? 16 : 8;
		int y = o[1] + 1;
		if (o[1] >= 0xE0) { if (o[1] < 0xF1) continue; y -= 256; }
		if (x <= -size || y < from) continue;
		s[n++] = (struct sprite){(int16_t)x, (int16_t)y, (uint16_t)(o[2] | (o[3] & 1) << 8), o[3], (uint8_t)size, false, of[i]};
	}
	/* The hero: the large sprites 0 and 2, made anew for each pose, and 4, his cape. Not there while he blinks */
	if (hero) for (int i = 0; i + 1 < n; i++) if (s[i].t == 0 && s[i].size == 16 && s[i + 1].t == 2 && s[i + 1].size == 16) {
		if (smw_hero(S.ram[0x13E0], (float)s[i].x + 8.0f, (float)s[i].y + 32.0f, s[i].at & 0x40, S.ram[0x19], S.ram[0x187A])) s[i].done = s[i + 1].done = true;
		else {   /* no drawing for this pose: his sprites, but alone */
			struct sprite own[3] = {s[i], s[i + 1]};
			int k = 2;
			s[i].done = s[i + 1].done = true;
			if (i + 2 < n && s[i + 2].t == 4 && s[i + 2].size == 16) { own[k++] = s[i + 2]; s[i + 2].done = true; }
			for (int j = 0; j < k; j++) if (!own[j].done) figure(own, k, j, SMW_HERO);
		}
		break;
	}
	for (int i = 0; i < n; i++) if (!s[i].done) figure(s, n, i, SMW_OTHERS);
}

/* ---- The picture */
#define MODE 0x100
/* The roads that are open: each place's number is at $7ED000, a road's pieces at $7EC800 (both 16 x 16 pixels each, the
 * other maps behind the main one), and $1EA2 has for each place which ways lead on: 1 right, 2 left, 4 down, 8 up */
static int place_at(int x, int y) { return (y & 15) * 16 + (x & 15) + 0x100 * (x >> 4) + 0x200 * (y >> 4); }
static void roads(float sx, float sy)
{
	static const int8_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
	const int other = S.ram[0x1F11 + (S.ram[0xDB3] & 1)] ? 0x400 : 0;
	const uint8_t *road = S.ram + 0xC800 + other, *place = S.ram + 0xD000 + other;
	const int x0 = (int)floorf(sx / 16.0f), y0 = (int)floorf(sy / 16.0f);
	for (int y = y0 < 0 ? 0 : y0; y < 32 && y < y0 + 15; y++) for (int x = x0 < 0 ? 0 : x0; x < 32 && x < x0 + 17; x++) {
		const int n = place[place_at(x, y)];
		if (!n || n >= 96) continue;
		const unsigned open = S.ram[0x1EA2 + n] & 15u;
		if (!open) continue;
		smw_arc(16.0f * (float)x + 8.0f - sx, 16.0f * (float)y + 9.0f - sy, 5.0f, 3.5f, 0xFF, SMW_FIELD);
		for (int k = 0; k < 4; k++) {
			if (!(open >> k & 1)) continue;
			int d = k, u = x, v = y, fu = x, fv = y;
			for (int step = 0; step < 40; step++) {
				u += dx[d]; v += dy[d];
				if (u < 0 || v < 0 || u > 31 || v > 31) break;
				const int i = place_at(u, v);
				if (!place[i] && !(road[i] && road[i] < 0x87)) { u -= dx[d]; v -= dy[d]; break; }
				if (place[i]) break;
				int to = -1;   /* on: straight, else round the corner */
				for (int j = 0; j < 4 && to < 0; j++) {
					const int e = j ? j - 1 < d ? j - 1 : j : d, a = u + dx[e], b = v + dy[e];
					if (e == (d ^ 1) || a < 0 || b < 0 || a > 31 || b > 31) continue;
					const int q = place_at(a, b);
					if (place[q] || (road[q] && road[q] < 0x56)) to = e;
				}
				if (to < 0) break;
				if (to != d) {
					smw_line(16.0f * (float)fu + 8.0f - sx, 16.0f * (float)fv + 9.0f - sy, 16.0f * (float)u + 8.0f - sx, 16.0f * (float)v + 9.0f - sy, SMW_FIELD);
					fu = u; fv = v; d = to;
				}
			}
			smw_line(16.0f * (float)fu + 8.0f - sx, 16.0f * (float)fv + 9.0f - sy, 16.0f * (float)u + 8.0f - sx, 16.0f * (float)v + 9.0f - sy, SMW_FIELD);
			const int i = place_at(u & 31, v & 31);
			if (place[i]) smw_arc(16.0f * (float)u + 8.0f - sx, 16.0f * (float)v + 9.0f - sy, 5.0f, 3.5f, 0xFF, SMW_FIELD);
		}
	}
}

/* The maps, 512 x 512 pixels: the first layer's paths and places on the second's land. Their dark lines, followed again
 * when a path is new. The game shows them in a frame */
static bool fresh_map;
static void map(void)
{
	const float sx = (float)(int16_t)w16(S.ram + 0x1A), sy = (float)(int16_t)w16(S.ram + 0x1C);
	static int now, n, at_x, at_y;   /* which of the two is shown, its lines, where it begins */
	static uint32_t has;
	if (fresh_map) { n = 0; has = 0; fresh_map = false; }
	const int ox = (int)floorf(sx / 64.0f) * 64, oy = (int)floorf(sy / 64.0f) * 64;   /* what is followed: this and a little more */
	enum { W = 320, H = 288 };
	colours();
	uint32_t key = mix(mix(0x3A9u, (uint32_t)ox), (uint32_t)oy);
	for (int i = 0; i < 0x2000; i++) key = mix(key, S.vram[0x2000 + i] & 0x3FFu);
	if (key != has && job_free()) {
		memset(bits, 0, W * H / 8);
		for (int y = 0; y < H; y++) for (int c = 0; c < W / 8; c++) {
			const int u = (ox / 8 + c) & 63, v = (oy + y) & 511;
			uint8_t is[2], black[2];
			for (int k = 0; k < 2; k++) {
				const unsigned w = S.vram[0x2000 + 0x1000 * k + (v >> 8) * 0x800 + (u >> 5) * 0x400 + (v >> 3 & 31) * 32 + (u & 31)];
				row8((w & 0x3FF) * 16, w >> 10 & 7, v & 7, w & 0x4000, w & 0x8000, &is[k], &black[k]);
			}
			bits[y * W / 32 + (c >> 2)] |= (uint32_t)(uint8_t)(black[0] | (black[1] & ~is[0])) << 8 * (c & 3);
		}
		job.map = true; job.words = W / 32; job.h = H; job.tol = 1.3f; job.least = 11; job.out = store.map[!now]; job.max = COUNT(store.map[0]);
		job.key = key; job.x = ox; job.y = oy;
		job_start();
	}
	if (job.map && __atomic_load_n(&job.state, __ATOMIC_ACQUIRE) == DONE) {
		now = !now; n = job.n; has = job.key; at_x = job.x; at_y = job.y;
		job.state = IDLE;
	}
	smw_line(16.0f, 40.0f, 240.0f, 40.0f, SMW_FIELD); smw_line(16.0f, 207.0f, 240.0f, 207.0f, SMW_FIELD);
	smw_line(16.0f, 40.0f, 16.0f, 207.0f, SMW_FIELD); smw_line(240.0f, 40.0f, 240.0f, 207.0f, SMW_FIELD);
	smw_clip(16.0f, 40.0f, 240.0f, 207.0f);
	figures(false, 39);
	roads(sx, sy);
	smw_limit(385);
	for (int i = 0; i < n; i++) {
		const struct smw_seg *s = &store.map[now][i];
		const float x = 0.5f * (float)s->x1, y = 0.5f * (float)s->y1, u = 0.5f * (float)s->x2 - x, v = 0.5f * (float)s->y2 - y;
		const float ax = (float)at_x + x - sx, ay = (float)at_y + y - sy;
		smw_line(ax, ay, ax + u, ay + v, SMW_BACK);
	}
}

bool smw_in_level(const uint8_t *ram) { return ram[MODE] == 0x14; }

static void level(void)
{
	const uint8_t set = S.ram[0x5B];
	const bool tide = S.ram[0x1403], two = set & 0x80 && !tide;   /* two layers to stand on */
	const bool built = !two && !tide && S.ram[0x6A] != 0x0C;      /* the second of blocks, too, but only to look at */
	colours();
	const bool message = smw_message(&S);
	figures(true, -32);
	if (message) smw_limit(450);
	L = (struct layer){0, two || built ? 0x1B00 : 0x3800, set & 1, (float)(int16_t)w16(S.ram + 0x1A), (float)(int16_t)w16(S.ram + 0x1C), 0, 0};
	L.w = L.tall ? 32 : 512; L.h = L.tall ? 448 : 27;
	look();
	things();
	ground(SMW_FIELD);
	if (tide) {   /* the third layer is the water, its surface the map's upper edge */
		const float y = 256.0f - (float)w16(S.ram + 0x24), f = 0.5f * (float)(frame % 32);
		for (int i = 0; i < 17; i++) if (!covered(16.0f * (float)i - f + 4.0f, y)) smw_arc(16.0f * (float)i - f + 4.0f, y, 5.0f, 2.0f, SMW_TOP, SMW_FIELD);
	}
	if (two || built) {
		const struct layer one = L;
		L.tall = set & 2;
		L.base = L.tall ? 0x1C00 : 0x1B00;
		L.x = (float)(int16_t)w16(S.ram + 0x1E); L.y = (float)(int16_t)w16(S.ram + 0x20);
		L.w = L.tall ? 32 : 256; L.h = L.tall ? 224 : 27;
		look();
		if (two) things();
		if (two) ground(SMW_FIELD);
		else if (!message) { smw_limit(420); ground(SMW_BACK); }
		if (!message || two) scene(SMW_BACK);
		L = one;
		look();
	}
	if (message) return;   /* its letters need the beam */
	smw_limit(450);
	scene(SMW_BACK);
	if (!two && !built) ahead();
	smw_limit(420);
	if (two || built) return;
	if (smw_far_file) far_look_up();
#ifndef SMW_FAR_FILE_ONLY
	else {
		uint32_t key = mix(w16(S.ram + 0x68), w16(S.ram + 0x701));   /* where the layer comes from, the sky */
		for (int i = 0; i < 0x1000; i += 37) key = mix(key, S.vram[0x3000 + i]);
		if (key != far_key && S.ram[0x100] != 0x15) { far_key = key; far_trace(); }
	}
#endif
	behind(SMW_BACK);
}

int smw_picture(const struct smw_src *src, unsigned f, bool wide, struct smw_shape *out, int max)
{
	static enum { NOTHING, LEVEL, MAP } was;
	static uint8_t last;   /* a fade shows on what was there */
	S = *src;
	if (f < frame) {   /* switched on anew: what was kept is the oldest */
		for (int i = 0; i < KEPT; i++) kept[i].seen = 0;
		for (int i = 0; i < PIECES; i++) piece[i].seen = 0;
	}
	frame = f;
	smw_begin(wide, out, max);
	uint8_t mode = S.ram[MODE];
	if ((mode == 0x0B || mode == 0x0F) && last) mode = last;
	last = mode == 0x14 || mode == 0x0E ? mode : 0;
	const bool lives = mode == 0x14 || mode == 0x13 || mode == 7 || mode == 8 || mode == 9 || mode == 0x0A;
	smw_menus(src, mode);
	piece_ready();
	const int is = lives ? LEVEL : mode == 0x0D || mode == 0x0E ? MAP : NOTHING;
	if (is != (int)was) { job_drop(); fresh_map = true; }
	paint_on();
	if (lives) {
		if (was != LEVEL) {   /* another level: nothing that was kept holds */
			memset(kinds, 0, sizeof kinds);
			for (int i = 0; i < PIECES; i++) { piece[i].base = -1; piece[i].seen = 0; }   /* (the map wrote over them) */
		}
		level();
	} else if (is == MAP) map();
	else if (mode < 4 || mode > 0x14) { colours(); figures(false, -32); }
	was = is;
	return smw_count();
}
