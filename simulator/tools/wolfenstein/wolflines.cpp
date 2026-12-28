/* Wolfenstein 3D's view as strokes, see wolflines.h. GPL-2.0, as Intenseflow. */
#include <math.h>
#include <string.h>

#include "wl_def.h"
#undef abs

#include "wolflines.h"
#include "wolfart.h"
#include "wolftrace.h"

/*
 * Screen coordinates here as in Doom's (../doom/doomlines.c): u to the right, v up, in units of half the view's
 * width; the round screen's edge is at 1. The world: tiles, x to the east, y to the south; a wall is one high, the eye
 * in its middle. Depth: along the view, from the point the engine looks from, a little behind the player.
 */
#define TALL    1.2f                                    /* the game's pixels are higher than wide */
#define WIDE    (((float)0x5700 + (float)MINDIST) / 32768.0f)   /* CalcProjection: u = WIDE * sideways / depth */
#define COLS    320
#define RADIUS  1.3f
#define BOTTOM  (doomlines_wide ? -DOOMLINES_HIGH / RADIUS : -0.75f)   /* the weapon's lower end; the status below, on a scope beside it */
#define FULL    1.6f            /* tiles: walls up to here are bright, then less and less, */
#define FAR     11.0f           /* beyond dim */
#define FACES   160
#define THINGS  64              /* the engine shows 50 */
#define COVERS  4096

/* The engine's, not in its headers */
extern int damagecount;
int CalcRotate(objtype *ob);

int doomlines_wide;
uint8_t doomlines_light = 16;
int wolflines_most[3];

static float vx, vy, vc, vs;    /* the eye, and where it looks */

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float col_u(int c) { return ((float)c + 0.5f) * 2.0f / COLS - 1.0f; }
static float up(float w) { return TALL * WIDE * 0.5f * w; }     /* a wall's upper edge at 1 / depth w */

static uint8_t light(float z)
{
    const float x = 16.0f - 10.7f * log2f(maxf(z, FULL) / FULL) / log2f(FAR / FULL);

    return (uint8_t)(maxf(x, 5.3f) + 0.5f);
}

/* The picture's upper and lower edge at u */
static void edges(float u, float *hi, float *lo)
{
    const float r = doomlines_wide ? DOOMLINES_HIGH / RADIUS : sqrtf(maxf(0.0f, 1.0f - u * u));

    *hi = r;
    *lo = maxf(BOTTOM, -r);
    if (doomlines_wide && (u > 0.70f || u < (gamestate.keys ? -0.48f : -0.67f))) *lo = -0.665f;     /* over the status */
}

/* ------------------------------------------------------------------- rays */

/* What a ray meets: 1 / depth; which plane (0: nothing); where along it, in tiles; the tile */
typedef struct { float w; int plane; float along; short tx, ty; uint8_t tile; } hit_t;
enum { DOOR = 1 << 24 };
static int plane_of(bool across, bool minus, float at) { return 1 << 20 | (across ? 2 : 0) | (minus ? 1 : 0) | (int)(at * 64.0f + 0.5f) << 2; }

/* Where the wall is that a push moves */
static void push_at(float *x, float *y)
{
    static const int8_t sx[4] = { 0, 1, 0, -1 }, sy[4] = { -1, 0, 1, 0 };
    const float m = (float)pwallpos / 64.0f;

    *x = (float)pwallx + m * (float)sx[pwalldir];
    *y = (float)pwally + m * (float)sy[pwalldir];
}

/* It is a tile's box between two tiles */
static bool pushed(float dx, float dy, float t1, float t2, hit_t *h)
{
    float x, y;

    push_at(&x, &y);
    const float ax = dx != 0.0f ? ((dx > 0.0f ? x : x + 1.0f) - vx) / dx : -1e9f, bx = dx != 0.0f ? ((dx > 0.0f ? x + 1.0f : x) - vx) / dx : 1e9f;
    const float ay = dy != 0.0f ? ((dy > 0.0f ? y : y + 1.0f) - vy) / dy : -1e9f, by = dy != 0.0f ? ((dy > 0.0f ? y + 1.0f : y) - vy) / dy : 1e9f;
    const float t = maxf(ax, ay);

    if ((dx == 0.0f && (vx < x || vx > x + 1.0f)) || (dy == 0.0f && (vy < y || vy > y + 1.0f))) return false;
    if (t >= minf(bx, by) || t <= 0.0f || t < t1 - 1e-4f || t > t2 + 1e-4f) return false;
    h->w = 1.0f / t;
    if (ax > ay) { h->plane = plane_of(true, dx < 0.0f, dx > 0.0f ? x : x + 1.0f); h->along = vy + dy * t; }
    else { h->plane = plane_of(false, dy < 0.0f, dy > 0.0f ? y : y + 1.0f); h->along = vx + dx * t; }
    h->tx = h->ty = 0;
    h->tile = 64;
    return true;
}

static hit_t cast(float u)
{
    const float dx = vc + vs * u / WIDE, dy = -vs + vc * u / WIDE;      /* one deep */
    const float px = dx != 0.0f ? fabsf(1.0f / dx) : 1e9f, py = dy != 0.0f ? fabsf(1.0f / dy) : 1e9f;
    int x = (int)floorf(vx), y = (int)floorf(vy);
    float nx = (dx > 0.0f ? (float)(x + 1) - vx : vx - (float)x) * px, ny = (dy > 0.0f ? (float)(y + 1) - vy : vy - (float)y) * py, t = 0.0f;
    hit_t h = { 0.001f, 0, 0.0f, 0, 0, 0 };
    bool across = false;

    for (int n = 0; n < 2 * MAPSIZE; n++) {
        if (x < 0 || y < 0 || x >= MAPSIZE || y >= MAPSIZE) return h;
        const uint8_t tile = tilemap[x][y];
        const float next = minf(nx, ny);

        if (tile & 0x80) {                                      /* a door, in the tile's middle, sliding aside */
            const int k = tile & 0x7f;
            const bool v = doorobjlist[k].vertical;
            const float at = v ? ((float)x + 0.5f - vx) / dx : ((float)y + 0.5f - vy) / dy;

            if (at > 0.01f && at >= t && at <= next) {
                const float a = v ? vy + dy * at - (float)y : vx + dx * at - (float)x;

                if (a * 65536.0f >= (float)doorposition[k]) return (hit_t){ 1.0f / at, DOOR | k, a, (short)x, (short)y, tile };
            }
        } else if (tile == 64) {
            if (pushed(dx, dy, t, next, &h)) return h;
        } else if (tile && n) {
            h.w = 1.0f / maxf(t, 0.01f);
            h.plane = plane_of(across, across ? dx < 0.0f : dy < 0.0f, across ? (float)(dx > 0.0f ? x : x + 1) : (float)(dy > 0.0f ? y : y + 1));
            h.along = across ? vy + dy * t : vx + dx * t;
            h.tx = (short)x; h.ty = (short)y; h.tile = tile;
            return h;
        }
        t = next;
        across = nx < ny;
        if (across) { nx += px; x += dx > 0.0f ? 1 : -1; } else { ny += py; y += dy > 0.0f ? 1 : -1; }
    }
    return h;
}

/* ------------------------------------------------------------------ faces */

