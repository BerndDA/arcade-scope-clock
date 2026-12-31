/* See jackseen.h. GPL-2.0-or-later, as FITD. */
#include "jackseen.h"

#include <float.h>
#include <math.h>
#include <string.h>

#include <algorithm>

#define BAND (20 * JACK_FINE)   /* rows for which how near is kept at a time */
#define BANDS (JACK_H / BAND)
#define HIDES 120

jack_prim jack_prims[JACK_PRIMS];
jack_point jack_points[JACK_POINTS];
jack_body jack_bodies[JACK_BODIES];
int jack_n_prims, jack_n_points, jack_n_bodies, jack_lost;
uint16_t jack_ids[JACK_H][JACK_W];

static float nearest[BAND][JACK_W];              /* 1 / z of what is seen there */
static struct { const uint16_t *mask; int before; int16_t clip[4]; } hides[HIDES];
static int n_hides;
static bool seen, fresh;

/* A flight's walls: 1 / z, WALL_ONE is 1; at half the game's points */
#define WALL_W 160
#define WALL_H 100
#define WALL_ONE 3.9e6f
static uint16_t walls[WALL_H][WALL_W];
static bool walled, kept;                      /* there are some; of an earlier frame, still good */
static float top, bottom;                       /* of the body being drawn */

static void body_new(void)
{
    if (jack_n_bodies < JACK_BODIES) jack_bodies[jack_n_bodies].from = jack_n_prims;
    top = 200.0f;
    bottom = 0.0f;
}

float jack_nearer = 1.0f;

void jack_new(void)
{
    jack_n_prims = jack_n_points = jack_n_bodies = n_hides = 0;
    seen = false;
    kept |= walled;
    walled = false;
    body_new();
}

void jack_body_end(void)
{
    if (jack_n_bodies >= JACK_BODIES) { jack_lost++; return; }
    jack_body &b = jack_bodies[jack_n_bodies];

    b.to = jack_n_prims;
    b.top = top;
    b.bottom = bottom;
    if (b.to > b.from) jack_n_bodies++;
    body_new();
}

/* Kept only if it may be on the screen (round: a ball reaches beyond its point) */
static void JACK_HOT add(int kind, const float *p, int n, int color, int material, float size, float round)
{
    float x1 = FLT_MAX, x2 = -FLT_MAX, y1 = FLT_MAX, y2 = -FLT_MAX;

    for (int i = 0; i < n; i++) {
        x1 = std::min(x1, p[3 * i]); x2 = std::max(x2, p[3 * i]);
        y1 = std::min(y1, p[3 * i + 1]); y2 = std::max(y2, p[3 * i + 1]);
    }
    if (x2 + round < -1.0f || x1 - round > 321.0f || y2 + round < -1.0f || y1 - round > 201.0f) return;
    if (jack_n_prims >= JACK_PRIMS || jack_n_points + n > JACK_POINTS || jack_n_bodies >= JACK_BODIES) { jack_lost++; return; }
    jack_prims[jack_n_prims++] = { (uint8_t)kind, (uint8_t)color, (uint8_t)material, (uint8_t)n, (uint16_t)jack_n_points, false, size };
    for (int i = 0; i < n; i++) jack_points[jack_n_points++] = { p[3 * i], p[3 * i + 1], p[3 * i + 2] * jack_nearer };
}

static void high(const float *p, int n) { for (int i = 0; i < n; i++) { top = std::min(top, p[3 * i + 1]); bottom = std::max(bottom, p[3 * i + 1]); } }

void jack_poly(const float *p, int n, int color, int material)
{
    float area = 0.0f;

    for (int i = 0; i < n; i++) {
        const float *a = p + 3 * i, *b = p + 3 * ((i + 1) % n);

        if (a[2] <= 0.0f) return;                               /* (behind the eye: the engine puts it at -10000) */
        area += a[0] * b[1] - b[0] * a[1];
    }
    high(p, n);
    if (area > 0.0f) add(JACK_POLY, p, n, color, material, 0.0f, 0.0f);         /* else its back */
}

bool JACK_HOT jack_face(const float (*points)[3], const uint8_t *corner, int n, int color, int material)
{
    float area = 0.0f, y1 = top, y2 = bottom;
    const float *a = points[corner[0]];

    for (int i = 0; i < n; i++) {
        const float *b = points[corner[i + 1 < n ? i + 1 : 0]];

        if (a[2] <= 100.0f) return false;
        area += a[0] * b[1] - b[0] * a[1];
        y1 = std::min(y1, a[1]);
        y2 = std::max(y2, a[1]);
        a = b;
    }
    top = y1;
    bottom = y2;
    if (area <= 0.0f) return true;
    float p[3 * 20];
    for (int i = 0; i < n; i++) memcpy(p + 3 * i, points[corner[i]], 3 * sizeof *p);
    add(JACK_POLY, p, n, color, material, 0.0f, 0.0f);
    return true;
}

