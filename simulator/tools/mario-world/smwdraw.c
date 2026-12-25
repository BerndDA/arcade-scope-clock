/* Super Mario World's strokes: smwdraw.h */
#include "smwdraw.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "scope.h"

/* ---- Lines, clipped and cut: as F-Zero's (fzlines.c) */
static struct smw_shape *out;
static int n_out, max_out;
static float X_LOW, X_MAX, Y_LOW, Y_HIGH;
static int most;
#define BOXES 96
static struct { float x0, x1, y0, y1; } box[BOXES];
static int n_box;

static float px(float x) { return (x - 128.0f) * SMW_U; }
static float py(float y) { return (SMW_MID - y) * SMW_U; }

void smw_begin(bool wide, struct smw_shape *o, int max)
{
	out = o;
	max_out = max;
	n_out = n_box = 0;
	most = max;
	X_MAX = 1.3f;
	X_LOW = -X_MAX;
	Y_HIGH = wide ? 1.04f : 1.3f;   /* the round screen cuts by itself */
	Y_LOW = -Y_HIGH;
}

int smw_count(void) { return n_out; }
void smw_limit(int max) { max_out = max < most ? max : most; }

void smw_clip(float x0, float y0, float x1, float y1)
{
	X_LOW = fmaxf(X_LOW, px(x0)); X_MAX = fminf(X_MAX, px(x1));
	Y_LOW = fmaxf(Y_LOW, py(y1)); Y_HIGH = fminf(Y_HIGH, py(y0));
}

static bool within(float x1, float y1, float dx, float dy, float x0, float xe, float y0, float ye, float *a, float *b)
{
	const float p[4] = {-dx, dx, -dy, dy}, q[4] = {x1 - x0, xe - x1, y1 - y0, ye - y1};
	for (int k = 0; k < 4; k++) {
		if (p[k] == 0.0f) { if (q[k] < 0.0f) return false; continue; }
		const float r = q[k] / p[k];
		if (p[k] < 0.0f) { if (r > *a) *a = r; } else if (r < *b) *b = r;
	}
	return *a < *b;
}

static void shown(float x1, float y1, float dx, float dy, float a, float b, int i, int part)
{
	for (; i < n_box; i++) {
		float c = a, d = b;
		if (!within(x1, y1, dx, dy, box[i].x0, box[i].x1, box[i].y0, box[i].y1, &c, &d)) continue;
		if (c > a) shown(x1, y1, dx, dy, a, c, i + 1, part);
		if (d >= b) return;
		a = d;
	}
	if ((b - a) * (fabsf(dx) + fabsf(dy)) < 0.006f || n_out >= max_out) return;
	out[n_out++] = (struct smw_shape){SMW_LINE, 0xFF, (uint8_t)part, {x1 + a * dx, y1 + a * dy, x1 + b * dx, y1 + b * dy}};
}

void smw_line(float x1, float y1, float x2, float y2, int part)
{
	x1 = px(x1); y1 = py(y1); x2 = px(x2); y2 = py(y2);
	float a = 0.0f, b = 1.0f;
	if (within(x1, y1, x2 - x1, y2 - y1, X_LOW, X_MAX, Y_LOW, Y_HIGH, &a, &b)) shown(x1, y1, x2 - x1, y2 - y1, a, b, 0, part);
}

static void ellipse(float cx, float cy, float rx, float ry, uint8_t mask, int part)
{
	if (cx < X_LOW || cx > X_MAX || cy < Y_LOW || cy > Y_HIGH || n_out >= max_out) return;
	uint8_t m = 0;   /* its eighths, those whose middle shows; the first from the left over the top */
	for (int k = 0; k < 8; k++) {
		if (!(mask >> k & 1)) continue;
		const float p = ((float)k + 0.5f) * 0.78539816f, x = cx - rx * cosf(p), y = cy + ry * sinf(p);
		bool see = x >= X_LOW && x <= X_MAX && y >= Y_LOW && y <= Y_HIGH;
		for (int i = 0; see && i < n_box; i++) see = !(x > box[i].x0 && x < box[i].x1 && y > box[i].y0 && y < box[i].y1);
		if (see) m |= (uint8_t)(1u << k);
	}
	if (m) out[n_out++] = (struct smw_shape){SMW_ELLIPSE, m, (uint8_t)part, {cx, cy, rx, ry}};
}