/* A flat piece of wall, seen without a gap from u1 to u2 */
typedef struct { float u1, u2, w1, w2; int plane; hit_t a, b; } face_t;
static face_t faces[FACES];
static int n_faces;
static float wall_w[COLS];      /* 1 / depth of the wall in a column: it hides all behind it */

static void look(void)
{
    hit_t last = cast(-1.0f);
    float at = -1.0f;
    face_t *f = &faces[0];

    n_faces = 1;
    *f = (face_t){ -1.0f, -1.0f, last.w, last.w, last.plane, last, last };
    for (int c = 0; c <= COLS; c++) {
        const float u = c < COLS ? col_u(c) : 1.0f;
        const hit_t h = cast(u);

        if (c < COLS) wall_w[c] = h.w;
        if (h.plane != last.plane) {                            /* where one ends and the other begins */
            float a = at, b = u;
            hit_t ha = last, hb = h;

            for (int i = 0; i < 9; i++) {
                const float m = (a + b) / 2.0f;
                const hit_t hm = cast(m);

                if (hm.plane == last.plane) { a = m; ha = hm; } else { b = m; hb = hm; }
            }
            if (hb.plane != h.plane) hb = h;                    /* (a sliver between them: left out) */
            f->u2 = a; f->w2 = ha.w; f->b = ha;
            if (n_faces == FACES) return;
            f = &faces[n_faces++];
            *f = (face_t){ b, u, hb.w, h.w, h.plane, hb, h };
        } else { f->u2 = u; f->w2 = h.w; f->b = h; }
        last = h;
        at = u;
    }
}

/* ---------------------------------------------------------------- strokes */

/* What hides walls and things: sprites, from the nearest to the farthest, columns c1 to c2, in each from lo to hi
   (in covers, from at on; v * 16384) */
typedef struct { float w; int16_t c1, c2; uint16_t at; } thing_t;
static thing_t things[THINGS];
static int n_things, n_covers;
static struct { int16_t hi, lo; } covers[COVERS];

static doomlines_shape_t *out;
static int n_out, max_out, wanted;
static int cost;                /* orbits so far, about: as scope_dl.bright at 3 times the beam time, 1 for dim ones */

#ifdef DOOMLINES_DIRECT
extern "C" void picture_put(int kind, int mask, int part, float a, float b, float c, float d);
#endif
extern "C" void doomlines_put(int kind, int mask, int part, float a, float b, float c, float d)
{
    const float len = kind == DOOMLINES_LINE ? hypotf(c - a, d - b) : 5.0f * maxf(c, d);

    wanted++;
    cost += (int)minf(16.0f, maxf(1.0f, len / 0.45f * (part == DOOMLINES_DIM ? 1.0f : 3.0f * (float)doomlines_light / 16.0f) + 0.5f));
#ifdef DOOMLINES_DIRECT                 /* the Pico's: straight into the clock's display list (firmware/wolfenstein/src/picture.c) */
    if (n_out < max_out) { n_out++; picture_put(kind, mask, part, a, b, c, d); }
#else
    if (n_out < max_out) out[n_out++] = (doomlines_shape_t){ (uint8_t)kind, (uint8_t)mask, (uint8_t)part, doomlines_light, { a, b, c, d } };
#endif
}

/* A stroke of 1 / depth w1 to w2 without what is in front of it. own: a part of the present sprite, not hidden by it */
static void draw(float ua, float va, float w1, float ub, float vb, float w2, int part)
{
    const float x = ub - ua, y = vb - va, len = sqrtf(x * x + y * y), farthest = minf(w1, w2);
    const int a = (int)((minf(ua, ub) + 1.0f) * (COLS / 2)), b = (int)((maxf(ua, ub) + 1.0f) * (COLS / 2));
    uint8_t front[THINGS];
    int n_front = 0, from = -1;

    if (len * RADIUS <= 0.010f || maxf(ua, ub) < -1.0f || minf(ua, ub) > 1.0f) return;
    for (int i = 0; i < n_things; i++)
        if (things[i].w > farthest * 1.0001f && things[i].c1 <= b && things[i].c2 >= a) front[n_front++] = (uint8_t)i;
    const int n = 1 + (int)(minf(len, 8.0f) / 0.006f);
    const float step = 1.0f / (float)n;
    for (int i = 0; i <= n; i++) {
        bool open = i < n;

        if (open) {
            const float m = ((float)i + 0.5f) * step, u = ua + x * m, v = va + y * m, w = w1 + (w2 - w1) * m;
            const int c = (int)floorf((u + 1.0f) * (COLS / 2)), h = (int)(maxf(-1.9f, minf(1.9f, v)) * 16384.0f);
            float hi, lo;

            edges(u, &hi, &lo);
            if (c < 0 || c >= COLS || v > hi || v < lo || wall_w[c] > w * 1.03f + 0.01f) open = false;
            /* (an edge's column may already see what is beside it: a neighbour as near will do, below) */
            if (!open && c > 0 && c < COLS - 1 && v <= hi && v >= lo && minf(wall_w[c - 1], wall_w[c + 1]) <= w * 1.03f + 0.01f) open = true;
            for (int k = 0; k < n_front && open; k++) {
                const thing_t *t = &things[front[k]];

                if (c >= t->c1 && c <= t->c2 && t->w > w * 1.0001f && h < covers[t->at + c - t->c1].hi && h > covers[t->at + c - t->c1].lo) open = false;
            }
        }
        if (open && from < 0) from = i;
        if (!open && from >= 0) {
            const float p = (float)from * step, q = (float)i * step;

            if ((q - p) * len * RADIUS > 0.010f)
                doomlines_put(DOOMLINES_LINE, 0xff, part, RADIUS * (ua + x * p), RADIUS * (va + y * p), RADIUS * (ua + x * q), RADIUS * (va + y * q));
            from = -1;
        }
    }
}

/* ----------------------------------------------------------- on the walls */

/* How far away one still sees what is on the walls, by 1 / depth: the plain walls' longest joints, all of them; the
   pictures' frames, all of them; the same for doors. And the orbits: for the joints, for the whole frame (625 are 50 Hz,
   892 are 35) */
static const struct { float joints, all_joints, frame, all, door, all_door; int stones, orbits; } DETAIL[WOLFLINES_DETAILS] = {
    { 0.2f, 0.3f, 0.09f, 0.24f, 0.09f, 0.3f, 200, 600 },
    { 0.08f, 0.14f, 0.05f, 0.12f, 0.05f, 0.12f, 400, 600 },
    { 0.05f, 0.09f, 0.04f, 0.08f, 0.04f, 0.08f, 650, 840 },
};
int wolflines_detail = 1;
#define SEEN DETAIL[wolflines_detail]

/* Pictures on the walls, drawn by hand over the game's: lines x1 y1 x2 y2 in 64ths of a tile, y down; the first `far`
   of them also from afar. */
typedef struct { uint8_t n, far; const int8_t (*l)[4]; } art_t;
#define RING(x, y, r, s) { x - r, y, x - s, y - s }, { x - s, y - s, x, y - r }, { x, y - r, x + s, y - s }, { x + s, y - s, x + r, y }, \
                         { x + r, y, x + s, y + s }, { x + s, y + s, x, y + r }, { x, y + r, x - s, y + s }, { x - s, y + s, x - r, y }
