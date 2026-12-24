/* F-Zero as strokes, see fzlines.h */
#include "fzdraw.h"
#include "fzlines.h"

#include <math.h>
#include <string.h>

#define NX 1024          /* tiles */
#define NY 512
#define TILE 8.0f

/* ---- The map: 32 x 16 panels ($B0 points to their numbers, in bank 7F) of 16 rows ($7F5000) of 16 blocks of 2 x 2 tiles */
static unsigned w16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

uint8_t fz_tile(const uint8_t *ram, int x, int y)
{
	const uint8_t *b = ram + 0x10000;
	x &= 0x1FFF;
	y &= 0xFFF;
	const unsigned panel = b[(w16(ram + 0xB0) + 32u * (unsigned)(y >> 8) + (unsigned)(x >> 8)) & 0xFFFF];
	const unsigned row = w16(b + 0x5000 + 32 * panel + 2 * (y >> 4 & 15));
	const unsigned block = w16(b + ((row + 2u * (unsigned)(x >> 4 & 15)) & 0xFFFE));
	return b[(block + (unsigned)((y >> 3 & 1) << 1 | (x >> 3 & 1))) & 0xFFFF];
}

/* What a tile is to the cars ($8E3C, $039187): up to 68 the lamps' outer half and up to 81 the wall, 82 to 99 the
 * lamps' inner half, then the road with what is on it, from D0 on the world outside. A5 is a hole */
static uint8_t kinds[256];
static void know(void)
{
	if (kinds[0x9A]) return;
	for (int t = 0x82; t < 0xD0; t++) kinds[t] = 1;
#define ARE(a, b, k) for (int t = a; t <= b; t++) kinds[t] = (uint8_t)(1 | (k) << 1)
	ARE(0x9B, 0x9B, FZ_START);
	ARE(0xA7, 0xAF, FZ_ROUGH);
	ARE(0xB0, 0xB8, FZ_ICE);
	ARE(0xB9, 0xB9, FZ_PIT);
	ARE(0xBA, 0xBF, FZ_JUMP);
	ARE(0xC3, 0xC7, FZ_DASH);
	ARE(0xC8, 0xCB, FZ_MINE);
#undef ARE
	kinds[0xA5] = FZ_HOLE << 1;
}

static uint8_t grid[NY][NX];   /* the kinds of the whole map (the Pico will have its tracks traced beforehand) */
static uint8_t used[NY + 1][NX + 1];

static uint8_t at(int x, int y) { return x < 0 || y < 0 || x >= NX || y >= NY ? 0 : grid[y][x]; }
static bool in(int kind, int x, int y) { const uint8_t k = at(x, y); return kind == FZ_EDGE ? k & 1 : k >> 1 == kind; }
static float field(int kind, int x, int y)
{
	if (kind != FZ_EDGE && kind != FZ_ROUGH && kind != FZ_ICE && kind != FZ_PIT) return in(kind, x, y) ? 1.0f : 0.0f;
	static const float w[3] = {0.25f, 0.5f, 0.25f};   /* smoothed: diagonal edges come out straight */
	float s = 0.0f;
	for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (in(kind, x + i, y + j)) s += w[i + 1] * w[j + 1];
	return s;
}

#define PATH 12000
static float px[PATH], py[PATH];
static uint8_t keep[PATH];

/* Ramer-Douglas-Peucker, in place; returns how many stay */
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

static bool add(struct fz_track *t, int kind, int n)
{
	if (t->n >= FZ_LINES || t->verts + n > FZ_VERTS) return false;
	float x0 = px[0], x1 = px[0], y0 = py[0], y1 = py[0];
	for (int i = 0; i < n; i++) {
		t->x[t->verts + i] = px[i];
		t->y[t->verts + i] = py[i];
		x0 = fminf(x0, px[i]); x1 = fmaxf(x1, px[i]);
		y0 = fminf(y0, py[i]); y1 = fmaxf(y1, py[i]);
	}
	t->line[t->n].from = t->verts;
	t->line[t->n].n = (uint16_t)n;
	t->line[t->n].kind = (uint8_t)kind;
	t->line[t->n].x0 = (int16_t)x0; t->line[t->n].x1 = (int16_t)x1;
	t->line[t->n].y0 = (int16_t)y0; t->line[t->n++].y1 = (int16_t)y1;
	t->verts = (uint16_t)(t->verts + n);
	return true;
}

/* Marching squares between the tiles' middles, the inside on the right hand; as Mario Kart's (smklines.c) */
static void corners(int kind, int cx, int cy, float c[4])
{
	c[0] = field(kind, cx - 1, cy - 1);
	c[1] = field(kind, cx, cy - 1);
	c[2] = field(kind, cx, cy);
	c[3] = field(kind, cx - 1, cy);
}

/* From the side a line comes in by to the one it leaves by: the next, round the inside corners, that goes from
 * inside to outside */
static int leave(const float c[4], int in_by)
{
	for (int k = 1; k < 4; k++) {
		const int s = (in_by + k) & 3;
		if (c[s] >= 0.5f && c[(s + 1) & 3] < 0.5f) return s;
	}
	return -1;
}

static bool contours(struct fz_track *t, int kind)
{
	static bool any[NY + 2][NX / 32 + 1];
	bool ok = true;

	memset(used, 0, sizeof used);
	memset(any, 0, sizeof any);
	for (int y = 0; y < NY; y++) for (int x = 0; x < NX; x++) if (in(kind, x, y)) any[y + 1][x / 32] = true;
	for (int cy = 0; cy <= NY; cy++) for (int cx = 0; cx <= NX; cx++) {
		const int b = cx / 32;
		if (!(any[cy][b] || any[cy + 1][b] || (cy && any[cy - 1][b]) || (cx % 32 < 2 && b && (any[cy][b - 1] || any[cy + 1][b - 1] || (cy && any[cy - 1][b - 1]))) || cx % 32 > 29)) continue;
		for (int side = 0; side < 4; side++) {
			float c[4];
			corners(kind, cx, cy, c);
			if (!(c[side] < 0.5f && c[(side + 1) & 3] >= 0.5f) || used[cy][cx] >> side & 1) continue;
			int x = cx, y = cy, s = side, n = 0;
			for (;;) {
				if (used[y][x] >> s & 1) break;   /* round */
				used[y][x] |= (uint8_t)(1u << s);
				corners(kind, x, y, c);
				const float f = (0.5f - c[s]) / (c[(s + 1) & 3] - c[s]), l = ((float)x - 0.5f) * TILE, u = ((float)y - 0.5f) * TILE;
				if (n < PATH - 2) {
					px[n] = s == 0 ? l + f * TILE : s == 1 ? l + TILE : s == 2 ? l + TILE - f * TILE : l;
					py[n++] = s == 0 ? u : s == 1 ? u + f * TILE : s == 2 ? u + TILE : u + TILE - f * TILE;
				}
				const int o = leave(c, s);
				if (o < 0) break;
				x += o == 1 ? 1 : o == 3 ? -1 : 0;
				y += o == 2 ? 1 : o == 0 ? -1 : 0;
				s = (o + 2) & 3;
				if (x < 0 || y < 0 || x > NX || y > NY) break;
			}
			if (n < 4) continue;
			px[n] = px[0]; py[n] = py[0]; n++;
			n = thin(n, kind == FZ_EDGE ? 3.0f : kind == FZ_PIT ? 8.0f : 4.0f);
			if (n >= 3) ok &= add(t, kind, n);
		}
	}
	return ok;
}