void smw_arc(float x, float y, float rx, float ry, uint8_t mask, int part) { ellipse(px(x), py(y), rx * SMW_U, ry * SMW_U, mask, part); }

void smw_hide(float x0, float y0, float x1, float y1)
{
	if (n_box >= BOXES || x1 < 0.0f || x0 > 256.0f) return;
	box[n_box].x0 = px(x0); box[n_box].x1 = px(x1);
	box[n_box].y0 = py(y1); box[n_box++].y1 = py(y0);
}

/* ---- Text: the clock's own font, by a list of its own, as shapes */
#ifdef SMW_TEXT_LIST
struct scope_dl *SMW_TEXT_LIST(void);
#endif
float smw_text_w(const char *s, float h) { return scope_text_width(s, h * SMW_U) / SMW_U; }
void smw_text(const char *s, float x, float y, float h, int part)
{
#ifdef SMW_TEXT_LIST   /* the Pico: a list of the beam's that is free */
	struct scope_dl *const dl = SMW_TEXT_LIST();
#else
	static struct scope_dl own, *const dl = &own;
#endif
	scope_dl_begin(dl, 0.0f, 0.0f);
	scope_dl_round(dl, 0.0f);
	scope_dl_gain(dl, 0.5f, 0.5f);
	scope_text(dl, s, px(x), py(y), h * SMW_U);
	for (int i = 0; i < dl->n; i++) {
		const struct scope_orbit *o = &dl->items[i];
		const int sel = SCOPE_MUX_SEL(o->mux);
		float cx, cy, rx, ry;
		scope_orbit_shape(dl, o, &cx, &cy, &rx, &ry);
		if (!o->mask) continue;
		if (sel == SCOPE_MUX_COS) { ellipse(cx, cy, rx, ry, o->mask, part); continue; }
		const float up = sel == SCOPE_MUX_NSIN ? -ry : sel == SCOPE_MUX_SIN ? ry : 0.0f;
		float a = 0.0f, b = 1.0f;
		if (within(cx - rx, cy - up, 2.0f * rx, 2.0f * up, X_LOW, X_MAX, Y_LOW, Y_HIGH, &a, &b)) shown(cx - rx, cy - up, 2.0f * rx, 2.0f * up, a, b, 0, part);
	}
}
void smw_text_l(const char *s, float x, float y, float h, int part) { smw_text(s, x + 0.5f * smw_text_w(s, h), y, h, part); }

/* ---- Strokes from pixels */
static uint32_t *B;
static int BW, BH;   /* words a row, rows */
static inline unsigned get(int x, int y) { return x < 0 || y < 0 || x >= 32 * BW || y >= BH ? 0u : B[y * BW + (x >> 5)] >> (x & 31) & 1u; }
static inline void clear(int x, int y) { B[y * BW + (x >> 5)] &= ~(1u << (x & 31)); }

/* What is dark all over, wider than an outline: only its rim is left */
static void hollow(void)
{
	static uint32_t was[5][SMW_BITS_W / 32];
	const size_t row = 4 * (size_t)BW;
	memset(was, 0, sizeof was);
	for (int y = -2; y < BH; y++) {   /* was: the rows y - 2 to y + 2 as they were */
		memmove(was[0], was[1], sizeof was - sizeof was[0]);
		if (y + 2 < BH) memcpy(was[4], B + (y + 2) * BW, row); else memset(was[4], 0, row);
		if (y < 0) continue;
		for (int w = 0; w < BW; w++) {
			uint32_t all = B[y * BW + w];
			if (!all) continue;
			for (int j = 0; j < 5; j++) {
				const uint32_t r = was[j][w], a = w ? was[j][w - 1] : 0, b = w + 1 < BW ? was[j][w + 1] : 0;
				all &= r & (r << 1 | a >> 31) & (r << 2 | a >> 30) & (r >> 1 | b << 31) & (r >> 2 | b << 30);
			}
			B[y * BW + w] &= ~all;
		}
	}
}