/* The emblem, upright and turned by 45 degrees as on the flags: its middle, half its width (turned: an arm's end) */
#define EMBLEM(x, y, a) { x, y - a, x, y + a }, { x - a, y, x + a, y }, { x, y - a, x + a, y - a }, { x + a, y, x + a, y + a }, { x, y + a, x - a, y + a }, { x - a, y, x - a, y - a }
#define TURNED(x, y, b) { x + b, y - b, x - b, y + b }, { x - b, y - b, x + b, y + b }, { x + b, y - b, x + 2 * b, y }, { x + b, y + b, x, y + 2 * b }, \
                        { x - b, y + b, x - 2 * b, y }, { x - b, y - b, x, y - 2 * b }
#define FRAME(a, b, c, d) { a, b, c, b }, { c, b, c, d }, { c, d, a, d }, { a, d, a, b }
static const int8_t FLAG[][4] = { FRAME(13, 7, 53, 57), { 6, 5, 58, 5 }, RING(33, 31, 13, 9), { 33, 7, 33, 18 }, { 33, 44, 33, 57 }, { 13, 31, 20, 31
    }, { 46, 31, 53, 31 },
    TURNED(33, 31, 5) };
static const int8_t PORTRAIT[][4] = { FRAME(12, 3, 53, 60), { 21, 58, 17, 47 }, { 17, 47, 24, 36 }, { 24, 36, 32, 30 }, { 32, 30, 31, 27 }, { 31, 27,
    27, 26 }, { 27, 26, 26, 21 }, { 26, 21, 23, 18 }, { 23, 18, 26, 10 }, { 26, 10, 33, 7 }, { 33, 7, 41, 11 }, { 41, 11, 42, 20 }, { 42, 20, 40, 28
    }, { 40, 28, 49, 36 }, { 49, 36, 51, 58 }, { 26, 10, 34, 14 }, { 34, 14, 40, 22 },
    TURNED(43, 48, 2) };
static const int8_t WOODPORTRAIT[][4] = { FRAME(5, 5, 59, 59), { 22, 59, 18, 48 }, { 18, 48, 25, 37 }, { 25, 37, 33, 31 }, { 33, 31, 32, 28 }, { 32,
    28, 28, 27 }, { 28, 27, 27, 22 }, { 27, 22, 24, 19 }, { 24, 19, 27, 11 }, { 27, 11, 34, 8 }, { 34, 8, 42, 12 }, { 42, 12, 43, 21 }, { 43, 21, 41,
    29 }, { 41, 29, 50, 37 }, { 50, 37, 52, 59 }, { 27, 11, 35, 15 }, { 35, 15, 41, 23 },
    TURNED(44, 49, 2) };
static const int8_t CELL[][4] = { FRAME(13, 14, 52, 63), { 20, 17, 20, 63 }, { 27, 17, 27, 63 }, { 34, 17, 34, 63 }, { 41, 17, 41, 63 }, { 47, 17, 47,
    63 }, FRAME(15, 38, 22, 49) };
static const int8_t SKELETON[][4] = { FRAME(13, 14, 52, 63), { 20, 17, 20, 63 }, { 27, 17, 27, 63 }, { 34, 17, 34, 46 }, { 41, 17, 41, 44 }, { 47, 17,
    47, 44 }, FRAME(15, 38, 22, 49), RING(43, 51, 6, 4), { 40, 58, 46, 58 }, { 33, 47, 34, 55 }, { 34, 55, 39, 62 } };
static const int8_t NICHE[][4] = { { 12, 63, 12, 24 }, { 12, 24, 17, 12 }, { 17, 12, 32, 5 }, { 32, 5, 47, 12 }, { 47, 12, 52, 24 }, { 52, 24, 52, 63
    }, { 29, 42, 28, 36 }, { 28, 36, 25, 40 }, { 25, 40, 18, 36 }, { 18, 36, 17, 22 }, { 17, 22, 22, 16 }, { 22, 16, 27, 25 }, { 27, 25, 28, 20 }, {
    28, 20, 25, 19 }, { 25, 19, 29, 15 }, { 29, 15, 33, 16 }, { 33, 16, 34, 25 }, { 34, 25, 40, 16 }, { 40, 16, 45, 22 }, { 45, 22, 44, 36 }, { 44,
    36, 37, 40 }, { 37, 40, 34, 36 }, { 34, 36, 33, 42 }, { 33, 42, 29, 42 }, { 22, 21, 24, 35 }, { 40, 21, 38, 35 }, RING(31, 50, 8, 6), { 17, 62,
    46, 62 },
    EMBLEM(31, 50, 4) };
static const int8_t WOODEAGLE[][4] = { FRAME(5, 5, 59, 59), { 30, 44, 29, 38 }, { 29, 38, 26, 42 }, { 26, 42, 19, 38 }, { 19, 38, 18, 24 }, { 18, 24,
    23, 18 }, { 23, 18, 28, 27 }, { 28, 27, 29, 22 }, { 29, 22, 26, 21 }, { 26, 21, 30, 17 }, { 30, 17, 34, 18 }, { 34, 18, 35, 27 }, { 35, 27, 41, 18
    }, { 41, 18, 46, 24 }, { 46, 24, 45, 38 }, { 45, 38, 38, 42 }, { 38, 42, 35, 38 }, { 35, 38, 34, 44 }, { 34, 44, 30, 44 }, { 23, 23, 25, 37 }, {
    41, 23, 39, 37 }, { 25, 46, 39, 46 }, { 39, 46, 42, 58 }, { 25, 46, 22, 58 },
    EMBLEM(32, 53, 4) };
static const int8_t SHIELD[][4] = { { 4, 5, 60, 5 }, { 60, 5, 60, 51 }, { 60, 51, 32, 62 }, { 32, 62, 4, 51 }, { 4, 51, 4, 5 }, { 29, 22, 29, 13 }, {
    29, 13, 33, 10 }, { 33, 10, 38, 13 }, { 38, 13, 34, 15 }, { 34, 15, 35, 22 }, { 35, 22, 54, 11 }, { 54, 11, 55, 27 }, { 55, 27, 46, 39 }, { 46,
    39, 36, 38 }, { 36, 38, 40, 54 }, { 40, 54, 32, 58 }, { 32, 58, 24, 54 }, { 24, 54, 28, 38 }, { 28, 38, 18, 39 }, { 18, 39, 9, 27 }, { 9, 27, 10,
    11 }, { 10, 11, 29, 22 } };
static const int8_t SIGN[][4] = { FRAME(15, 13, 49, 47), { 20, 20, 44, 20 }, { 20, 28, 44, 28 }, { 20, 34, 44, 34 }, { 20, 40, 36, 40 } };
static const int8_t WREATH[][4] = { RING(32, 32, 23, 16), RING(32, 32, 14, 10),
    TURNED(32, 32, 5) };
static const int8_t CROSS[][4] = { { 24, 14, 40, 14 }, { 40, 14, 36, 28 }, { 36, 28, 50, 24 }, { 50, 24, 50, 40 }, { 50, 40, 36, 36 }, { 36, 36, 40,
    50 }, { 40, 50, 24, 50 }, { 24, 50, 28, 36 }, { 28, 36, 14, 40 }, { 14, 40, 14, 24 }, { 14, 24, 28, 28 }, { 28, 28, 24, 14 }, { 7, 36, 11, 18 }, {
    11, 18, 23, 6 }, { 23, 6, 41, 6 }, { 41, 6, 53, 18 }, { 53, 18, 57, 36 } };