/* Tiles that touch, as their common box: the plates, the arrows, the mines, the start line */
static bool boxes(struct fz_track *t, int kind)
{
	static struct { int16_t x, y; } todo[2048];
	bool ok = true;
	memset(used, 0, sizeof used);
	for (int y = 0; y < NY; y++) for (int x = 0; x < NX; x++) {
		if (!in(kind, x, y) || used[y][x]) continue;
		int x0 = x, x1 = x, y1 = y, n = 1;
		todo[0].x = (int16_t)x; todo[0].y = (int16_t)y;
		used[y][x] = 1;
		while (n) {
			const int u = todo[--n].x, v = todo[n].y;
			if (u < x0) x0 = u;
			if (u > x1) x1 = u;
			if (v > y1) y1 = v;
			for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++)
				if (n < 2048 && in(kind, u + i, v + j) && !used[v + j][u + i]) {
					used[v + j][u + i] = 1;
					todo[n].x = (int16_t)(u + i); todo[n++].y = (int16_t)(v + j);
				}
		}
		const float l = TILE * (float)x0, r = TILE * (float)(x1 + 1), u = TILE * (float)y, d = TILE * (float)(y1 + 1);
		px[0] = l; py[0] = u; px[1] = r; py[1] = u; px[2] = r; py[2] = d; px[3] = l; py[3] = d; px[4] = l; py[4] = u;
		ok &= add(t, kind, 5);
	}
	return ok;
}

bool fz_trace(struct fz_track *t, const uint8_t *ram)
{
	bool ok = true;
	know();
	for (int y = 0; y < NY; y++) for (int x = 0; x < NX; x++) grid[y][x] = kinds[fz_tile(ram, 8 * x, 8 * y)];
	/* Mute City below uses 9E, too, in single columns: on a road it has a neighbour both ways */
	for (int y = 0; y < NY; y++) for (int x = 0; x < NX; x++)
		if (grid[y][x] && fz_tile(ram, 8 * x, 8 * y) == 0x9E && !((at(x - 1, y) | at(x + 1, y)) & 1 && (at(x, y - 1) | at(x, y + 1)) & 1)) grid[y][x] = 0;
	t->n = t->verts = 0;
	for (int k = 0; k < FZ_KINDS; k++) ok &= k == FZ_JUMP || k == FZ_DASH || k == FZ_MINE || k == FZ_START ? boxes(t, k) : contours(t, k);
	return ok;
}

/* ---- The race, from the RAM */
void fz_race(struct fz_race *r, const uint8_t *ram, const uint16_t *color)
{
	/* The sprites' palettes 4 to 7 are blue, green, gold and pink, but a practice rival in the player's own car gets
	 * another's place with its colours: so by the colours, against the player's */
	static const uint8_t type[8] = {FZ_DRONE, FZ_DRONE, FZ_DRONE, FZ_DRONE, FZ_FALCON, FZ_GOOSE, FZ_FOX, FZ_STINGRAY};
	const int own = ram[0xC41] >> 1 & 7;
	for (int i = 0; i < FZ_CARS; i++) {
#define W(o) ((int)w16(ram + (o) + 2 * i))
		struct fz_car *c = &r->car[i];
		const int pal = W(0xC40) >> 9 & 7;
		const float lift = (float)W(0xBC0) / 256.0f - 6.0f;   /* on the ground 5 and 6 in turn */
		c->x = (float)W(0xB70) + (float)W(0xB80) / 65536.0f;
		c->y = (float)W(0xB90) + (float)W(0xBA0) / 65536.0f;
		c->z = lift > 0.0f ? lift : 0.0f;
		c->turn = (float)W(0xBD0) * (6.2831853f / 49152.0f);   /* $C000 a turn */
		c->type = i == 4 ? FZ_DRONE : i == 5 ? type[own] : !memcmp(color + 128 + 16 * pal, color + 128 + 16 * own, 32) ? type[own] : type[pal];
		/* It drifts: the way it goes ($0BE0) follows its nose; the game's sprite leans then */
		const float slide = (float)(int16_t)(W(0xBD0) - W(0xBE0)) * (6.2831853f / 49152.0f);
		c->lean = fabsf(slide) < 0.2f ? fmaxf(-0.4f, fminf(0.4f, 6.0f * slide)) : 0.0f;
		c->here = (W(0xB00) & (i == 5 ? 0xA0 : 0x80)) == 0x80;
#undef W
	}
	r->power = fminf(1.0f, (float)w16(ram + 0xC9) / 2048.0f);
	for (int i = 0; i < 3; i++) r->speed[i] = ram[0xA58 + i] % 10;
	r->time[0] = ram[0xC0] & 15;
	r->time[1] = ram[0xC1] >> 4; r->time[2] = ram[0xC1] & 15;
	r->time[3] = ram[0xC2] >> 4; r->time[4] = ram[0xC2] & 15;
	r->rank = ram[0xDC8];
	r->boosts = 0;
	for (int i = 44; i < 47; i++) {   /* the three S below: green when there is one. The sprites' table is in the RAM, too */
		const uint8_t *q = ram + 0x200 + 4 * i;
		r->boosts += q[1] < 0xE0 && q[2] == 0x5F && (q[3] & 0x0F) == 1;
	}
	r->lap = (uint8_t)(ram[0xF53] < 5 ? ram[0xF53] + 1 : 5);
	r->over = ram[0xF53] >= 5 && !(ram[0xB00] & 0x80);
	r->alone = ram[0x58] == 1;
	r->lost = ram[0x55] == 6;
	static uint8_t burst;
	burst = ram[0xB0A] & 0x20 ? (uint8_t)(burst < 255 ? burst + 1 : 255) : 0;
	r->burst = burst;
	r->course = ram[0x53];
	r->boost = ram[0xCF4] && r->car[0].here;   /* counts down from 255 */
	/* The glow in the jets is sprites, 60 on: three tiles in turn, then parked at 128, 128 */
	const uint8_t *jet = ram + 0x200 + 4 * 60;
	r->glow = !r->car[0].here || jet[1] >= 0xE0 || (jet[0] == 128 && jet[1] == 128) ? 0 : jet[2] == 98 ? 1 : jet[2] == 99 ? 2 : jet[2] == 114 ? 3 : 0;
	/* Sparks for as long as the power falls (every other frame), on the side where the barrier is */
	static unsigned had;
	static uint8_t rub;
	const unsigned now = w16(ram + 0xC9);
	rub = now < had ? 5 : rub ? (uint8_t)(rub - 1) : 0;
	had = now;
	r->spark = 0;
	if (rub && r->car[0].here) {
		const float c = cosf(r->car[0].turn), s = sinf(r->car[0].turn);
		r->spark = 2;
		for (int d = 8; d <= 24 && r->spark == 2; d += 8) for (int k = -1; k <= 1; k += 2)
			if (fz_tile(ram, (int)(r->car[0].x + (float)(k * d) * c), (int)(r->car[0].y + (float)(k * d) * s)) < 0x9A) r->spark = (int8_t)k;
	}
	r->frame++;
}