void jack_line(const float *p, int color)
{
    if (p[2] <= 0.0f || p[5] <= 0.0f || fabsf(p[0]) > 5000.0f || fabsf(p[3]) > 5000.0f) return;
    high(p, 2);
    add(JACK_LINE, p, 2, color, 0, 0.0f, 0.0f);
}

void jack_ball(const float *p, int color, int material, float size)
{
    if (p[2] <= 0.0f) return;
    high(p, 1);
    add(JACK_BALL, p, 1, color, material, size, size * 1.2f + 1.0f);
}

void jack_hide(const uint16_t *mask, int l, int t, int r, int b)
{
    if (n_hides >= HIDES) { jack_lost++; return; }
    hides[n_hides++] = { mask, jack_n_prims, { (int16_t)std::max(0, JACK_FINE * (l - 1)), (int16_t)std::max(0, JACK_FINE * (t - 1)), (int16_t)std::min(JACK_W, JACK_FINE * (r + 1)), (int16_t)std::min(JACK_H, JACK_FINE * (b + 1)) } };
}

/* ---- The bands ---- */

static int band;                                  /* the band's first row */

/* What is behind a wall isn't seen: 1 / z of the wall at a point */
static uint16_t no_wall[WALL_W];
static inline const uint16_t *wall_row(int y) { return walled ? walls[y / (2 * JACK_FINE)] : no_wall; }
static inline float wall_at(const uint16_t *row, int x) { return (float)row[x / (2 * JACK_FINE)] * (1.0f / WALL_ONE); }

static inline void mark(int x, int y, float w, uint16_t id, bool &seen)
{
    if (x < 0 || x >= JACK_W || y < band || y >= band + BAND || w < nearest[y - band][x] || w < wall_at(wall_row(y), x)) return;
    nearest[y - band][x] = w;
    jack_ids[y][x] = id;
    seen = true;
}

/* Row by row, from its left to its right side. 1 / z is what is even over a polygon on the screen */
static void JACK_HOT triangle(const jack_point *a, const jack_point *b, const jack_point *c, uint16_t id, bool &seen)
{
    const float k = JACK_FINE, p[4][2] = { { a->x * k, a->y * k }, { b->x * k, b->y * k }, { c->x * k, c->y * k }, { a->x * k, a->y * k } };
    const float bx = p[1][0] - p[0][0], by = p[1][1] - p[0][1], cx = p[2][0] - p[0][0], cy = p[2][1] - p[0][1], area = bx * cy - by * cx;
    const int y1 = std::max(band, (int)ceilf(std::min(std::min(p[0][1], p[1][1]), p[2][1]) - 0.5f)), y2 = std::min(band + BAND - 1, (int)floorf(std::max(std::max(p[0][1], p[1][1]), p[2][1]) - 0.5f));

    if (y1 > y2 || fabsf(area) < 1e-6f) return;
    const float w = 1.0f / a->z, wb = 1.0f / b->z - w, wc = 1.0f / c->z - w, gx = (wb * cy - wc * by) / area, gy = (wc * bx - wb * cx) / area;
    struct { float x, y, slope, from, to; } side[3];    /* but level ones */
    int sides = 0;

    for (int i = 0; i < 3; i++) if (p[i][1] != p[i + 1][1])
        side[sides++] = { p[i][0], p[i][1], (p[i + 1][0] - p[i][0]) / (p[i + 1][1] - p[i][1]), std::min(p[i][1], p[i + 1][1]), std::max(p[i][1], p[i + 1][1]) };
    for (int y = y1; y <= y2; y++) {
        const float py = (float)y + 0.5f;
        float l = FLT_MAX, r = -FLT_MAX;

        for (int i = 0; i < sides; i++) {
            if (py < side[i].from || py > side[i].to) continue;
            const float x = side[i].x + (py - side[i].y) * side[i].slope;
            l = std::min(l, x);
            r = std::max(r, x);
        }
        if (l > r || l > (float)JACK_W || r < 0.0f) continue;
        const int x1 = l <= 0.5f ? 0 : (int)ceilf(l - 0.5f), x2 = r >= (float)JACK_W ? JACK_W - 1 : (int)floorf(r - 0.5f);
        float now = w + ((float)x1 + 0.5f - p[0][0]) * gx + (py - p[0][1]) * gy;
        float *n = &nearest[y - band][x1];
        uint16_t *o = &jack_ids[y][x1];
        const uint16_t *wall = wall_row(y);
        bool any = false;
        for (int x = x1; x <= x2; x++, n++, o++, now += gx) if (now >= *n && now >= wall_at(wall, x)) { *n = now; *o = id; any = true; }
        if (any) seen = true;
    }
}

