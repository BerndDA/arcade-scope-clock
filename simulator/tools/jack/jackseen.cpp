/* See jackseen.h. GPL-2.0-or-later, as FITD. */
#include "jackseen.h"

#include <float.h>
#include <math.h>
#include <string.h>

#include <algorithm>

#define BAND (20 * JACK_FINE)   /* rows for which how near is kept at a time */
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
static enum { NO_WALLS, WALLS, WALLS_THIN } walled;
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
    walled = NO_WALLS;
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
static void add(int kind, const float *p, int n, int color, int material, float size, float round)
{
    float x1 = FLT_MAX, x2 = -FLT_MAX, y1 = FLT_MAX, y2 = -FLT_MAX;

    for (int i = 0; i < n; i++) {
        x1 = std::min(x1, p[3 * i]); x2 = std::max(x2, p[3 * i]);
        y1 = std::min(y1, p[3 * i + 1]); y2 = std::max(y2, p[3 * i + 1]);
    }
    if (x2 + round < -1.0f || x1 - round > 321.0f || y2 + round < -1.0f || y1 - round > 201.0f) return;
    if (jack_n_prims >= JACK_PRIMS || jack_n_points + n > JACK_POINTS || jack_n_bodies >= JACK_BODIES) { jack_lost++; return; }
    jack_prims[jack_n_prims++] = { (uint8_t)kind, (uint8_t)color, (uint8_t)material, (uint8_t)n, (uint16_t)jack_n_points, size };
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

static inline void mark(int x, int y, float w, uint16_t id)
{
    if (x < 0 || x >= JACK_W || y < band || y >= band + BAND || w < nearest[y - band][x]) return;
    nearest[y - band][x] = w;
    jack_ids[y][x] = id;
}

/* Row by row, from its left to its right side. 1 / z is what is even over a polygon on the screen */
static void JACK_HOT triangle(const jack_point *a, const jack_point *b, const jack_point *c, uint16_t id)
{
    const float k = JACK_FINE, p[4][2] = { { a->x * k, a->y * k }, { b->x * k, b->y * k }, { c->x * k, c->y * k }, { a->x * k, a->y * k } };
    const float bx = p[1][0] - p[0][0], by = p[1][1] - p[0][1], cx = p[2][0] - p[0][0], cy = p[2][1] - p[0][1], area = bx * cy - by * cx;
    const int y1 = std::max(band, (int)ceilf(std::min({ p[0][1], p[1][1], p[2][1] }) - 0.5f)), y2 = std::min(band + BAND - 1, (int)floorf(std::max({ p[0][1], p[1][1], p[2][1] }) - 0.5f));

    if (y1 > y2 || fabsf(area) < 1e-6f) return;
    const float w = 1.0f / a->z, wb = 1.0f / b->z - w, wc = 1.0f / c->z - w, gx = (wb * cy - wc * by) / area, gy = (wc * bx - wb * cx) / area;
    float slope[3];

    for (int i = 0; i < 3; i++) slope[i] = p[i][1] != p[i + 1][1] ? (p[i + 1][0] - p[i][0]) / (p[i + 1][1] - p[i][1]) : 0.0f;
    for (int y = y1; y <= y2; y++) {
        const float py = (float)y + 0.5f;
        float l = FLT_MAX, r = -FLT_MAX;

        for (int i = 0; i < 3; i++) {
            const float v1 = p[i][1], v2 = p[i + 1][1];

            if (v1 == v2 || py < std::min(v1, v2) || py > std::max(v1, v2)) continue;
            const float x = p[i][0] + (py - v1) * slope[i];
            l = std::min(l, x);
            r = std::max(r, x);
        }
        if (l > r || l > (float)JACK_W || r < 0.0f) continue;
        const int x1 = l <= 0.5f ? 0 : (int)ceilf(l - 0.5f), x2 = r >= (float)JACK_W ? JACK_W - 1 : (int)floorf(r - 0.5f);
        float now = w + ((float)x1 + 0.5f - p[0][0]) * gx + (py - p[0][1]) * gy;
        float *n = &nearest[y - band][x1];
        uint16_t *o = &jack_ids[y][x1];

        for (int x = x1; x <= x2; x++, n++, o++, now += gx) if (now >= *n) { *n = now; *o = id; }
    }
}

static void JACK_HOT draw(const jack_prim &p, uint16_t id)
{
    const jack_point *q = &jack_points[p.first];

    if (p.kind == JACK_POLY) {
        for (int i = 2; i < p.n; i++) triangle(q, q + i - 1, q + i, id);
    } else if (p.kind == JACK_LINE) {
        const float dx = q[1].x - q[0].x, dy = q[1].y - q[0].y;
        const int n = (int)(JACK_FINE * std::max(fabsf(dx), fabsf(dy))) + 1;

        for (int i = 0; i <= n; i++) {
            const float t = (float)i / (float)n;
            mark((int)floorf(JACK_FINE * (q[0].x + dx * t)), (int)floorf(JACK_FINE * (q[0].y + dy * t)), 1.0f / (q[0].z + (q[1].z - q[0].z) * t), id);
        }
    } else {
        const float r = p.size * JACK_FINE, cx = q->x * JACK_FINE, cy = q->y * JACK_FINE, rx = std::max(r * 1.2f, 0.5f), ry = std::max(r, 0.5f);     /* round on a 4:3 screen */

        for (int b = std::max(band, (int)(cy - ry)); b <= std::min(band + BAND - 1, (int)(cy + ry)); b++) for (int a = std::max(0, (int)(cx - rx)); a <= std::min(JACK_W - 1, (int)(cx + rx)); a++) {
            const float u = ((float)a + 0.5f - cx) / rx, v = ((float)b + 0.5f - cy) / ry;
            if (u * u + v * v <= 1.0f) mark(a, b, 1.0f / q->z, id);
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
    memset(jack_ids, 0, sizeof jack_ids);
    int left = JACK_W, right = 0;               /* where bodies are */
    for (int i = 0; walled != NO_WALLS && i < jack_n_prims; i++) {
        const jack_prim &p = jack_prims[i];
        const float r = p.kind == JACK_BALL ? p.size * 1.2f + 1.0f : 1.0f;

        for (int k = p.first; k < p.first + p.n; k++) {
            left = std::min(left, (int)(std::clamp(jack_points[k].x - r, 0.0f, 320.0f) * JACK_FINE));
            right = std::max(right, (int)(std::clamp(jack_points[k].x + r, 0.0f, 320.0f) * JACK_FINE));
        }
    }
    for (band = 0; band < JACK_H && jack_n_prims; band += BAND) {
        int h = 0;

        if (walled == NO_WALLS) memset(nearest, 0, sizeof nearest);
        else for (int y = 0; y < BAND; y++) {           /* what is behind a wall isn't seen */
            const uint16_t *w = walls[(band + y) / (2 * JACK_FINE)];
            for (int x = left; x < right; x++) nearest[y][x] = (float)w[x / (2 * JACK_FINE)] * (1.0f / WALL_ONE);
        }
        for (int i = 0; i <= jack_n_prims; i++) {
            for (; h < n_hides && hides[h].before <= i; h++) hide(hides[h].mask, hides[h].clip);
            if (i < jack_n_prims) draw(jack_prims[i], (uint16_t)(i + 1));
        }
    }
}

/* ---- A flight's walls ---- */

void JACK_HOT jack_wall(const jack_point *p, int n)
{
    float best = 0.0f, gx = 0.0f, gy = 0.0f, w0, slope[8], y1 = FLT_MAX, y2 = -FLT_MAX;

    if (walled == NO_WALLS) { memset(walls, 0, sizeof walls); walled = WALLS; }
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
    for (int i = 0; i < n; i++) {
        const jack_point &a = p[i], &b = p[(i + 1) % n];

        slope[i] = a.y != b.y ? (b.x - a.x) / (b.y - a.y) : 0.0f;
        y1 = std::min(y1, a.y);
        y2 = std::max(y2, a.y);
    }
    const int from = y1 <= 1.0f ? 0 : (int)ceilf((y1 - 1.0f) * 0.5f), to = y2 >= 199.0f ? WALL_H - 1 : (int)floorf((y2 - 1.0f) * 0.5f);
    for (int row = from; row <= to; row++) {
        const float y = 2.0f * (float)row + 1.0f;
        float l = FLT_MAX, r = -FLT_MAX;

        for (int i = 0; i < n; i++) {
            const jack_point &a = p[i], &b = p[(i + 1) % n];
            if ((a.y <= y) == (b.y <= y)) continue;
            const float x = a.x + (y - a.y) * slope[i];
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

/* Each point's farthest neighbour: so a line on a wall's edge isn't lost in it */
static void JACK_HOT thin(void)
{
    uint16_t above[WALL_W], here[WALL_W];

    memcpy(above, walls[0], sizeof above);
    for (int y = 0; y < WALL_H; y++) {
        const uint16_t *below = walls[std::min(y + 1, WALL_H - 1)];

        memcpy(here, walls[y], sizeof here);
        for (int x = 0; x < WALL_W; x++) walls[y][x] = std::min({ here[x], here[std::max(x - 1, 0)], here[std::min(x + 1, WALL_W - 1)], above[x], below[x] });
        memcpy(above, here, sizeof above);
    }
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

bool JACK_HOT jack_open(float x, float y, float w)
{
    const int px = (int)(x * JACK_FINE), py = (int)(y * JACK_FINE);

    if (x < 0.0f || y < 0.0f || px >= JACK_W || py >= JACK_H) return false;
    if (walled == WALLS) { thin(); walled = WALLS_THIN; }
    if (walled && (float)walls[py / (2 * JACK_FINE)][px / (2 * JACK_FINE)] * 0.96f > w * WALL_ONE) return false;
    const int id = jack_ids[py][px];
    return !id || near(px, py, id) * 0.96f <= w;
}