/* ---- The picture */
static struct fz_shape *out;
static int n_out, max_out;
static float X_MAX, Y_LOW, Y_HIGH, SX, SY, Y0;   /* the edges; picture units per screen pixel across and up; the pivot's height */

#define BOXES 32
static struct { float x0, x1, y0, y1; } box[BOXES];   /* what the cars drawn so far hide */
static int n_box;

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
	if ((b - a) * (fabsf(dx) + fabsf(dy)) < 0.003f || n_out >= max_out) return;
	out[n_out++] = (struct fz_shape){FZ_LINE, 0xFF, (uint8_t)part, {x1 + a * dx, y1 + a * dy, x1 + b * dx, y1 + b * dy}};
}

void fz_line(float x1, float y1, float x2, float y2, int part)
{
	float a = 0.0f, b = 1.0f;
	if (within(x1, y1, x2 - x1, y2 - y1, -X_MAX, X_MAX, Y_LOW, Y_HIGH, &a, &b)) shown(x1, y1, x2 - x1, y2 - y1, a, b, 0, part);
}

void fz_ellipse(float cx, float cy, float rx, float ry, uint8_t mask, int part)
{
	if (cx - rx < -X_MAX || cx + rx > X_MAX || cy - ry < Y_LOW || cy + ry > Y_HIGH || n_out >= max_out) return;
	for (int i = 0; i < n_box; i++) if (cx > box[i].x0 && cx < box[i].x1 && cy > box[i].y0 && cy < box[i].y1) return;
	out[n_out++] = (struct fz_shape){FZ_ELLIPSE, mask, (uint8_t)part, {cx, cy, rx, ry}};
}

void fz_hide(float x0, float x1, float y0, float y1)   /* nothing drawn later shows in there */
{
	if (n_box >= BOXES) return;
	box[n_box].x0 = x0; box[n_box].x1 = x1;
	box[n_box].y0 = y0; box[n_box++].y1 = y1;
}

void fz_begin(bool wide, struct fz_shape *o, int max)
{
	out = o;
	n_out = 0;
	max_out = max;
	X_MAX = 1.3f;
	Y_HIGH = wide ? 1.04f : 1.3f;
	Y_LOW = -Y_HIGH;
	SX = 1.3f / 128.0f;      /* the game's 256 pixels over the whole width */
	SY = 0.78f * SX;         /* flatter than the game: there the horizon is so high that a map has no place above it */
	Y0 = wide ? -0.62f : -0.58f;
	n_box = 0;
}
int fz_count(void) { return n_out; }

/* The camera: level, 62.5 map pixels above the road and as far behind the player, 140.5 screen pixels from eye to
 * screen; so a line y of the game's picture has the scale 16000 / 256 / (y - 35.5), its matrix for mode 7 */
#define HIGH 62.5f
#define BACK 62.5f
#define EYE 140.5f
#define NEAR 34.0f
#define FAR 900.0f     /* the game's own picture ends at 700 */
static float ex, ey, fx, fy;   /* the eye on the map, the way it looks */
struct cam { float d, h; };
static struct cam to_cam(float x, float y)
{
	const float dx = x - ex, dy = y - ey;
	return (struct cam){dx * fx + dy * fy, dy * fx - dx * fy};
}
static float sx(struct cam c) { return EYE * SX * c.h / c.d; }
static float sy(float d, float z) { return Y0 + SY * (EYE - EYE * (HIGH - z) / d); }   /* the pivot, at 62.5, is at Y0 */

static bool cut(struct cam *a, struct cam *b)   /* to what lies between NEAR and FAR */
{
	if ((a->d < NEAR && b->d < NEAR) || (a->d > FAR && b->d > FAR)) return false;
	const struct cam p = *a, q = *b;
#define AT(D) (struct cam){D, p.h + ((D) - p.d) / (q.d - p.d) * (q.h - p.h)}
	if (p.d < NEAR) *a = AT(NEAR); else if (p.d > FAR) *a = AT(FAR);
	if (q.d < NEAR) *b = AT(NEAR); else if (q.d > FAR) *b = AT(FAR);
#undef AT
	return true;
}

static void road(float x1, float y1, float x2, float y2, int part)
{
	struct cam a = to_cam(x1, y1), b = to_cam(x2, y2);
	if (cut(&a, &b)) fz_line(sx(a), sy(a.d, 0.0f), sx(b), sy(b.d, 0.0f), part);
}

static void flat(float x, float y, float r, int part)   /* a ring on the road */
{
	const struct cam c = to_cam(x, y);
	if (c.d < NEAR + r || c.d > FAR) return;
	const float top = sy(c.d + r, 0.0f), low = sy(c.d - r, 0.0f);
	fz_ellipse(sx(c), 0.5f * (top + low), EYE * SX * r / c.d, fmaxf(0.5f * (top - low), 0.003f), 0xFF, part);
}

/* ---- The cars: solids of flat sides, drawn from the side that is seen. Map pixels: x right, y forward, z up */
struct model {
	int8_t back, front, low, high, nose, tail, tip;   /* half widths, heights at the back and at the front, the ends */
	int8_t fin, fin_high;                              /* upright fins at the sides (Blue Falcon), 0: none */
	int8_t wing;                                       /* the bar above the back (Golden Fox) */
	int8_t dome;                                       /* the cockpit's half width */
	int8_t jets, jet[4][2], jet_r;                     /* half pixels */
};
static const struct model models[] = {
	[FZ_FALCON]   = {8, 4, 1, 7, 3, -8, 11, 10, 10, 0, 3, 4, {{-10, 10}, {10, 10}, {-10, 5}, {10, 5}}, 3},
	[FZ_FOX]      = {10, 4, 1, 7, 3, -8, 11, 0, 0, 14, 3, 4, {{-9, 5}, {-3, 5}, {3, 5}, {9, 5}}, 3},
	[FZ_GOOSE]    = {10, 7, 1, 8, 5, -8, 9, 0, 0, 0, 4, 3, {{-8, 5}, {8, 5}, {0, 13}, {0, 0}}, 4},
	[FZ_STINGRAY] = {11, 2, 1, 5, 2, -7, 13, 0, 0, 0, 3, 2, {{-7, 5}, {7, 5}, {0, 0}, {0, 0}}, 4},
	[FZ_DRONE]    = {8, 5, 1, 6, 3, -8, 9, 0, 0, 0, 0, 2, {{-6, 6}, {6, 6}, {0, 0}, {0, 0}}, 3},
};
/* From behind, by hand after the sprites: the game's pixels, 0, 0 the middle of the lower edge. Lines as x, y points
 * of the right half up to 99, mirrored; then the jets and the cockpit's arc (x, y, rx, ry, eighths), 99 ends */
static const int8_t behind_falcon[] = {
	21, 0, 21, 23, 99, 0, 3, 14, 3, 20, 10, 18, 20, 12, 21, 6, 23, 99, 99, 11, 14, 3, 3, 1, 11, 7, 3, 3, 1, 0, 22, 6, 5, 2, 99};
static const int8_t behind_fox[] = {
	0, 0, 21, 0, 21, 8, 16, 18, 8, 24, 0, 24, 99, 13, 15, 13, 28, 0, 28, 99, 0, 9, 14, 8, 17, 1, 99, 99, 4, 4, 3, 3, 1, 11, 4, 3, 3, 1, 99};