static const int8_t STEEL[][4] = { FRAME(3, 3, 61, 61), { 20, 8, 54, 56 }, { 54, 8, 20, 56 }, { 7, 17, 11, 12 }, { 11, 12, 15, 17 }, { 7, 20, 11, 25
    }, { 11, 25, 15, 20 } };
/* The elevator: its switch, before and after it is pulled; the rail beside it */
static const int8_t UP[][4] = { FRAME(24, 20, 45, 42), { 28, 29, 28, 38 }, { 28, 38, 41, 38 }, { 41, 38, 41, 29 }, { 29, 15, 33, 8 }, { 33, 8, 37, 15
    }, { 29, 48, 33, 55 }, { 33, 55, 37, 48 } };
static const int8_t DOWN[][4] = { FRAME(24, 20, 45, 42), { 28, 33, 28, 24 }, { 28, 24, 41, 24 }, { 41, 24, 41, 33 }, { 29, 15, 33, 8 }, { 33, 8, 37,
    15 }, { 29, 48, 33, 55 }, { 33, 55, 37, 48 } };
static const int8_t RAIL[][4] = { { 0, 40, 64, 40 } };
/* Doors, less than their whole face, so it shows how they slide */
static const int8_t PLAIN[][4] = { FRAME(5, 5, 59, 64), FRAME(15, 27, 25, 43), { 10, 29, 10, 40 } };
static const int8_t LIFT[][4] = { FRAME(3, 3, 61, 64), { 20, 8, 54, 56 }, { 54, 8, 20, 56 }, { 7, 17, 11, 12 }, { 11, 12, 15, 17 }, { 7, 20, 11, 25 },
    { 11, 25, 15, 20 }, FRAME(8, 28, 15, 38) };
#define ART(a, far) { sizeof a / sizeof a[0], far, a }

/* A wall's picture by its tile; across: the face to the east or west */
static const art_t *art(int tile, bool across)
{
    static const art_t flag = ART(FLAG, 4), portrait = ART(PORTRAIT, 4), wood = ART(WOODPORTRAIT, 4), cell = ART(CELL, 4), skeleton = ART(SKELETON, 4), niche = ART(NICHE, 6),
        eagle = ART(WOODEAGLE, 4), shield = ART(SHIELD, 5), sign = ART(SIGN, 4), wreath = ART(WREATH, 8), cross = ART(CROSS, 12), steel = ART(STEEL, 6),
        up = ART(UP, 4), down = ART(DOWN, 4), rail = ART(RAIL, 1);

    switch (tile) {
    case 3: return &flag;
    case 4: return &portrait;
    case 5: return &cell;
    case 6: return &niche;
    case 7: return &skeleton;
    case 10: return &eagle;
    case 11: return &wood;
    case 13: return &steel;
    case 14: case 28: return &sign;
    case 18: return &wreath;
    case 20: return &shield;
    case ELEVATORTILE: return across ? &up : &rail;
    case ELEVATORTILE + 1: return across ? &down : NULL;
    case 23: return &cross;
    default: return NULL;
    }
}

/* What plain walls are made of: a few of the texture's joints, the longest first */
static const int8_t STONE1[][4] = { { 0, 51, 34, 52 }, { 26, 40, 64, 39 }, { 10, 21, 42, 21 }, { 11, 2, 11, 50 }, { 27, 1, 27, 20 }, { 44, 2, 44, 21
    }, { 25, 22, 25, 51 }, { 41, 22, 41, 39 }, { 49, 28, 64, 28 }, { 0, 28, 10, 28 } };
static const int8_t STONE2[][4] = { { 0, 45, 64, 46 }, { 0, 15, 22, 15 }, { 0, 30, 22, 30 }, { 23, 1, 23, 45 }, { 39, 1, 39, 32 }, { 40, 15, 64, 14 },
    { 41, 29, 64, 29 }, { 17, 46, 17, 62 }, { 43, 47, 43, 62 } };
static const int8_t STONE3[][4] = { { 0, 50, 34, 53 }, { 6, 9, 36, 10 }, { 20, 37, 64, 38 }, { 36, 0, 36, 22 }, { 37, 14, 64, 14 }, { 20, 23, 52, 27
    }, { 19, 24, 20, 36 }, { 0, 37, 20, 37 }, { 25, 38, 26, 51 }, { 52, 27, 52, 37 } };
static const int8_t BLUE1[][4] = { { 0, 41, 36, 41 }, { 0, 15, 44, 15 }, { 44, 0, 44, 64 }, { 29, 0, 29, 15 }, { 15, 16, 15, 41 }, { 33, 16, 33, 50 },
    { 57, 0, 57, 43 }, { 25, 42, 25, 63 }, { 45, 44, 64, 44 } };
static const int8_t BLUE2[][4] = { { 0, 15, 23, 15 }, { 24, 21, 58, 21 }, { 0, 41, 16, 41 }, { 23, 0, 23, 63 }, { 43, 5, 43, 21 }, { 24, 37, 48, 37 },
    { 48, 21, 48, 63 }, { 16, 16, 16, 63 }, { 48, 47, 64, 47 }, { 58, 15, 58, 46 } };
static const int8_t BRICK[][4] = { { 0, 20, 64, 20 }, { 0, 40, 64, 40 }, { 0, 10, 64, 10 }, { 0, 30, 64, 30 }, { 0, 50, 64, 50 }, { 14, 1, 14, 10 }, {
    38, 1, 38, 10 }, { 17, 11, 17, 20 }, { 54, 11, 54, 20 }, { 29, 21, 29, 30 }, { 12, 31, 12, 40 }, { 41, 31, 41, 40 }, { 33, 41, 33, 50 }, { 19, 51,
    19, 61 }, { 48, 51, 48, 61 } };
static const int8_t PLANKS[][4] = { { 22, 3, 22, 64 }, { 45, 3, 45, 64 }, { 0, 3, 64, 3 }, { 9, 3, 9, 64 }, { 34, 3, 34, 64 }, { 58, 3, 58, 64 } };
static const int8_t SLIME[][4] = { { 36, 22, 40, 8 }, { 40, 8, 50, 6 }, { 50, 6, 54, 18 }, { 4, 20, 7, 10 }, { 7, 10, 13, 11 }, { 13, 11, 15, 20 }, {
    22, 25, 28, 17 }, { 28, 17, 34, 25 }, { 19, 60, 24, 48 }, { 24, 48, 32, 46 }, { 32, 46, 37, 58 }, { 54, 36, 58, 24 }, { 58, 24, 64, 22 }, { 44,
    56, 50, 44 }, { 50, 44, 56, 52 } };
static const int8_t PANEL[][4] = { { 12, 9, 53, 9 }, { 53, 9, 53, 55 }, { 53, 55, 12, 55 }, { 12, 55, 12, 9 } };
static const int8_t HORIZON[][4] = { { 0, 45, 64, 45 } };

static const art_t *stones(int tile)
{
    static const art_t stone1 = ART(STONE1, 3),
        stone2 = ART(STONE2, 3),
        stone3 = ART(STONE3, 3),
        blue1 = ART(BLUE1, 3),
        blue2 = ART(BLUE2, 3),
        brick = ART(BRICK, 2),
        planks = ART(PLANKS, 2),
        slime = ART(SLIME, 3),
        panel = ART(PANEL, 4),
        horizon = ART(HORIZON, 1);

    switch (tile) {
    case 1: case 24: case 26: return &stone1;
    case 2: return &stone2;
    case 27: return &stone3;
    case 8: return &blue1;
    case 9: return &blue2;
    case 12: return &planks;
    case 15: return &panel;
    case 16: return &horizon;
    case 17: return &brick;
    case 19: case 25: return &slime;
    default: return NULL;
    }
}