/* Zhang and Suen's thinning: lines two or three pixels thick become one */
static void thin(void)
{
	static uint32_t gone[2][SMW_BITS_W / 32];   /* a row's, written once the row below was looked at */
	for (int round = 0; round < 6; round++) {
		bool any = false;
		for (int pass = 0; pass < 2; pass++) {
			memset(gone, 0, sizeof gone);
			for (int y = 0; y <= BH; y++) {
				uint32_t *now = gone[y & 1], *last = gone[~y & 1];
				memset(now, 0, 4 * (size_t)BW);
				if (y < BH) for (int w = 0; w < BW; w++) {
					uint32_t r = B[y * BW + w];
					while (r) {
						const int x = 32 * w + __builtin_ctz(r);
						r &= r - 1;
						/* round it from the top, clockwise */
						const unsigned p = get(x, y - 1) | get(x + 1, y - 1) << 1 | get(x + 1, y) << 2 | get(x + 1, y + 1) << 3
							| get(x, y + 1) << 4 | get(x - 1, y + 1) << 5 | get(x - 1, y) << 6 | get(x - 1, y - 1) << 7;
						const int n = __builtin_popcount(p);
						if (n < 2 || n > 6 || __builtin_popcount(~p & (p >> 1 | p << 7) & 0xFF) != 1) continue;
						if (pass ? (p & 0x45) == 0x45 || (p & 0x51) == 0x51 : (p & 0x15) == 0x15 || (p & 0x54) == 0x54) continue;
						now[w] |= 1u << (x & 31);
						any = true;
					}
				}
				if (y > 0) for (int w = 0; w < BW; w++) B[(y - 1) * BW + w] &= ~last[w];
			}
		}
		if (!any) return;
	}
}

#define PATH 1200
static struct { int16_t x, y; } p[PATH];
static struct smw_seg *seg;
static int n_seg, max_seg;

static void straight(int a, int b, float tol, int depth)
{
	const float dx = (float)(p[b].x - p[a].x), dy = (float)(p[b].y - p[a].y), l = sqrtf(dx * dx + dy * dy);
	float far = tol;
	int k = -1;
	for (int i = a + 1; i < b; i++) {
		const float ex = (float)(p[i].x - p[a].x), ey = (float)(p[i].y - p[a].y), d = l > 0.5f ? fabsf(ex * dy - ey * dx) / l : sqrtf(ex * ex + ey * ey);
		if (d > far) { far = d; k = i; }
	}
	if (k >= 0 && depth < 24) {
		straight(a, k, tol, depth + 1);
		straight(k, b, tol, depth + 1);
	} else if (n_seg < max_seg) seg[n_seg++] = (struct smw_seg){(int16_t)(2 * p[a].x + 1), (int16_t)(2 * p[a].y + 1), (int16_t)(2 * p[b].x + 1), (int16_t)(2 * p[b].y + 1)};
}

int smw_trace(uint32_t *bits, int words, int h, float tol, int least, struct smw_seg *o, int max)
{
	static const int8_t dx[8] = {0, 1, 0, -1, 1, 1, -1, -1}, dy[8] = {-1, 0, 1, 0, -1, 1, 1, -1};
	B = bits; BW = words; BH = h;
	seg = o; n_seg = 0; max_seg = max;
	hollow();
	thin();
	/* first from the lines' ends, then the closed ones */
	for (int loops = 0; loops < 2; loops++) for (int y = 0; y < h; y++) for (int w = 0; w < words; w++) {
		for (uint32_t r; (r = B[y * words + w]);) {
			int x = -1, u = y, n = 0, d = -1;
			for (; r; r &= r - 1) {
				const int c = 32 * w + __builtin_ctz(r);
				int near = 0;
				for (int k = 0; k < 8; k++) near += (int)get(c + dx[k], y + dy[k]);
				if (loops || near < 2) { x = c; break; }
			}
			if (x < 0) break;
			const int x0 = x, y0 = y;
			for (;;) {
				if (n < PATH - 1) { p[n].x = (int16_t)x; p[n++].y = (int16_t)u; }
				clear(x, u);
				int best = -1, most = -99;
				for (int k = 0; k < 8; k++) {   /* straight on, if it can */
					if (!get(x + dx[k], u + dy[k])) continue;
					const int s = d < 0 ? 0 : 2 * (dx[k] * dx[d] + dy[k] * dy[d]) + (k < 4);
					if (s > most) { most = s; best = k; }
				}
				if (best < 0) break;
				d = best;
				x += dx[d]; u += dy[d];
			}
			if (n >= least) {
				if (n > 5 && abs(x - x0) < 2 && abs(u - y0) < 2) { p[n].x = (int16_t)x0; p[n++].y = (int16_t)y0; }   /* round */
				straight(0, n - 1, tol, 0);
			}
		}
	}
	return n_seg;
}