static const int8_t behind_goose[] = {
	0, 2, 10, 1, 17, 2, 21, 6, 21, 15, 17, 19, 11, 20, 5, 25, 0, 26, 99, 99, 7, 4, 4, 4, 1, 0, 15, 4, 4, 1, 99};
static const int8_t behind_stingray[] = {
	0, 4, 15, 4, 21, 7, 20, 12, 13, 19, 7, 23, 4, 28, 0, 28, 99, 0, 9, 0, 24, 99, 99, 6, 4, 4, 4, 1, 99};
static const int8_t behind_drone[] = {
	0, 1, 16, 1, 18, 8, 12, 15, 5, 19, 0, 19, 99, 99, 7, 6, 3, 3, 1, 99};
static const int8_t *const from_behind[] = {behind_falcon, behind_fox, behind_goose, behind_stingray, behind_drone};
/* What a car seen from behind has in front of its back: x, y forward, z up in the same pixels, lines as above; the
 * shoulder down to the nose, then the canopy, then fins. Only the player's own: the others are too small for it */
static const int8_t ahead_falcon[] = {18, 0, 20, 13, 24, 11, 6, 43, 5, 0, 45, 5, 99, 6, 0, 21, 5, 15, 19, 0, 27, 12, 99, 21, 0, 23, 21, 15, 10, 99, 99};
static const int8_t ahead_fox[] = {16, 0, 18, 12, 22, 11, 4, 44, 4, 0, 45, 4, 99, 8, 0, 24, 6, 15, 20, 0, 28, 11, 99, 99};
static const int8_t ahead_goose[] = {17, 0, 19, 18, 20, 14, 12, 37, 8, 0, 41, 8, 99, 5, 0, 25, 5, 13, 21, 0, 22, 15, 99, 99};
static const int8_t ahead_stingray[] = {13, 0, 19, 11, 20, 11, 2, 48, 4, 0, 48, 4, 99, 7, 0, 23, 5, 14, 17, 0, 26, 11, 99, 99};
static const int8_t *const ahead[] = {ahead_falcon, ahead_fox, ahead_goose, ahead_stingray, NULL};