/* For still.js --sheet: a wall's picture by its tile; a door's, 100, the elevator's, 101 */
int wolflines_art(int tile, bool across, const int8_t (**l)[4])
{
    const art_t *a = tile >= 100 ? NULL : art(tile, across) ? art(tile, across) : stones(tile);

    *l = tile == 100 ? PLAIN : tile == 101 ? LIFT : a ? a->l : NULL;
    return tile == 100 ? (int)(sizeof PLAIN / 4) : tile == 101 ? (int)(sizeof LIFT / 4) : a ? a->n : 0;
}

/* A point on a face, `along` in tiles, y 0 above to 1 below */
static bool on_face(bool across, float at, float along, float y, float *u, float *v, float *w)
{
    const float dx = (across ? at : along) - vx, dy = (across ? along : at) - vy, z = dx * vc - dy * vs;

    if (z < 0.05f) return false;
    *w = 1.0f / z;
    *u = WIDE * (dx * vs + dy * vc) * *w;
    *v = TALL * WIDE * (0.5f - y) * *w;
    return true;
}

static void picture(const int8_t (*l)[4], int n, bool across, bool mirror, float at, float from, int part = DOOMLINES_WALLS)
{
    for (int i = 0; i < n; i++) {
        float u1, v1, w1, u2, v2, w2;
        const float a = (float)l[i][0] / 64.0f, b = (float)l[i][2] / 64.0f;

        if (!on_face(across, at, from + (mirror ? 1.0f - a : a), (float)l[i][1] / 64.0f, &u1, &v1, &w1)
            || !on_face(across, at, from + (mirror ? 1.0f - b : b), (float)l[i][3] / 64.0f, &u2, &v2, &w2)) continue;
        doomlines_light = light(2.0f / (w1 + w2));
        draw(u1, v1, w1, u2, v2, w2, part);
    }
}

/* The plain tiles in sight, for the end: dim, a third of the beam time, and only what the frame has left */
#define PLAIN_TILES 128
typedef struct { const art_t *a; float w, at, from; bool across, mirror; } tile_t;
static tile_t tiles[PLAIN_TILES];
static int n_tiles;
int wolflines_stones = -1;      /* orbits for them, at most; 0: walls without; -1: as the detail has it */

static void plain(int tile, bool across, bool mirror, float at, float from)
{
    const art_t *a = wolflines_stones ? stones(tile) : NULL;
    float u, v, w;
    int k = n_tiles;

    if (!a || !on_face(across, at, from + 0.5f, 0.5f, &u, &v, &w)) {        /* (its middle is beside or behind us: it is near) */
        if (!a) return;
        w = 1.0f;
    }
    if (w < SEEN.joints) return;
    if (k == PLAIN_TILES) { if (tiles[k - 1].w >= w) return; } else n_tiles++;
    if (k == PLAIN_TILES) k--;
    for (; k && tiles[k - 1].w < w; k--) tiles[k] = tiles[k - 1];           /* the nearest first */
    tiles[k] = (tile_t){ a, w, at, from, across, mirror };
}

static void plain_walls(void)
{
    const int from = cost, left = SEEN.orbits - cost, stones = wolflines_stones < 0 ? SEEN.stones : wolflines_stones, most = left < stones ? left : stones;

    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n_tiles; i++) {   /* first the longest joints of all */
        const tile_t *t = &tiles[i];
        const int n = pass ? t->a->n - t->a->far : t->a->far;

        if (pass && t->w < SEEN.all_joints) break;
        if (cost - from + n > most) return;
        picture(t->a->l + (pass ? t->a->far : 0), n, t->across, t->mirror, t->at, t->from, DOOMLINES_DIM);
    }
}

/* Which key a door takes, G or S, or 0 */
static char key_of(int lock) { return lock == dr_lock1 ? 'G' : lock == dr_lock2 ? 'S' : 0; }

static void on_walls(const face_t *f)
{
    if (f->plane & DOOR) {
        const int k = f->plane & 0x7f;
        const doorobj_t *d = &doorobjlist[k];
        const bool v = d->vertical;
        const float at = (float)(v ? d->tilex : d->tiley) + 0.5f, from = (float)(v ? d->tiley : d->tilex) + (float)doorposition[k] / 65536.0f;
        const float near = maxf(f->w1, f->w2);
        const bool lift = d->lock == dr_elevator;

        if (near < SEEN.door) return;
        picture(lift ? LIFT : PLAIN, lift ? (near > SEEN.all ? (int)(sizeof LIFT / 4) : 6) : near > SEEN.all_door ? (int)(sizeof PLAIN / 4) : 4, v, false, at, from);
        if (const char key = key_of(d->lock)) {                 /* its key's letter, never mirrored */
            float l[16][4], w;
            const int n = doomlines_letter(key, l, 16, &w);
            const bool mirror = v ? vx > at : vy < at;
            int8_t s[16][4];

            for (int i = 0; i < n; i++) for (int j = 0; j < 4; j += 2) {
                s[i][j] = (int8_t)(34.0f + (l[i][j] - w / 2.0f) * 11.0f);
                s[i][j + 1] = (int8_t)(33.0f - (l[i][j + 1] - 1.0f) * 11.0f);
            }
            picture(s, n, v, mirror, at, from);
        }
        return;
    }
    if (!f->plane) return;
    const bool across = f->plane & 2;
    const float at = (float)(f->plane >> 2 & 0xffff) / 64.0f;
    if (f->a.tile == 64 && f->b.tile == 64) {                   /* the wall being pushed takes its picture along */
        const art_t *a = art(pwalltile & 0x3f, across);
        float x, y;

        push_at(&x, &y);
        if (a) picture(a->l, a->n, across, across == ((f->plane & 1) != 0), at, across ? y : x);
        else plain(pwalltile & 0x3f, across, across == ((f->plane & 1) != 0), at, across ? y : x);
        return;
    }
    const int t = across ? f->a.tx : f->a.ty, one = across ? f->a.ty : f->a.tx, two = across ? f->b.ty : f->b.tx, by = one <= two ? 1 : -1;

    for (int i = one; i >= 0 && i < MAPSIZE; i += by) {
        const uint8_t tile = across ? tilemap[t][i] : tilemap[i][t];
        const int beside = (f->plane & 1) ? t + 1 : t - 1;     /* a door's jamb is steel, whatever the wall is */
        const bool jamb = (tile & 0x40) && beside >= 0 && beside < MAPSIZE && ((across ? tilemap[beside][i] : tilemap[i][beside]) & 0x80);
        const art_t *a = (tile & 0x80) || jamb ? NULL : art(tile & 0x3f, across);
        float u, v, w;

        if (a && on_face(across, at, (float)i + 0.5f, 0.5f, &u, &v, &w) && w > SEEN.frame)
            picture(a->l, w > SEEN.all ? a->n : a->far, across, across == ((f->plane & 1) != 0), at, (float)i)     /* as one reads it from there */;
        if (!a && !(tile & 0x80) && !jamb) plain(tile & 0x3f, across, across == ((f->plane & 1) != 0), at, (float)i);
        if (i == two) break;
    }
}