static void JACK_HOT draw(jack_prim &p, uint16_t id)
{
    const jack_point *q = &jack_points[p.first];

    if (p.kind == JACK_POLY) {
        for (int i = 2; i < p.n; i++) triangle(q, q + i - 1, q + i, id, p.seen);
    } else if (p.kind == JACK_LINE) {
        const float dx = q[1].x - q[0].x, dy = q[1].y - q[0].y;
        const int n = (int)(JACK_FINE * std::max(fabsf(dx), fabsf(dy))) + 1;

        for (int i = 0; i <= n; i++) {
            const float t = (float)i / (float)n;
            mark((int)floorf(JACK_FINE * (q[0].x + dx * t)), (int)floorf(JACK_FINE * (q[0].y + dy * t)), 1.0f / (q[0].z + (q[1].z - q[0].z) * t), id, p.seen);
        }
    } else {
        const float r = p.size * JACK_FINE, cx = q->x * JACK_FINE, cy = q->y * JACK_FINE, rx = std::max(r * 1.2f, 0.5f), ry = std::max(r, 0.5f);     /* round on a 4:3 screen */

        for (int b = std::max(band, (int)(cy - ry)); b <= std::min(band + BAND - 1, (int)(cy + ry)); b++) for (int a = std::max(0, (int)(cx - rx)); a <= std::min(JACK_W - 1, (int)(cx + rx)); a++) {
            const float u = ((float)a + 0.5f - cx) / rx, v = ((float)b + 0.5f - cy) / ry;
            if (u * u + v * v <= 1.0f) mark(a, b, 1.0f / q->z, id, p.seen);
        }
    }
}

static void hide(const uint16_t *m, const int16_t *clip)
{
    const uint16_t *at = m + 2, *run = at + m[1] + 1;

    for (int y = std::max<int>(clip[1], band); y < std::min<int>(clip[3], band + BAND); y++) {
        const int row = y / JACK_FINE - m[0];

        if (row < 0 || row >= m[1]) continue;
        for (int i = at[row]; i < at[row + 1]; i++) {
            const int a = std::max<int>(clip[0], run[2 * i] * JACK_FINE), b = std::min<int>(clip[2], run[2 * i + 1] * JACK_FINE);
            if (b > a) memset(&jack_ids[y][a], 0, (size_t)(b - a) * sizeof jack_ids[0][0]);
        }
    }
}

void JACK_HOT jack_see(void)
{
    if (seen) return;
    seen = fresh = true;
    static int wide[BANDS][2];                  /* what the last frame wrote in each band */
    for (int b = 0; b < BANDS; b++) {
        for (int y = b * BAND; y < (b + 1) * BAND && wide[b][1] > wide[b][0]; y++) memset(&jack_ids[y][wide[b][0]], 0, (size_t)(wide[b][1] - wide[b][0]) * sizeof jack_ids[0][0]);
        wide[b][0] = wide[b][1] = 0;
    }
    static uint8_t reach[JACK_PRIMS][2];        /* each one's bands, the first and the last */
    int left[BANDS], right[BANDS];              /* where bodies are in each */
    for (int i = 0; i < BANDS; i++) { left[i] = JACK_W; right[i] = 0; }
    for (int i = 0; i < jack_n_prims; i++) {
        const jack_prim &p = jack_prims[i];
        const float r = p.kind == JACK_BALL ? p.size * 1.2f + 1.0f : 1.0f;
        float x1 = FLT_MAX, x2 = -FLT_MAX, y1 = FLT_MAX, y2 = -FLT_MAX;

        for (const jack_point *q = &jack_points[p.first], *e = q + p.n; q < e; q++) {
            x1 = std::min(x1, q->x); x2 = std::max(x2, q->x);
            y1 = std::min(y1, q->y); y2 = std::max(y2, q->y);
        }
        const int l = (int)(std::clamp(x1 - r, 0.0f, 320.0f) * JACK_FINE), g = (int)(std::clamp(x2 + r, 0.0f, 320.0f) * JACK_FINE);
        reach[i][0] = (uint8_t)((int)(std::clamp(y1 - r, 0.0f, 199.0f) * JACK_FINE) / BAND);
        reach[i][1] = (uint8_t)((int)(std::clamp(y2 + r, 0.0f, 199.0f) * JACK_FINE) / BAND);
        for (int b = reach[i][0]; b <= reach[i][1]; b++) { left[b] = std::min(left[b], l); right[b] = std::max(right[b], g); }
    }
    for (int k = 0; k < BANDS; k++) {
        if (left[k] >= right[k]) continue;      /* nobody there */
        wide[k][0] = std::max(0, left[k] - 1);
        wide[k][1] = std::min(JACK_W, right[k] + 1);
        int h = 0;

        band = k * BAND;
        for (int y = 0; y < BAND; y++) memset(&nearest[y][left[k]], 0, (size_t)(right[k] - left[k]) * sizeof nearest[0][0]);
        for (int i = 0; i <= jack_n_prims; i++) {
            for (; h < n_hides && hides[h].before <= i; h++) hide(hides[h].mask, hides[h].clip);
            if (i < jack_n_prims && reach[i][0] <= k && k <= reach[i][1]) draw(jack_prims[i], (uint16_t)(i + 1));
        }
    }
}