/* A line without what lies inside a closed outline */
static void around(float x1, float y1, float x2, float y2, const float (*p)[2], int n, int part)
{
	float cuts[18] = {0.0f};
	int m = 1;
	for (int i = 0, j = n - 1; i < n && m < 17; j = i++) {
		const float ax = p[j][0], ay = p[j][1], bx = p[i][0] - ax, by = p[i][1] - ay, dx = x2 - x1, dy = y2 - y1, det = dx * by - dy * bx;
		if (fabsf(det) < 1e-9f) continue;
		const float t = ((ax - x1) * by - (ay - y1) * bx) / det, u = ((ax - x1) * dy - (ay - y1) * dx) / det;
		if (t <= 0.0f || t >= 1.0f || u < 0.0f || u > 1.0f) continue;
		int k = m++;
		for (; k > 1 && cuts[k - 1] > t; k--) cuts[k] = cuts[k - 1];
		cuts[k] = t;
	}
	cuts[m] = 1.0f;
	for (int k = 0; k < m; k++) {
		const float a = cuts[k], b = cuts[k + 1], x = x1 + 0.5f * (a + b) * (x2 - x1), y = y1 + 0.5f * (a + b) * (y2 - y1);
		bool in = false;
		for (int i = 0, j = n - 1; i < n; j = i++)
			if ((p[i][1] > y) != (p[j][1] > y) && x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
		if (!in) fz_line(x1 + a * (x2 - x1), y1 + a * (y2 - y1), x1 + b * (x2 - x1), y1 + b * (y2 - y1), part);
	}
}

static const uint8_t face[5][4] = {{0, 1, 2, 3}, {5, 4, 7, 6}, {1, 5, 6, 2}, {4, 0, 3, 7}, {3, 2, 6, 7}};   /* back, front, right, left, top */

static uint8_t glow;   /* fz_race's, for the player's car */

/* A car around cx, cy, a map pixel being unit wide, turned by rel from being seen from behind */
void fz_solid(int type, float cx, float cy, float unit, float rel, int part)
{
	const struct model *m = &models[type];
	const float px44 = 20.0f * unit / SX;   /* its width in the game's pixels */
	rel -= 6.2831853f * floorf(rel / 6.2831853f + 0.5f);
	const float cr = cosf(rel), sr = sinf(rel);
	const float up = 0.91f, lean = 0.42f;
#define PX(x, y) (cx + unit * ((x) * cr + (y) * sr))
#define PY(x, y, z) (cy + unit * (up * (z) + lean * ((y) * cr - (x) * sr)))
	if (fabsf(rel) < 0.6f) {   /* the usual view: the strokes by hand, turned a little */
		const float u = unit * 20.0f / 44.0f;
		const int8_t *q = from_behind[type];
		const bool deep = part == FZ_HERO && px44 > 14.0f && ahead[type];
		float rim[24][2];   /* the back's outline, right half and back along the left */
		int half = 0;
#define QX(x, y) (cx + u * ((x) * cr + 0.45f * (y) * sr))
#define QY(x, y) (cy + u * ((y) - 5.0f - 0.45f * (x) * sr))
		while (*q != 99) {
			/* its first line is the outline: the Falcon's is its second, after the fins */
			const bool outline = deep && !half && !(type == FZ_FALCON && q == from_behind[type]);
			for (const int8_t *k = q; outline && *k != 99 && half < 12; k += 2, half++) {
				rim[half][0] = QX(k[0], k[1]);
				rim[half][1] = QY(k[0], k[1]);
			}
			for (int i = 0; outline && i < half; i++) {
				const int8_t *k = q + 2 * (half - 1 - i);
				rim[half + i][0] = QX(-k[0], k[1]);
				rim[half + i][1] = QY(-k[0], k[1]);
			}
			for (; q[2] != 99; q += 2) for (int s = -1; s <= 1; s += 2) {
				const float a = (float)(s * q[0]), b = (float)(s * q[2]);
				if (s < 0 && !q[0] && !q[2]) continue;
				if (s < 0 && !(q[0] && q[2]) && q[1] == q[3]) continue;   /* across the middle: one stroke */
				if (!(q[0] && q[2]) && q[1] == q[3]) { const float e = fmaxf(fabsf(a), fabsf(b)); fz_line(QX(-e, q[1]), QY(-e, q[1]), QX(e, q[1]), QY(e, q[1]), part); }
				else fz_line(QX(a, q[1]), QY(a, q[1]), QX(b, q[3]), QY(b, q[3]), part);
			}
			q += 3;
		}
		if (deep) {   /* the camera looks down at 45 degrees: what is ahead is above */
#define AX(x, y) (cx + u * ((x) * cr + (y) * sr))
#define AY(x, y, z) (cy + u * ((z) - 5.0f + 0.85f * (y) * cr - 0.45f * (x) * sr))
			for (const int8_t *k = ahead[type]; *k != 99; k += 4) for (; k[3] != 99; k += 3) for (int s = -1; s <= 1; s += 2) {
				const float a = (float)(s * k[0]), b = (float)(s * k[3]);
				around(AX(a, k[1]), AY(a, k[1], k[2]), AX(b, k[4]), AY(b, k[4], k[5]), (const float (*)[2])rim, 2 * half, part);
			}
#undef AX
#undef AY
		}
		for (q++; *q != 99 && px44 > 14.0f; q += 5) for (int s = q[0] ? -1 : 1; s <= 1; s += 2) {
			const float a = (float)(s * q[0]);
			fz_ellipse(QX(a, q[1]), QY(a, q[1]), u * (float)q[2], u * (float)q[3], q[4] == 1 ? 0xFF : 0x0F, part);
			/* the throttle's glow: rings in the ring, as one bright spot; the flare hangs out below */
			static const float ring[4][3] = {{0}, {0.25f, 0.0f, 0.0f}, {0.3f, 0.7f, 0.0f}, {0.4f, 0.8f, 1.15f}};
			const float low = glow == 3 ? 3.0f : 0.0f;
			for (int i = 0; i < 3 && part == FZ_HERO && q[4] == 1 && ring[glow][i] > 0.0f; i++)
				fz_ellipse(QX(a, q[1] - low), QY(a, q[1] - low), u * (float)q[2] * ring[glow][i], u * ((float)q[3] + 0.3f * low) * ring[glow][i], 0xFF, part);
		}
#undef QX
#undef QY
		return;
	}
	const float b = m->back, f = m->front, l = m->low, h = m->high, n = m->nose, t = m->tail, e = m->tip;
	const float v[8][3] = {{-b, t, l}, {b, t, l}, {0.8f * b, t, h}, {-0.8f * b, t, h}, {-f, e, l}, {f, e, l}, {0.7f * f, e, n}, {-0.7f * f, e, n}};
	float x[8], y[8];
	uint8_t done[8] = {0};
	for (int i = 0; i < 8; i++) { x[i] = PX(v[i][0], v[i][1]); y[i] = PY(v[i][0], v[i][1], v[i][2]); }
	bool behind = false;
	for (int i = 0; i < 5; i++) {
		const uint8_t *q = face[i];
		if ((x[q[1]] - x[q[0]]) * (y[q[2]] - y[q[0]]) - (y[q[1]] - y[q[0]]) * (x[q[2]] - x[q[0]]) <= 0.0f) continue;
		if (!i) behind = true;
		for (int j = 0; j < 4; j++) {
			const int a = q[j], z = q[(j + 1) & 3];
			if (done[a] >> z & 1) continue;
			done[a] |= (uint8_t)(1u << z);
			done[z] |= (uint8_t)(1u << a);
			fz_line(x[a], y[a], x[z], y[z], part);
		}
	}
	const bool near = px44 > 14.0f;
	for (int s = -1; s <= 1 && m->fin; s += 2) {
		const float w = (float)(s * m->fin), a = t - 1.0f, z = t + 9.0f, g = m->fin_high;
		fz_line(PX(w, a), PY(w, a, 0.0f), PX(w, a), PY(w, a, g), part);
		if (!near) continue;
		fz_line(PX(w, a), PY(w, a, g), PX(w, z), PY(w, z, 0.6f * g), part);
		if ((float)s * sr < -0.15f) fz_line(PX(w, z), PY(w, z, 0.6f * g), PX(w, a), PY(w, a, 0.0f), part);
	}
	if (m->wing) {
		const float w = 0.6f * b, g = m->wing, a = t + 1.0f;
		for (int s = -1; s <= 1; s += 2) if (near) fz_line(PX((float)s * w, a), PY((float)s * w, a, h), PX((float)s * w, a), PY((float)s * w, a, g), part);
		fz_line(PX(-w, a), PY(-w, a, g), PX(w, a), PY(w, a, g), part);
	}
	if (m->dome && near) fz_ellipse(PX(0.0f, 0.0f), PY(0.0f, 0.0f, 0.72f * h), unit * (float)m->dome, unit * 3.2f, 0x0F, part);
	for (int i = 0; i < m->jets && behind && near; i++) {
		const float a = 0.5f * (float)m->jet[i][0], z = 0.5f * (float)m->jet[i][1], r = 0.5f * (float)m->jet_r * unit;
		fz_ellipse(PX(a, t), PY(a, t, z), r * fmaxf(0.3f, fabsf(cr)), r, 0xFF, part);
	}
#undef PX
#undef PY
}

static void car(const struct fz_car *k, bool hero)
{
	const struct model *m = &models[k->type];
	const struct cam c = to_cam(k->x, k->y);
	if (c.d < NEAR || c.d > FAR) return;
	const float unit = EYE * SX / c.d, cx = sx(c), cy = sy(c.d, k->z);
	const int part = hero ? FZ_HERO : FZ_OTHERS;
	if (cx < -X_MAX - 12.0f * unit || cx > X_MAX + 12.0f * unit) return;
	if (20.0f * EYE / c.d < 5.0f) { fz_ellipse(cx, cy + 4.0f * unit, 7.0f * unit, 4.0f * unit, 0xFF, part); return; }
	/* As the game's sprites: seen from 25 degrees above, not from the camera's 45, and without perspective */
	fz_solid(k->type, cx, cy, unit, k->turn - atan2f(fx, -fy) - 0.35f * atan2f(c.h, c.d) + (hero ? k->lean : 0.0f), part);
	if (k->z > 1.0f) flat(k->x, k->y, 8.0f, FZ_BACK);   /* in the air: its shadow */
	const float w = 0.95f * (float)(m->back > m->fin ? m->back : m->fin);
	fz_hide(cx - w * unit, cx + w * unit, cy - 2.5f * unit, cy + 7.0f * unit);
	if (hero) fz_hide(cx - 0.5f * w * unit, cx + 0.5f * w * unit, cy + 7.0f * unit, cy + 15.0f * unit);
}

/* A number from 0 to 1 that looks like chance, the same for the same a and b */
static float chance(unsigned a, unsigned b)
{
	unsigned h = a * 0x9E3779B1u ^ b * 0x85EBCA77u;
	h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
	return (float)(h & 1023u) / 1023.0f;
}

/* The boost's flames and the sparks at a barrier, at the player's car */
static void fire(const struct fz_race *r)
{
	const struct fz_car *me = &r->car[0];
	const struct cam c = to_cam(me->x, me->y);
	const float u = EYE * SX / c.d * 20.0f / 44.0f, cx = sx(c), cy = sy(c.d, me->z);
	if (r->boost) {
		const int8_t *q = from_behind[me->type];
		while (*q != 99) { while (*q != 99) q += 2; q++; }
		for (q++; *q != 99; q += 5) {
			if (q[4] != 1 || q[1] > 7) continue;   /* the lower jets */
			for (int s = q[0] ? -1 : 1; s <= 1; s += 2) {
				const float x = cx + u * (float)(s * q[0]), y = cy + u * ((float)q[1] - 5.0f), w = u * (float)q[2];
				const float len = u * (11.0f + 11.0f * chance(r->frame, (unsigned)(q[0] + s))), tip = x + u * 2.0f * (chance(r->frame, (unsigned)(q[0] + 7 * s)) - 0.5f);
				fz_line(x - w, y, tip, y - len, FZ_HERO);
				fz_line(tip, y - len, x + w, y, FZ_HERO);
			}
		}
	}
	for (unsigned i = 0; i < 7 && r->spark; i++) {   /* each flies for 8 frames, up and out from where it touches */
		const unsigned t = r->frame + 5u * i, one = t / 8u;
		const float age = (float)(t % 8u) / 8.0f, side = r->spark == 2 ? (i & 1 ? 1.0f : -1.0f) : (float)r->spark;
		const float vx = side * (4.0f + 30.0f * chance(one, i)), vy = 16.0f + 34.0f * chance(one, i + 50u);
#define FX(a) (cx + u * (side * 22.0f + vx * (a)))
#define FY(a) (cy + u * (2.0f + vy * (a) - 34.0f * (a) * (a)))
		fz_line(FX(age), FY(age), FX(age + 0.16f), FY(age + 0.16f), FZ_HERO);
#undef FX
#undef FY
	}
}

/* Where a line across an outline is inside: at `at` on the one axis (p), from and to on the other (q), in pairs */
static int inside(const float *p, const float *q, int n, float at, float *in, int max)
{
	int m = 0;
	for (int i = 0, j = n - 1; i < n; j = i++) {
		if ((p[i] > at) == (p[j] > at) || m >= max) continue;
		const float v = q[i] + (at - p[i]) / (p[j] - p[i]) * (q[j] - q[i]);
		int k = m++;
		for (; k > 0 && in[k - 1] > v; k--) in[k] = in[k - 1];
		in[k] = v;
	}
	return m & ~1;
}

/* Where the power comes back: rungs across, running forward. Rough ground: loose stones. Both only near by */
#define FILL 200.0f
static void charge(const struct fz_track *t, int i, unsigned frame)
{
	const int n = t->line[i].n;
	const float *x = t->x + t->line[i].from, *y = t->y + t->line[i].from;
	const bool up = t->line[i].y1 - t->line[i].y0 > t->line[i].x1 - t->line[i].x0;   /* runs along y */
	const float eye = up ? ey : ex, way = up ? fy : fx, low = up ? t->line[i].y0 : t->line[i].x0, end = up ? t->line[i].y1 : t->line[i].x1;
	const float move = (way < 0.0f ? -1.0f : 1.0f) * (float)(frame % 28u);
	for (float a = 28.0f * floorf((fmaxf(low, eye - FILL) - move) / 28.0f) + move; a < fminf(end, eye + FILL); a += 28.0f) {
		float in[8];
		const int m = inside(up ? y : x, up ? x : y, n, a, in, 8);
		for (int k = 0; k < m; k += 2) {
			const float mid = 0.5f * (in[k] + in[k + 1]);
			const struct cam c = up ? to_cam(mid, a) : to_cam(a, mid);
			if (c.d < NEAR || c.d > FILL) continue;
			if (up) road(in[k], a, in[k + 1], a, FZ_FIELD); else road(a, in[k], a, in[k + 1], FZ_FIELD);
		}
	}
}

static void stones(const struct fz_track *t, int i, int *left)
{
	const int n = t->line[i].n;
	const float *x = t->x + t->line[i].from, *y = t->y + t->line[i].from;
	const float x0 = fmaxf(t->line[i].x0, ex - FILL), x1 = fminf(t->line[i].x1, ex + FILL), y1 = fminf(t->line[i].y1, ey + FILL);
	for (int r = (int)floorf(fmaxf(t->line[i].y0, ey - FILL) / 16.0f); (float)r * 16.0f < y1 && *left > 0; r++) {
		float in[16];
		const float v = 16.0f * (float)r + 8.0f;
		const int m = inside(y, x, n, v, in, 16);
		for (int k = 0; k < m; k += 2) for (int q = (int)ceilf(fmaxf(in[k], x0) / 16.0f); (float)q * 16.0f < fminf(in[k + 1], x1) && *left > 0; q++) {
			const float a = chance((unsigned)q, (unsigned)r), b = chance((unsigned)q + 9999u, (unsigned)r);
			const float px1 = fminf(16.0f * (float)q + 10.0f * a, in[k + 1]), py1 = v + 10.0f * (b - 0.5f);
			const struct cam c = to_cam(px1, py1);
			if (a < 0.35f || c.d < NEAR + 4.0f || c.d > FILL || fabsf(c.h) > 0.95f * c.d) continue;
			const float w = 2.5f + 2.0f * b;   /* a stone: a short stroke, level on the screen */
			road(px1 + w * fy, py1 - w * fx, px1 - w * fy, py1 + w * fx, FZ_FIELD);
			--*left;
		}
	}
}

/* ---- What stands on the horizon: something else for each place, 48 fields around, the same at every lap */
enum { CITY, ISLES, DUNES, HILLS, PILLARS, HARBOUR, PYRAMIDS, TABLES };
static const uint8_t places[15] = {CITY, ISLES, DUNES, HILLS, PILLARS, CITY, HARBOUR, PYRAMIDS, CITY, CITY, CITY, HILLS, HARBOUR, PYRAMIDS, TABLES};
#define FIELDS 48
static void skyline(const struct fz_race *r, float hz, float high)
{
	const float step = 6.2831853f / FIELDS, look = r->car[0].turn / step;
	const int place = places[r->course % 15], first = (int)floorf(look - 6.0f);
	float last = 0.0f;
	for (int i = first; i <= first + 12; i++) {
		const unsigned f = (unsigned)(i + 4 * FIELDS) % FIELDS, seed = f + 100u * (unsigned)place;
		const float a = chance(seed, 1), b = chance(seed, 2);
		const float a0 = ((float)i - look) * step, a1 = a0 + step;
		if (a0 < -0.9f || a1 > 0.9f) { last = 0.0f; continue; }
		const float x0 = EYE * SX * tanf(a0), x1 = EYE * SX * tanf(a1), w = x1 - x0, mid = 0.5f * (x0 + x1);
#define UPTO(x, h) fz_line(x, hz, x, hz + high * (h), FZ_BACK)
#define ACROSS(x, y, h) fz_line(x, hz + high * (h), y, hz + high * (h), FZ_BACK)
		switch (place) {
		case CITY: {   /* roofs, one beside the other, now and then a gap or an aerial */
			const float h = a < 0.12f ? 0.0f : 0.2f + 0.6f * b;
			if (h != last) fz_line(x0, hz + high * last, x0, hz + high * h, FZ_BACK);
			if (h > 0.0f) ACROSS(x0, x1, h);
			if (b > 0.85f) fz_line(mid, hz + high * h, mid, hz + high * (h + 0.18f), FZ_BACK);
			last = h;
			break;
		}
		case ISLES:   /* low islands, clouds over them */
			if (a > 0.6f) fz_ellipse(mid, hz, 0.7f * w, 0.35f * high * (0.5f + b), 0x0F, FZ_BACK);
			else if (a < 0.25f) fz_ellipse(mid, hz + 0.75f * high, 0.45f * w, 0.18f * high, 0xFF, FZ_BACK);
			break;
		case DUNES:
			if (f & 1) fz_ellipse(mid, hz, w * (0.8f + 0.5f * a), high * (0.2f + 0.35f * b), 0x0F, FZ_BACK);
			break;
		case HILLS: {   /* a jagged ridge */
			const float h = 0.25f + 0.65f * a, n = 0.25f + 0.65f * chance((f + 1u) % FIELDS + 100u * (unsigned)place, 1);
			fz_line(x0, hz + high * h, x1, hz + high * n, FZ_BACK);
			break;
		}
		case PILLARS:
			if (a < 0.45f) break;
			UPTO(mid - 0.16f * w, 0.4f + 0.6f * b);
			UPTO(mid + 0.16f * w, 0.4f + 0.6f * b);
			fz_ellipse(mid, hz + high * (0.4f + 0.6f * b), 0.16f * w, 0.10f * high, 0x0F, FZ_BACK);
			break;
		case HARBOUR:   /* masts and cranes */
			if (a < 0.4f) break;
			UPTO(mid, 0.4f + 0.6f * b);
			if (a > 0.7f) fz_line(mid, hz + high * (0.4f + 0.6f * b), mid + (b > 0.5f ? 0.6f : -0.6f) * w, hz + 0.3f * high, FZ_BACK);
			break;
		case PYRAMIDS:
			if (a < 0.6f) break;
			fz_line(mid - 0.7f * w, hz, mid, hz + high * (0.4f + 0.5f * b), FZ_BACK);
			fz_line(mid, hz + high * (0.4f + 0.5f * b), mid + 0.7f * w, hz, FZ_BACK);
			break;
		default:   /* a slab on feet */
			if (f % 6u > 3u) break;
			ACROSS(x0, x1, 0.75f);
			ACROSS(x0, x1, 0.95f);
			UPTO(mid, 0.75f);
			if (f % 6u == 0u) fz_line(x0, hz + 0.75f * high, x0, hz + 0.95f * high, FZ_BACK);
			if (f % 6u == 3u) fz_line(x1, hz + 0.75f * high, x1, hz + 0.95f * high, FZ_BACK);
		}
#undef UPTO
#undef ACROSS
	}
}

/* ---- Digits */
static void number(int d, float x, float y, float h, int part)
{
	/* seven strokes: top, upper right, lower right, bottom, lower left, upper left, middle */
	static const uint8_t on[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
	const float w = 0.5f * h;
	const float s[7][4] = {{0, h, w, h}, {w, h, w, w}, {w, w, w, 0}, {0, 0, w, 0}, {0, w, 0, 0}, {0, h, 0, w}, {0, w, w, w}};
	for (int i = 0; i < 7; i++) {
		if (!(on[d % 10] >> i & 1)) continue;
		float x2 = s[i][2], y2 = s[i][3];
		/* one stroke where two follow each other: orbits are dear */
		if ((i == 1 && on[d % 10] >> 2 & 1)) y2 = 0.0f;
		if (i == 2 && on[d % 10] >> 1 & 1) continue;
		if (i == 5 && on[d % 10] >> 4 & 1) y2 = 0.0f;
		if (i == 4 && on[d % 10] >> 5 & 1) continue;
		fz_line(x + s[i][0], y + s[i][1], x + x2, y + y2, part);
	}
}

/* The course from above, as wide or as high as there is room, its middle at x 0, with the cars' places */
void fz_map(const struct fz_track *t, const struct fz_race *r, float low, float width, float room, int part)
{
	const struct fz_car *me = &r->car[0];
	/* the piece of road the player is on, or was last: its edges by their box, the largest that contains the car */
	static int16_t bx0, bx1, by0, by1;
	int best = -1, area = 0;
	for (int i = 0; i < t->n; i++) {
		if (t->line[i].kind != FZ_EDGE) continue;
		const int a = (t->line[i].x1 - t->line[i].x0) / 8 * ((t->line[i].y1 - t->line[i].y0) / 8);
		if (me->x > (float)t->line[i].x0 && me->x < (float)t->line[i].x1 && me->y > (float)t->line[i].y0 && me->y < (float)t->line[i].y1 && a > area) { best = i; area = a; }
	}
	if (best >= 0) { bx0 = t->line[best].x0; bx1 = t->line[best].x1; by0 = t->line[best].y0; by1 = t->line[best].y1; }
	const float mw = (float)(bx1 - bx0), mh = (float)(by1 - by0);
	if (mw <= 0.0f || mh <= 0.0f) return;
	const float s = fminf(width / mw, room / mh), x0 = -0.5f * s * mw, y0 = low + 0.5f * (room + s * mh);
	for (int i = 0; i < t->n; i++) {
		if (t->line[i].kind != FZ_EDGE || t->line[i].x0 < bx0 || t->line[i].x1 > bx1 || t->line[i].y0 < by0 || t->line[i].y1 > by1) continue;
		if (t->line[i].x1 - t->line[i].x0 < 600 && t->line[i].y1 - t->line[i].y0 < 600) continue;
		const float *x = t->x + t->line[i].from, *y = t->y + t->line[i].from;
		for (int j = 1, k = 0; j < t->line[i].n; j++) {
			if (j < t->line[i].n - 1 && s * (fabsf(x[j] - x[k]) + fabsf(y[j] - y[k])) < 0.03f) continue;
			fz_line(x0 + s * (x[k] - (float)bx0), y0 - s * (y[k] - (float)by0), x0 + s * (x[j] - (float)bx0), y0 - s * (y[j] - (float)by0), part);
			k = j;
		}
	}
	for (int i = FZ_CARS - 1; i >= 0; i--) if (r->car[i].here) {
		const bool hero = !i || i == 5;
		const float q = hero ? 0.020f : 0.010f;
		fz_ellipse(x0 + s * (r->car[i].x - (float)bx0), y0 - s * (r->car[i].y - (float)by0), q, q, 0xFF, hero ? FZ_HERO : FZ_OTHERS);
	}
}

void fz_view(const struct fz_track *t, const struct fz_race *r, bool wide)
{
	const struct fz_car *me = &r->car[0];
	fx = sinf(me->turn);
	fy = -cosf(me->turn);
	ex = me->x - BACK * fx;
	ey = me->y - BACK * fy;

	if (r->car[0].here) fire(r);
	/* The cars from the nearest on: each hides what comes after it */
	unsigned left = 0;
	for (int i = 0; i < FZ_CARS; i++) if (r->car[i].here) left |= 1u << i;
	while (left) {
		int near = -1;
		float d = 0.0f;
		for (int i = 0; i < FZ_CARS; i++) {
			const float e = to_cam(r->car[i].x, r->car[i].y).d;
			if (left >> i & 1 && (near < 0 || e < d)) { near = i; d = e; }
		}
		left &= ~(1u << near);
		if (d < BACK - 12.0f) continue;   /* behind the player: it would cover the picture's front */
		glow = near ? 0 : r->glow;
		car(&r->car[near], !near || near == 5);
		glow = 0;
	}

	int loose = 30;   /* stones a frame */
	for (int i = 0; i < t->n; i++) {
		const int kind = t->line[i].kind, n = t->line[i].n;
		const float *x = t->x + t->line[i].from, *y = t->y + t->line[i].from;
		if ((float)t->line[i].x0 > ex + FAR || (float)t->line[i].x1 < ex - FAR || (float)t->line[i].y0 > ey + FAR || (float)t->line[i].y1 < ey - FAR) continue;
		const struct cam mid = to_cam(0.5f * (x[0] + x[2 % n]), 0.5f * (y[0] + y[2 % n]));
		switch (kind) {
		case FZ_MINE:
			flat(0.5f * (x[0] + x[2]), 0.5f * (y[0] + y[2]), 5.0f, FZ_FIELD);
			break;
		case FZ_START:
			for (int j = 0; j < 4; j++) road(x[j], y[j], x[j + 1], y[j + 1], FZ_FIELD);
			if (mid.d > NEAR && mid.d < 260.0f) {
				const bool up = y[2] - y[0] > x[1] - x[0];
				const float len = up ? y[2] - y[0] : x[1] - x[0];
				for (float a = 16.0f; a < len; a += 16.0f) {
					if (up) road(x[0], y[0] + a, x[1], y[0] + a, FZ_FIELD); else road(x[0] + a, y[0], x[0] + a, y[2], FZ_FIELD);
				}
			}
			break;
		case FZ_JUMP: case FZ_DASH: {   /* the frame, near by a zigzag along it */
			for (int j = 0; j < 4; j++) road(x[j], y[j], x[j + 1], y[j + 1], FZ_FIELD);
			if (mid.d < NEAR || mid.d > 300.0f) break;
			const bool up = y[2] - y[0] > x[1] - x[0];
			const float len = up ? y[2] - y[0] : x[1] - x[0], w = up ? x[1] - x[0] : y[2] - y[0];
			const int m = (int)(len / 16.0f + 0.5f);
			for (int j = 0; j < m; j++) {
				const float a = len * (float)j / (float)m, b = len * (float)(j + 1) / (float)m, p = j & 1 ? w : 0.0f, q = w - p;
				if (up) road(x[0] + p, y[0] + a, x[0] + q, y[0] + b, FZ_FIELD); else road(x[0] + a, y[0] + p, x[0] + b, y[0] + q, FZ_FIELD);
			}
			break;
		}
		default: {
			const int part = kind == FZ_EDGE || kind == FZ_HOLE || kind == FZ_PIT ? FZ_FIELD : FZ_BACK;
			float way = 0.0f;   /* along the edge, for the lamps */
			for (int j = 1; j < n; j++) {
				const float dx = x[j] - x[j - 1], dy = y[j] - y[j - 1], len = sqrtf(dx * dx + dy * dy);
				road(x[j - 1], y[j - 1], x[j], y[j], part);
				if (kind == FZ_EDGE) {   /* a lamp each 32 pixels, just outside */
					for (float a = 32.0f * ceilf(way / 32.0f) - way; a < len; a += 32.0f) {
						const float lx = x[j - 1] + a / len * dx, ly = y[j - 1] + a / len * dy;
						const struct cam c = to_cam(lx, ly);
						if (c.d > NEAR + 8.0f && c.d < 420.0f && fabsf(c.h) < c.d * 1.0f) flat(lx - 7.0f * dy / len, ly + 7.0f * dx / len, 6.0f, c.d < 200.0f ? FZ_FIELD : FZ_BACK);
					}
					way += len;
				}
			}
			if (kind == FZ_PIT) charge(t, i, r->frame);
			if (kind == FZ_ROUGH) stones(t, i, &loose);
		}
		}
	}

	/* The car breaks: splinters, in the picture where it was, though the camera goes on */
	const struct cam at = to_cam(me->x, me->y);
	if (r->burst && r->burst < 45 && !r->lost) {
		const float unit = EYE * SX / at.d, far = (float)r->burst / 45.0f, a = 60.0f * unit * far * (2.0f - far), len = 14.0f * unit * (1.0f - far);
		for (int i = 0; i < 14; i++) {
			const float w = 0.45f * (float)i + 0.2f, q = a * (i % 3 ? 1.0f : 0.6f), c = cosf(w), v = sinf(w), x = sx(at), y = sy(at.d, 6.0f);
			fz_line(x + q * c, y + q * v, x + (q + len) * c, y + (q + len) * v, FZ_HERO);
		}
	}

	/* The horizon, and above it: the map with the cars' places, the speed, the time, the place, the power */
	n_box = 0;
	const float hz = Y0 + SY * EYE;
	fz_line(-X_MAX, hz, X_MAX, hz, FZ_BACK);
	const float high = wide ? 0.12f : 0.06f, up = hz + (wide ? 0.07f : 0.0f);   /* the skyline's height; what stands above it */
	skyline(r, hz, high);
	fz_map(t, r, hz + high + 0.015f, 0.95f, wide ? Y_HIGH - hz - high - 0.03f : 0.44f, FZ_BACK);
	const float xl = wide ? -1.24f : -0.98f, xr = wide ? 0.62f : 0.60f;
	if (r->rank >= 1 && r->rank <= 20 && !r->alone) {   /* left: the place */
		const float x = wide ? xl : -0.89f, y = up + (wide ? 0.24f : 0.20f), h = wide ? 0.22f : 0.17f;   /* round: inside the edge */
		if (r->rank > 9) number(r->rank / 10, x, y, h, FZ_OTHERS);
		number(r->rank % 10, x + (r->rank > 9 ? 0.72f * h : 0.0f), y, h, FZ_OTHERS);
	}
	for (int i = 0, z = 1; i < 3; i++) {   /* right: the speed, below it the time */
		z = z && !r->speed[i] && i < 2;
		if (!z) number(r->speed[i], xr + 0.12f * (float)i - (wide ? 0.0f : 0.04f), up + (wide ? 0.26f : 0.215f), 0.17f, FZ_OTHERS);
	}
	for (int i = 0; i < 5; i++) number(r->time[i], xr + 0.075f * (float)i + (i > 2 ? 0.10f : i ? 0.05f : 0.0f), up + 0.07f, 0.09f, FZ_FIELD);
	/* beside the place: which lap of the five, and a mark for each boost */
	const float xb = xl + (r->alone && wide ? 0.0f : 0.33f), yb = up + (wide ? 0.39f : 0.15f);   /* round: no room above */
	number(r->lap, xb, up + 0.24f, 0.10f, FZ_OTHERS);
	fz_line(xb + 0.07f, up + 0.23f, xb + 0.12f, up + 0.35f, FZ_BACK);
	number(5, xb + 0.14f, up + 0.24f, 0.10f, FZ_BACK);
	for (int i = 0; i < r->boosts; i++) for (int k = 0; k < 2; k++)
		fz_line(xb + 0.07f * (float)i + (k ? 0.05f : 0.0f), yb, xb + 0.07f * (float)i + 0.025f, yb + 0.06f, FZ_HERO);
	if (r->over && !r->alone && r->rank <= 20) {   /* past the finish: the place, large */
		if (r->rank > 9) number(r->rank / 10, -0.36f, -0.45f, 0.55f, FZ_HERO);
		number(r->rank % 10, r->rank > 9 ? 0.04f : -0.14f, -0.45f, 0.55f, FZ_HERO);
	}
	const float pw = wide ? 0.50f : 0.36f;
	fz_line(xl, up + 0.07f, xl + pw, up + 0.07f, FZ_BACK);
	fz_line(xl, up + 0.07f, xl, up + 0.07f + 0.05f, FZ_BACK);
	fz_line(xl + pw, up + 0.07f, xl + pw, up + 0.12f, FZ_BACK);
	fz_line(xl, up + 0.10f, xl + pw * r->power, up + 0.10f, FZ_HERO);
}