static void walls(void)
{
    for (int i = 0; i < n_faces; i++) {
        const face_t *f = &faces[i];
        const float z = 2.0f / (f->w1 + f->w2);
        const int part = z > FAR ? DOOMLINES_DIM : DOOMLINES_WALLS;

        if (!f->plane) continue;
        doomlines_light = light(z);
        draw(f->u1, up(f->w1), f->w1, f->u2, up(f->w2), f->w2, part);
        draw(f->u1, -up(f->w1), f->w1, f->u2, -up(f->w2), f->w2, part);
        if (i + 1 < n_faces) {                                  /* the corner to the next: the nearer one's */
            const face_t *g = &faces[i + 1];
            const bool mine = f->w2 >= g->w1 || !g->plane;
            const float w = mine ? f->w2 : g->w1, u = mine ? f->u2 : g->u1;

            doomlines_light = light(1.0f / w);
            draw(u, -up(w), w, u, up(w), w, 1.0f / w > FAR ? DOOMLINES_DIM : DOOMLINES_WALLS);
        }
    }
    n_tiles = 0;
    for (int i = 0; i < n_faces; i++) on_walls(&faces[i]);
    plain_walls();
    doomlines_light = 16;
}

/* ---------------------------------------------------------------- sprites */

/* One of them: its picture; 1 / depth; the middle's u; how bright; what it is */
typedef struct { short shape; float w, u; uint8_t part; char key; bool hides; } sprite_t;

static bool point(const uint8_t **p, float *x, float *y)
{
    const uint8_t *b = *p;

    *x = (float)((b[0] | (b[2] & 3) << 8) - 2) / 2.0f;
    *y = (float)((b[1] | (b[2] & 12) << 6) - 2) / 2.0f;
    *p += 3;
    return (b[2] & WOLFTRACE_LAST) != 0;
}

/* From now on it hides what is behind it */
static void hide(const uint8_t *t, float u0, float v0, float du, float dv, float depth)
{
    int c1 = (int)ceilf((u0 + 1.0f) * (COLS / 2) - 0.5f), c2 = (int)floorf((u0 + 64.0f * du + 1.0f) * (COLS / 2) - 0.5f);
    if (c1 < 0) c1 = 0;
    if (c2 > COLS - 1) c2 = COLS - 1;
    if (n_things == THINGS || c2 < c1 || n_covers + c2 - c1 >= COVERS) return;
    things[n_things++] = (thing_t){ depth, (int16_t)c1, (int16_t)c2, (uint16_t)n_covers };
    for (int c = c1; c <= c2; c++) {
        const int x = (int)floorf((col_u(c) - u0) / du);
        const bool in = x >= 0 && x < 64 && t[2 * x + 1] && wall_w[c] <= depth;

        covers[n_covers].hi = (int16_t)(in ? minf(1.9f, v0 - (float)t[2 * x] * dv) * 16384.0f : 0.0f);
        covers[n_covers++].lo = (int16_t)(in ? maxf(-1.9f, v0 - (float)t[2 * x + 1] * dv) * 16384.0f : 0.0f);
    }
}

/* A sprite's pixel 0, 0 at u0, v0, one du wide and dv high; drawn by hand, if it is, unless far away */
static void sprite(int shape, const uint8_t *t, float u0, float v0, float du, float dv, float depth, int part, bool hides)
{
    static const float sizes[WOLFTRACE_LEVELS] = WOLFTRACE_SIZES;
    const float size = du * RADIUS;
    int k = 0, high = 0;

    while (k < WOLFTRACE_LEVELS - 1 && size * size < sizes[k] * sizes[k + 1]) k++;
    for (int x = 0, top = 64, foot = 0; x < 64; x++) if (t[2 * x + 1]) {
        if (t[2 * x] < top) top = t[2 * x];
        if (t[2 * x + 1] > foot) foot = t[2 * x + 1];
        high = foot - top;
    }
    const bool dead = shape == SPR_GRD_DEAD || shape == SPR_DOG_DEAD || shape == SPR_SS_DEAD || shape == SPR_BOSS_DEAD;
    /* the dead are flat, so by their width: to about 5 tiles, to 2.5 with what one sees from near */
    if (wolfart_thing(shape, 0) && (dead ? size >= 0.0029f : (float)high * size >= 0.16f)) {
        for (int j = 0; j < (dead && size < 0.0058f ? 1 : 2); j++) {
            const int16_t *a = wolfart_thing(shape, j);
            float l[4];

            if (dead) { doomlines_light = 10; part = j ? DOOMLINES_DIM : DOOMLINES_THINGS; }         /* darker than the living */
            for (int i = 0; wolfart_line(a, &i, l);) draw(u0 + l[0] * du, v0 - l[1] * dv, depth, u0 + l[2] * du, v0 - l[3] * dv, depth, part);
        }
        doomlines_light = 16;
        if (hides) hide(t, u0, v0, du, dv, depth);
        return;
    }
    const uint8_t *h = t + WOLFTRACE_HEAD + 2 * k, *from = t + (h[0] | h[1] << 8), *end = t + (h[2] | h[3] << 8);
    /* large: its lighter parts, very large: the lightest, too */
    if ((float)high * size < 0.16f || part == DOOMLINES_DIM) end = from + (from[0] | from[1] << 8);
    else if ((float)high * size < 0.45f) end = from + (from[2] | from[3] << 8);
    for (const uint8_t *p = from + 4; p < end;) {
        float x1, y1, x2, y2;

        point(&p, &x1, &y1);
        for (bool last = false; !last; x1 = x2, y1 = y2) {
            last = point(&p, &x2, &y2);
            draw(u0 + x1 * du, v0 - y1 * dv, depth, u0 + x2 * du, v0 - y2 * dv, depth, part);
        }
    }
    if (hides) hide(t, u0, v0, du, dv, depth);
}

static bool project(float x, float y, float nearer, sprite_t *s)
{
    const float dx = x - vx, dy = y - vy, z = dx * vc - dy * vs - nearer;

    if (z < (float)MINDIST / 65536.0f) return false;            /* as the engine: too close */
    s->w = 1.0f / z;
    s->u = WIDE * (dx * vs + dy * vc) * s->w;
    return fabsf(s->u) < 1.0f + 0.5f * WIDE * s->w;
}