/* ---- A flight's walls ---- */

void jack_walls_again(void) { walled = kept; }

void JACK_HOT jack_wall(const jack_point *p, int n)
{
    float best = 0.0f, gx = 0.0f, gy = 0.0f, w0, x1 = FLT_MAX, x2 = -FLT_MAX, y1 = FLT_MAX, y2 = -FLT_MAX;

    if (!walled) { memset(walls, 0, sizeof walls); walled = true; kept = false; }
    for (int i = 0; i < n; i++) { x1 = std::min(x1, p[i].x); x2 = std::max(x2, p[i].x); y1 = std::min(y1, p[i].y); y2 = std::max(y2, p[i].y); }
    if (x1 >= 319.0f || x2 < 1.0f || y1 > 199.0f || y2 < 1.0f) return;          /* beside the picture */
    for (int i = 2; i < n; i++) {               /* 1 / z over the screen, by its largest triangle */
        const float bx = p[i - 1].x - p->x, by = p[i - 1].y - p->y, cx = p[i].x - p->x, cy = p[i].y - p->y, area = bx * cy - by * cx;
        const float wb = 1.0f / p[i - 1].z - 1.0f / p->z, wc = 1.0f / p[i].z - 1.0f / p->z;

        if (fabsf(area) <= best) continue;
        best = fabsf(area);
        gx = (wb * cy - wc * by) / area;
        gy = (wc * bx - wb * cx) / area;
    }
    if (best < 1e-3f) return;
    w0 = 1.0f / p->z - p->x * gx - p->y * gy;
    const int from = y1 <= 1.0f ? 0 : (int)ceilf((y1 - 1.0f) * 0.5f), to = y2 >= 199.0f ? WALL_H - 1 : (int)floorf((y2 - 1.0f) * 0.5f);
    struct { float x, y, slope; int from, to; } side[8];        /* those that cross a row, which ones */
    int sides = 0;
    for (int i = 0; i < n; i++) {
        const jack_point &a = p[i], &b = p[i + 1 < n ? i + 1 : 0];
        const float high = std::min(a.y, b.y), low = std::max(a.y, b.y);
        const int f = high <= 1.0f ? 0 : (int)ceilf((high - 1.0f) * 0.5f), t = low > 199.0f ? WALL_H - 1 : (int)ceilf((low - 1.0f) * 0.5f) - 1;

        if (f <= t) side[sides++] = { a.x, a.y, (b.x - a.x) / (b.y - a.y), f, t };
    }
    for (int row = from; row <= to; row++) {
        const float y = 2.0f * (float)row + 1.0f;
        float l = FLT_MAX, r = -FLT_MAX;

        for (int i = 0; i < sides; i++) {
            if (row < side[i].from || row > side[i].to) continue;
            const float x = side[i].x + (y - side[i].y) * side[i].slope;
            l = std::min(l, x);
            r = std::max(r, x);
        }
        if (l > r || l >= 319.0f || r < 1.0f) continue;
        const int x1 = l <= 1.0f ? 0 : (int)ceilf((l - 1.0f) * 0.5f), x2 = r >= 319.0f ? WALL_W - 1 : (int)floorf((r - 1.0f) * 0.5f);
        /* 8 more bits below; it stays within 0 to 1 as the corners do */
        const float one = WALL_ONE * 256.0f, w = (w0 + (2.0f * (float)x1 + 1.0f) * gx + y * gy) * one;
        int32_t now = (int32_t)w, step = (int32_t)(2.0f * gx * one);
        uint16_t *o = &walls[row][x1];

        for (int k = x2 - x1; k >= 0; k--, o++, now += step) if ((now >> 8) > *o) *o = (uint16_t)std::min<int32_t>(now >> 8, 65535);
    }
}

/* Whether a wall is before 1 / z = w there and at the four points beside it: so a line on a wall's edge isn't lost in it */
static inline bool behind_wall(int x, int y, float w)
{
    const uint16_t *o = &walls[y][x];
    const auto before = [w](uint16_t v) { return (float)v * 0.96f > w; };

    return before(*o) && (!x || before(o[-1])) && (x == WALL_W - 1 || before(o[1])) && (!y || before(o[-WALL_W])) && (y == WALL_H - 1 || before(o[WALL_W]));
}

/* 1 / z of the body's polygon seen there. The last few are kept: one line passes few */
static float JACK_HOT near(int x, int y, int id)
{
    static struct { const jack_prim *p; float w, gx, gy; } known[16];
    const jack_prim *p = &jack_prims[id - 1];
    const jack_point *q = &jack_points[p->first];
    auto &k = known[id & 15];

    if (p->kind != JACK_POLY) return 1.0f / q->z;
    if (fresh) { for (auto &o : known) o.p = nullptr; fresh = false; }
    if (k.p != p) {
        float best = 0.0f;

        k = { p, 1.0f / q->z, 0.0f, 0.0f };
        for (int i = 2; i < p->n; i++) {        /* its largest triangle */
            const float bx = q[i - 1].x - q->x, by = q[i - 1].y - q->y, cx = q[i].x - q->x, cy = q[i].y - q->y, area = bx * cy - by * cx;
            const float wb = 1.0f / q[i - 1].z - 1.0f / q->z, wc = 1.0f / q[i].z - 1.0f / q->z;

            if (fabsf(area) <= best) continue;
            best = fabsf(area);
            k.gx = (wb * cy - wc * by) / area;
            k.gy = (wc * bx - wb * cx) / area;
            k.w = 1.0f / q->z - q->x * k.gx - q->y * k.gy;
        }
    }
    return k.w + ((float)x + 0.5f) / JACK_FINE * k.gx + ((float)y + 0.5f) / JACK_FINE * k.gy;
}

bool JACK_HOT jack_hidden(const float (*p)[3], int n, float ball)
{
    float x1 = FLT_MAX, x2 = -FLT_MAX, y1 = FLT_MAX, y2 = -FLT_MAX, z = FLT_MAX;

    for (const float (*end)[3] = p + n; p < end; p++) {
        const float *q = *p;

        if (q[2] <= 100.0f) continue;
        x1 = std::min(x1, q[0]); x2 = std::max(x2, q[0]);
        y1 = std::min(y1, q[1]); y2 = std::max(y2, q[1]);
        z = std::min(z, q[2]);
    }
    if (z == FLT_MAX) return true;
    const float round = ball / z * 1.2f + 3.0f;
    x1 -= round; x2 += round; y1 -= round; y2 += round;
    if (x2 < 0.0f || x1 > 320.0f || y2 < 0.0f || y1 > 200.0f) return true;
    if (!walled) return false;
    const int l = (int)(std::max(x1, 0.0f) * 0.5f), r = std::min((int)(x2 * 0.5f), WALL_W - 1), b = std::min((int)(y2 * 0.5f), WALL_H - 1);
    const int w = (int)(WALL_ONE / (z * jack_nearer) * 1.001f) + 1;     /* its nearest point */
    for (int y = (int)(std::max(y1, 0.0f) * 0.5f); y <= b; y++) for (const uint16_t *o = &walls[y][l], *end = &walls[y][r]; o <= end; o++) if (*o <= w) return false;
    return true;
}

bool JACK_HOT jack_open(float x, float y, float w)
{
    const int px = (int)(x * JACK_FINE), py = (int)(y * JACK_FINE);

    if (x < 0.0f || y < 0.0f || px >= JACK_W || py >= JACK_H) return false;
    if (walled && behind_wall(px / (2 * JACK_FINE), py / (2 * JACK_FINE), w * WALL_ONE)) return false;
    const int id = jack_ids[py][px];
    return !id || near(px, py, id) * 0.96f <= w;
}