static void sprites(void)
{
    static sprite_t seen[THINGS];
    int n = 0;
    sprite_t s;

    /* the engine's own two lists, and its own word on what is seen (DrawScaleds) */
    for (const statobj_t *o = statobjlist; o != laststatobj && n < THINGS; o++) {
        if (o->shapenum == -1 || !*o->visspot || !project((float)o->tilex + 0.5f, (float)o->tiley + 0.5f, 0.125f, &s)) continue;
        s.shape = o->shapenum;
        s.key = (o->flags & FL_BONUS) && o->itemnumber == bo_key1 ? 'G' : (o->flags & FL_BONUS) && o->itemnumber == bo_key2 ? 'S' : 0;
        const uint8_t *t = wolftrace_sprite(s.shape);
        int top = 64;
        for (int x = 0; t && x < 64; x++) if (t[2 * x + 1] && t[2 * x] < top) top = t[2 * x];
        const bool flat = top > 50 && !(o->flags & FL_BONUS);   /* puddles, bones */
        s.part = flat ? DOOMLINES_DIM : DOOMLINES_THINGS;
        s.hides = !flat;
        seen[n++] = s;
    }
    for (objtype *o = player->next; o && n < THINGS; o = o->next) {
        short shape = o->state->shapenum;

        if (!shape || !(o->flags & FL_VISABLE) || !project((float)o->x / 65536.0f, (float)o->y / 65536.0f, 0.25f, &s)) continue;
        if (shape == -1) shape = o->temp1;
        if (o->state->rotate) shape = (short)(shape + CalcRotate(o));
        s.shape = shape;
        s.key = 0;
        s.hides = (o->flags & FL_SHOOTABLE) != 0;               /* the dead hide nothing, */
        s.part = o->state->think || o->state->tictime || s.hides ? DOOMLINES_THINGS : DOOMLINES_DIM;    /* and are dim once they lie there */
        seen[n++] = s;
    }
    for (int i = 1; i < n; i++) {                               /* the nearest first */
        const sprite_t a = seen[i];
        int k = i;

        for (; k && seen[k - 1].w < a.w; k--) seen[k] = seen[k - 1];
        seen[k] = a;
    }
    for (int i = 0; i < n; i++) {
        const sprite_t *a = &seen[i];
        const uint8_t *t = wolftrace_sprite(a->shape);
        const float du = WIDE * a->w / 64.0f, dv = TALL * du;

        if (!t) continue;
        sprite(a->shape, t, a->u - 32.0f * du, 32.0f * dv, du, dv, a->w, a->part, a->hides);
        if (a->key) {                                           /* a key: its letter above it, never too small to be read */
            const float half = maxf(0.045f / RADIUS, 4.0f * dv), y = -12.0f * dv;
            float v[16][4], w;
            const int m = doomlines_letter(a->key, v, 16, &w);

            for (int k = 0; k < m; k++) draw(a->u + (v[k][0] - w / 2.0f) * half, y + v[k][1] * half, a->w, a->u + (v[k][2] - w / 2.0f) * half, y + v[k][3] * half, a->w, DOOMLINES_THINGS);
        }
    }
}

/* The weapons, drawn by hand over the game's: parts in its sprites' pixels, moved for each of the five frames as it moves
   them; what is below 64 is cut off. The knife from its point */
static const int8_t KNIFE[][4] = { { 0, 0, 0, 7 }, { 0, 7, 2, 9 }, { 2, 9, 8, 9 }, { 8, 9, 0, 0 }, { -1, 10, 12, 10 }, { 3, 10, 2, 13 }, { 2, 13, 5,
    16 }, { 5, 16, 7, 17 }, { 7, 17, 13, 15 }, { 13, 15, 12, 10 }, { 4, 13, 8, 13 }, { 7, 17, 9, 20 }, { 9, 20, 10, 26 }, { 13, 15, 19, 20 }, { 19,
    20, 24, 24 } };
static const int8_t BARREL[][4] = { { 31, 44, 31, 41 }, { 31, 41, 34, 41 }, { 34, 41, 34, 44 }, { 33, 41, 33, 39 } };
static const int8_t LONG[][4] = { { 31, 44, 31, 38 }, { 31, 38, 34, 38 }, { 34, 38, 34, 44 }, { 33, 38, 33, 36 } };
static const int8_t PISTOL[][4] = { { 29, 44, 36, 44 }, { 36, 44, 37, 47 }, { 37, 47, 37, 53 }, { 37, 53, 28, 53 }, { 28, 53, 28, 47 }, { 28, 47, 29,
    44 }, { 28, 49, 37, 49 }, { 31, 49, 31, 46 }, { 31, 46, 34, 46 }, { 34, 46, 34, 49 }, { 28, 50, 26, 50 }, { 26, 50, 25, 54 }, { 25, 54, 25, 58 },
    { 25, 58, 30, 60 }, { 30, 60, 35, 60 }, { 35, 60, 40, 58 }, { 40, 58, 40, 54 }, { 40, 54, 38, 50 }, { 38, 50, 37, 50 }, { 28, 53, 30, 55 }, { 30,
    55, 35, 55 }, { 35, 55, 37, 53 }, { 25, 58, 22, 61 }, { 22, 61, 18, 69 }, { 40, 58, 43, 61 }, { 43, 61, 49, 69 }, { 32, 60, 28, 69 }, { 33, 60,
    38, 69 } };
static const int8_t PISTOLFIRE[][4] = { { 29, 44, 27, 41 }, { 27, 41, 30, 40 }, { 30, 40, 29, 37 }, { 29, 37, 31, 38 }, { 31, 38, 33, 34 }, { 33, 34,
    34, 38 }, { 34, 38, 37, 37 }, { 37, 37, 36, 40 }, { 36, 40, 38, 41 }, { 38, 41, 36, 44 } };
static const int8_t MACHINE[][4] = { { 31, 48, 31, 46 }, { 34, 48, 34, 46 }, { 31, 48, 34, 48 }, { 34, 48, 36, 54 }, { 36, 54, 39, 60 }, { 39, 60, 42,
    69 }, { 31, 48, 30, 52 }, { 30, 52, 28, 57 }, { 28, 57, 26, 69 }, { 30, 52, 35, 52 }, { 29, 55, 36, 55 }, { 28, 58, 38, 58 }, { 29, 69, 31, 61 },
    { 31, 61, 35, 61 }, { 35, 61, 37, 69 }, { 28, 60, 22, 61 }, { 22, 61, 6, 69 } };
static const int8_t MACHINEFIRE[][4] = { { 29, 51, 25, 54 }, { 25, 54, 26, 49 }, { 26, 49, 14, 47 }, { 14, 47, 25, 45 }, { 25, 45, 26, 41 }, { 26, 41,
    30, 41 }, { 30, 41, 32, 33 }, { 32, 33, 35, 38 }, { 35, 38, 38, 37 }, { 38, 37, 38, 42 }, { 38, 42, 41, 45 }, { 41, 45, 52, 47 }, { 52, 47, 41, 49
    }, { 41, 49, 42, 54 }, { 42, 54, 36, 51 } };
static const int8_t CHAIN[][4] = { { 30, 44, 32, 42 }, { 32, 42, 33, 42 }, { 33, 42, 35, 44 }, { 22, 52, 23, 48 }, { 23, 48, 26, 45 }, { 26, 45, 29,
    44 }, { 29, 44, 36, 44 }, { 36, 44, 40, 46 }, { 40, 46, 42, 49 }, { 42, 49, 43, 52 }, { 24, 52, 26, 48 }, { 26, 48, 29, 46 }, { 29, 46, 36, 46 },
    { 36, 46, 39, 48 }, { 39, 48, 41, 52 }, { 22, 52, 21, 56 }, { 21, 56, 14, 65 }, { 43, 52, 43, 56 }, { 43, 56, 46, 58 }, { 46, 58, 51, 65 }, { 28,
    47, 23, 65 }, { 32, 46, 32, 65 }, { 36, 46, 41, 65 } };
static const int8_t CHAINFIRE[][4] = { { 21, 53, 18, 54 }, { 18, 54, 20, 50 }, { 20, 50, 12, 48 }, { 12, 48, 19, 45 }, { 19, 45, 17, 38 }, { 17, 38,
    25, 40 }, { 25, 40, 29, 36 }, { 29, 36, 32, 30 }, { 32, 30, 36, 36 }, { 36, 36, 39, 39 }, { 39, 39, 44, 35 }, { 44, 35, 43, 40 }, { 43, 40, 47, 41
    }, { 47, 41, 45, 45 }, { 45, 45, 52, 48 }, { 52, 48, 44, 50 }, { 44, 50, 45, 55 }, { 45, 55, 43, 53 } };
static const int8_t CHAINFIRE2[][4] = { { 22, 53, 16, 55 }, { 16, 55, 19, 50 }, { 19, 50, 12, 48 }, { 12, 48, 20, 45 }, { 20, 45, 20, 39 }, { 20, 39,
    27, 38 }, { 27, 38, 32, 26 }, { 32, 26, 37, 36 }, { 37, 36, 44, 36 }, { 44, 36, 43, 45 }, { 43, 45, 52, 48 }, { 52, 48, 45, 50 }, { 45, 50, 50, 55
    }, { 50, 55, 43, 53 } };
typedef struct { const int8_t (*l)[4]; uint8_t n; int8_t x, y; } part_t;
#define PART(a, x, y) { a, sizeof a / sizeof a[0], x, y }
static const part_t WEAPONS[NUMWEAPONS][5][3] = {
    { { PART(KNIFE, 43, 55) }, { PART(KNIFE, 37, 49) }, { PART(KNIFE, 32, 45) }, { PART(KNIFE, 28, 40) }, { PART(KNIFE, 32, 45) } },
    { { PART(PISTOL, 0, 6), PART(BARREL, 0, 6) }, { PART(PISTOL, 0, 0), PART(BARREL, 0, 0) }, { PART(PISTOL, 0, 0), PART(BARREL, 0, 0), PART(PISTOLFIRE, 0, 0) },
      { PART(PISTOL, 0, -3), PART(LONG, 0, -3) }, { PART(PISTOL, 0, 3), PART(BARREL, 0, 3) } },
    { { PART(MACHINE, 0, 6) }, { PART(MACHINE, 0, 0) }, { PART(MACHINE, 0, 0), PART(MACHINEFIRE, 0, 0) }, { PART(MACHINE, 0, -3) }, { PART(MACHINE, 0, 0) } },
    { { PART(CHAIN, 0, 11) }, { PART(CHAIN, 0, 0) }, { PART(CHAIN, 0, 0), PART(CHAINFIRE, 0, 0) }, { PART(CHAIN, 0, 0), PART(CHAINFIRE2, 0, 0) }, { PART(CHAIN, 0, 4) } },
};

int wolflines_weapon(int weapon, int frame, int8_t (*out)[4], int max)
{
    int n = 0;

    if (weapon < 0 || weapon >= NUMWEAPONS || frame < 0 || frame > 4) return 0;
    for (const part_t &p : WEAPONS[weapon][frame]) for (int i = 0; i < p.n && n < max; i++, n++)
        for (int k = 0; k < 4; k++) out[n][k] = (int8_t)(p.l[i][k] + (k & 1 ? p.y : p.x));
    return n;
}

static void weapon(void)
{
    static const short first[NUMWEAPONS] = { SPR_KNIFEREADY, SPR_PISTOLREADY, SPR_MACHINEGUNREADY, SPR_CHAINREADY };

    if (gamestate.weapon == wp_none || gamestate.victoryflag) return;
    if (const uint8_t *t = wolftrace_sprite(first[gamestate.weapon] + gamestate.weaponframe)) {
        const float dv = -2.0f * BOTTOM / 64.0f, du = dv / TALL;

        int8_t l[80][4];
        const int n = wolflines_weapon(gamestate.weapon, gamestate.weaponframe, l, 80);

        for (int i = 0; i < n; i++)
            draw(((float)l[i][0] - 32.0f) * du, -BOTTOM - (float)l[i][1] * dv, 100.0f, ((float)l[i][2] - 32.0f) * du, -BOTTOM - (float)l[i][3] * dv, 100.0f, DOOMLINES_OWN);
        hide(t, -32.0f * du, -BOTTOM, du, dv, 100.0f);          /* by the game's own pixels */
    }
}

/* ----------------------------------------------------------------- status */

/* Below the picture, on a scope in the lower corners: health behind a cross, ammunition behind a cartridge, the keys one
   has; a ring round it all when hit */
static void status(void)
{
    const float y = doomlines_wide ? -0.99f : -1.13f, h = 0.09f, left = doomlines_wide ? -1.22f : -0.46f, right = doomlines_wide ? 0.98f : 0.164f;
    char s[8];
    int n = 0;

    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, left, y + h / 2, left + 0.08f, y + h / 2);
    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, left + 0.04f, y + h / 2 - 0.04f, left + 0.04f, y + h / 2 + 0.04f);
    snprintf(s, sizeof s, "%d", gamestate.health);
    doomlines_text(s, left + 0.12f, y, h, DOOMLINES_OWN);
    if (gamestate.weapon != wp_knife && gamestate.weapon != wp_none) {
        static const float round[5][4] = { { 0, 0, 0, 0.6f }, { 0, 0.6f, 0.2f, 1 }, { 0.2f, 1, 0.4f, 0.6f }, { 0.4f, 0.6f, 0.4f, 0 }, { 0.4f, 0, 0, 0 } };

        for (const float *l : round) doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, right + l[0] * h, y + l[1] * h, right + l[2] * h, y + l[3] * h);
        snprintf(s, sizeof s, "%d", gamestate.ammo);
        doomlines_text(s, right + 0.076f, y, h, DOOMLINES_OWN);
    }
    if (gamestate.keys & 1) s[n++] = 'G';
    if (gamestate.keys & 2) s[n++] = 'S';
    s[n] = 0;
    doomlines_text(s, doomlines_wide ? left + 0.36f : 0.02f - doomlines_text_width(s, 0.075f) / 2.0f, y, 0.075f, DOOMLINES_OWN);
    if (damagecount > 0 && doomlines_wide) {
        const float x = RADIUS - 0.02f, e = DOOMLINES_HIGH - 0.02f;

        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, -x, -e, x, -e);
        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, x, -e, x, e);
        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, x, e, -x, e);
        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, -x, e, -x, -e);
    } else if (damagecount > 0) doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, 0.0f, 0.0f, 1.28f, 1.28f);
}

extern "C" int doomlines_wanted(void) { return wanted; }
extern "C" int doomlines_count(void) { return n_out; }

extern "C" void doomlines_begin(doomlines_shape_t *o, int max)
{
    out = o;
    max_out = max;
    n_out = wanted = cost = 0;
    doomlines_light = 16;
}

int wolflines_shapes(doomlines_shape_t *o, int max)
{
    doomlines_begin(o, max);
    n_things = n_covers = 0;
    vx = (float)viewx / 65536.0f; vy = (float)viewy / 65536.0f;
    vc = (float)viewcos / 65536.0f; vs = (float)viewsin / 65536.0f;
    look();
    weapon();
    sprites();
    status();
    walls();                    /* last, as they are the first to go if it gets too much */
    const int now[3] = { n_faces, n_things, n_covers };
    for (int i = 0; i < 3; i++) if (now[i] > wolflines_most[i]) wolflines_most[i] = now[i];
    return n_out;
}
