/*
 * GTA 1's city as lines for the clock (gtacity.h).
 *
 * The map (.CMP, version 331): a header of 28 bytes, then for each of the 256 x 256 columns a u32 offset
 * into the column data, [y][x]. A column there: u16 the empty levels at its top (0 to 5), then a u16 block
 * number for each level below, from the top. Level 0 is the highest, 5 the lowest (almost always empty);
 * the street's surface is the lid of the level-4 block, so a car drives in level 3. A block: u16 its type
 * (bits 4-6: 0 air, 1 water, 2 road, 3 pavement, 4 field, 5 building; bit 7 flat), u8 more bits, then the
 * textures of its left, right, top and bottom side and its lid (0: none). Checked against the
 * game's own printed map: the park and the rivers of Liberty City are where they are there.
 *
 * The picture: the camera looks straight down from its height, so a point h blocks above the street is
 * drawn (height / (height - h)) times as far from the middle, as GTA leans its buildings. It may turn
 * (GTA's doesn't): the view's angle is the direction at the top of the picture. Drawn are the
 * edges where something changes: the outline of each roof at its height, where it meets a lower one or the
 * street; on the ground the kerbs (road beside anything else) and the shores, at the surface's own height:
 * bridges, ramps (GTA's slopes) and the steps between. Each run of the same edge along a row or column of
 * blocks, at the same slope, is one stroke. What a building hides behind it is left out (hidden()).
 */
#include <math.h>
#include <string.h>

#include "gtacity.h"

#define CUT 1.3f                /* the round screen */
#define SHORE 0x100             /* edge(): water beside land */

static gtacity_shape_t *out_;
static int n_, max_;
static gtacity_view_t view;

/* ---------------------------------------------------------------- the map */

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

int gtacity_load(gtacity_map_t *m, const uint8_t *cmp, size_t len)
{
    const uint8_t *col, *blk;
    uint32_t col_size, blk_size;
    int x, y;

    if (len < 28 + 4 * GTACITY_N * GTACITY_N || u32(cmp) != 331) {
        return -1;
    }
    col_size = u32(cmp + 16);
    blk_size = u32(cmp + 20);
    col = cmp + 28 + 4 * GTACITY_N * GTACITY_N;
    blk = col + col_size;
    if ((size_t)(blk - cmp) + blk_size > len) {
        return -1;
    }
    memset(m, 0, sizeof *m);
    for (y = 0; y < GTACITY_N; y++) {
        for (x = 0; x < GTACITY_N; x++) {
            uint32_t at = u32(cmp + 28 + 4 * (y * GTACITY_N + x));
            int top, z, kind = GTACITY_K_AIR, roof = 0, floor = 0, slope = 0, lanes = 0, over = 0;

            if (at + 2 > col_size || (top = u16(col + at)) > 5 || at + 2 + 2 * (6 - top) > col_size) {
                return -1;
            }
            for (z = top; z < 6; z++) {
                unsigned b = u16(col + at + 2 + 2 * (z - top));
                unsigned type, t;

                if (8 * b + 8 > blk_size) {
                    return -1;
                }
                type = u16(blk + 8 * b);
                t = type >> 4 & 7;
                if (t == GTACITY_K_BUILDING && z <= 3 && roof == 0) {
                    roof = 4 - z;
                }
                /* above the street, a flat block with a lid is something overhead: the elevated railway's
                   girders, in level 2. Its lid is at the block's top */
                if ((type & 0x80) && z < 3 && t != GTACITY_K_BUILDING) {
                    if (over == 0 && kind == GTACITY_K_AIR && blk[8 * b + 7] != 0) {
                        over = 4 - z;
                    }
                    continue;
                }
                /* the surface: the highest water, road, pavement or field. In level z its floor is 3 - z blocks
                   above the street (a bridge's deck: level 1), water's (level 4) at the street */
                if (kind == GTACITY_K_AIR && t >= GTACITY_K_WATER && t <= GTACITY_K_FIELD) {
                    kind = (int)t;
                    floor = z <= 3 ? 3 - z : 0;
                    slope = type >> 8 & 63;
                    lanes = t == GTACITY_K_ROAD ? type & 15 : 0;
                }
            }
            m->kind[y][x] = (uint8_t)(roof ? GTACITY_K_BUILDING : kind);
            m->floor[y][x] = (uint8_t)floor;
            m->slope[y][x] = (uint8_t)slope;
            m->lanes[y][x] = (uint8_t)lanes;
            m->over[y][x] = (uint8_t)(roof ? 0 : over);
            m->roof[y][x] = (uint8_t)roof;
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- strokes */

static void add(int kind, int mask, int part, float a, float b, float c, float d)
{
    gtacity_shape_t *s;

    if (n_ >= max_) {
        return;
    }
    s = &out_[n_++];
    s->kind = (uint8_t)kind;
    s->mask = (uint8_t)mask;
    s->part = (uint8_t)part;
    s->v[0] = a;
    s->v[1] = b;
    s->v[2] = c;
    s->v[3] = d;
}

/* A stroke in picture units, its part inside the round screen */
static void unit_line(float x1, float y1, float x2, float y2, int part)
{
    float dx = x2 - x1, dy = y2 - y1, a = dx * dx + dy * dy;
    float b = x1 * dx + y1 * dy, d = b * b - a * (x1 * x1 + y1 * y1 - CUT * CUT), t0, t1;

    if (a < 1e-10f || d <= 0.0f) {
        return;
    }
    t0 = fmaxf(0.0f, (-b - sqrtf(d)) / a);
    t1 = fminf(1.0f, (-b + sqrtf(d)) / a);
    if (t0 < t1) {
        add(GTACITY_LINE, 0xff, part, x1 + t0 * dx, y1 + t0 * dy, x1 + t1 * dx, y1 + t1 * dy);
    }
}

/* A point of the map (blocks; h above the street) in picture units */
static float cos_a, sin_a;

static void project(float x, float y, float h, float *u, float *v)
{
    float k = view.scale * view.height / fmaxf(view.height - h, 0.5f), dx = x - view.x, dy = y - view.y;

    *u = (dx * cos_a + dy * sin_a) * k;
    *v = (dx * sin_a - dy * cos_a) * k;
}

static void line3_seen(float x1, float y1, float h1, float x2, float y2, float h2, int part)
{
    float a, b, c, d;

    project(x1, y1, h1, &a, &b);
    project(x2, y2, h2, &c, &d);
    unit_line(a, b, c, d, part);
}

/* Hidden lines: a point is hidden when a building stands higher than the line of sight from it to the
   camera, somewhere on the way. Looking down, that way is short: the line climbs from the point's height
   to the highest roof (4 blocks) within (4 - h) / (camera - h) of the way. Walked in quarter blocks */
static const gtacity_map_t *map_;
static int hide;

static int hidden(float x, float y, float h)
{
    float dx = view.x - x, dy = view.y - y, rise = view.height - h, t_end, step;
    int i, n;

    if (rise <= 0.5f || h >= 4.0f) {
        return 0;
    }
    t_end = (4.0f - h) / rise;
    n = (int)ceilf(sqrtf(dx * dx + dy * dy) * t_end * 4.0f);
    step = n > 0 ? t_end / (float)n : 0.0f;
    for (i = 1; i <= n; i++) {
        float t = step * (float)i, px = x + dx * t, py = y + dy * t;
        int cx = (int)floorf(px), cy = (int)floorf(py);

        if (cx >= 0 && cy >= 0 && cx < GTACITY_N && cy < GTACITY_N && (float)map_->roof[cy][cx] > h + rise * t + 1e-3f) {
            return 1;
        }
    }
    return 0;
}

/* A stroke in the map, as far as it is seen: in pieces of a quarter block, each run of seen ones one stroke */
static void line3(float x1, float y1, float h1, float x2, float y2, float h2, int part)
{
    float len = sqrtf((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1) + (h2 - h1) * (h2 - h1));
    int n = (int)ceilf(len * 4.0f), i, from = -1;

    if (!hide || n < 1) {
        line3_seen(x1, y1, h1, x2, y2, h2, part);
        return;
    }
    for (i = 0; i <= n; i++) {
        float t = ((float)i + 0.5f) / (float)n;
        int seen = i < n && !hidden(x1 + (x2 - x1) * t, y1 + (y2 - y1) * t, h1 + (h2 - h1) * t);

        if (seen && from < 0) {
            from = i;
        } else if (!seen && from >= 0) {
            float a = (float)from / (float)n, b = (float)i / (float)n;

            line3_seen(x1 + (x2 - x1) * a, y1 + (y2 - y1) * a, h1 + (h2 - h1) * a,
                       x1 + (x2 - x1) * b, y1 + (y2 - y1) * b, h1 + (h2 - h1) * b, part);
            from = -1;
        }
    }
}

/* ---------------------------------------------------------------- the city */

/* The surface's height at a corner of a block (cx, cy: 0 or 1), in eighths of a block. GTA's slopes:
   1-8 over 2 blocks a level, 9-40 over 8 blocks, 41-44 a level in one; in each group a quarter each that
   rises up (-y), down (+y), left (-x) and right (+x); within a quarter, from the low end up */
static int surface(const gtacity_map_t *m, int x, int y, int cx, int cy)
{
    int s = m->slope[y][x], h = 8 * m->floor[y][x], len, q, j, t;

    if (s >= 1 && s <= 8) {
        len = 2;
        q = (s - 1) / 2;
        j = (s - 1) % 2;
    } else if (s >= 9 && s <= 40) {
        len = 8;
        q = (s - 9) / 8;
        j = (s - 9) % 8;
    } else if (s >= 41 && s <= 44) {
        len = 1;
        q = s - 41;
        j = 0;
    } else {
        return h;
    }
    t = q == 0 ? 1 - cy : q == 1 ? cy : q == 2 ? 1 - cx : cx;
    return h + 8 * (j + t) / len;
}

/* The edge between two neighbouring blocks, a along the row or column before b: its part (0: none, or SHORE),
   and its height at both ends in eighths of a block */
typedef struct { int part, h0, h1; } edge_t;

static edge_t edge(const gtacity_map_t *m, int xa, int ya, int xb, int yb)
{
    edge_t e = { 0, 0, 0 };
    int ra = m->roof[ya][xa], rb = m->roof[yb][xb], ka, kb, a0, a1, b0, b1, row = ya != yb;

    if (ra != rb) {
        e.part = GTACITY_FIELD;
        e.h0 = e.h1 = 8 * (ra > rb ? ra : rb);
        return e;
    }
    if (ra > 0) {
        return e;
    }
    ka = m->kind[ya][xa];
    kb = m->kind[yb][xb];
    a0 = surface(m, xa, ya, row ? 0 : 1, row ? 1 : 0);   /* the shared side's two ends, in each block */
    a1 = surface(m, xa, ya, 1, 1);
    b0 = surface(m, xb, yb, 0, 0);
    b1 = surface(m, xb, yb, row ? 1 : 0, row ? 0 : 1);
    if ((ka == GTACITY_K_WATER) != (kb == GTACITY_K_WATER) && (a0 | a1 | b0 | b1) == 0) {
        e.part = SHORE;
    } else if (a0 != b0 || a1 != b1 || (ka == GTACITY_K_ROAD) != (kb == GTACITY_K_ROAD) || (ka == GTACITY_K_WATER) != (kb == GTACITY_K_WATER)) {
        e.part = GTACITY_FIELD;
        e.h0 = a0 > b0 ? a0 : b0;
        e.h1 = a1 > b1 ? a1 : b1;
    }
    return e;
}

/* The elevated railway: the outline of its girders at their height */
static edge_t edge_over(const gtacity_map_t *m, int xa, int ya, int xb, int yb)
{
    edge_t e = { 0, 0, 0 };
    int oa = m->over[ya][xa], ob = m->over[yb][xb];

    if (oa != ob) {
        e.part = GTACITY_FIELD;
        e.h0 = e.h1 = 8 * (oa > ob ? oa : ob);
    }
    return e;
}

/* A road's middle, dim: where lanes the other way meet (up beside down across a column, left beside right
   across a row), at the road's height. Junctions, with more than one way, have none */
static edge_t edge_middle(const gtacity_map_t *m, int xa, int ya, int xb, int yb)
{
    edge_t e = { 0, 0, 0 };
    int la = m->lanes[ya][xa], lb = m->lanes[yb][xb], row = ya != yb, a0, a1;

    if (m->kind[ya][xa] != GTACITY_K_ROAD || m->kind[yb][xb] != GTACITY_K_ROAD) {
        return e;
    }
    if (row ? !((la == 4 && lb == 8) || (la == 8 && lb == 4)) : !((la == 1 && lb == 2) || (la == 2 && lb == 1))) {
        return e;
    }
    a0 = surface(m, xa, ya, row ? 0 : 1, row ? 1 : 0);
    a1 = surface(m, xa, ya, 1, 1);
    if (a0 != surface(m, xb, yb, 0, 0) || a1 != surface(m, xb, yb, row ? 1 : 0, row ? 0 : 1)) {
        return e;
    }
    e.part = GTACITY_BACK;
    e.h0 = a0;
    e.h1 = a1;
    return e;
}

/* Runs of edges along a row or column: one stroke as long as the part and the slope stay the same */
static struct { int part, from, h_from, h_end, dh; } run;

static void run_end(int to, int fixed, int along_x)
{
    if (run.part) {
        float h0 = (float)run.h_from / 8.0f, h1 = (float)run.h_end / 8.0f;

        if (along_x) {
            line3((float)run.from, (float)fixed, h0, (float)to, (float)fixed, h1, run.part);
        } else {
            line3((float)fixed, (float)run.from, h0, (float)fixed, (float)to, h1, run.part);
        }
    }
    run.part = 0;
}

static void run_add(edge_t e, int at, int fixed, int along_x)
{
    if (run.part && e.part == run.part && e.h0 == run.h_end && e.h1 - e.h0 == run.dh) {
        run.h_end = e.h1;
        return;
    }
    run_end(at, fixed, along_x);
    if (e.part) {
        run.part = e.part;
        run.from = at;
        run.h_from = e.h0;
        run.h_end = e.h1;
        run.dh = e.h1 - e.h0;
    }
}

/* ---------------------------------------------------------------- the shores
   The map's banks are steps of whole blocks, where the game's textures make them diagonal: the unit edges
   are chained into lines through their middles, and each line is straightened (Douglas-Peucker) to within
   half a block. */

#define R_MAX 48                /* blocks to each side of the camera */
#define V_N   (2 * R_MAX + 3)   /* vertices a side */
static uint8_t seg_h[V_N][V_N], seg_v[V_N][V_N];  /* [y][x]: from vertex x, y to x + 1, y (h) or x, y + 1 (v) */
static int vx0, vy0;            /* the map's vertex at seg_*[0][0] */
static float chain[2 * V_N * V_N][2];

static void mark(int x, int y, int vertical)
{
    x -= vx0;
    y -= vy0;
    if (x >= 0 && y >= 0 && x < V_N - 1 && y < V_N - 1) {
        (vertical ? seg_v : seg_h)[y][x] = 1;
    }
}

/* An unused edge from vertex x, y: takes it and moves there; 0 if there is none */
static int step(int *x, int *y)
{
    if (*x < V_N - 1 && seg_h[*y][*x]) { seg_h[*y][*x] = 0; ++*x; return 1; }
    if (*y < V_N - 1 && seg_v[*y][*x]) { seg_v[*y][*x] = 0; ++*y; return 1; }
    if (*x > 0 && seg_h[*y][*x - 1]) { seg_h[*y][*x - 1] = 0; --*x; return 1; }
    if (*y > 0 && seg_v[*y - 1][*x]) { seg_v[*y - 1][*x] = 0; --*y; return 1; }
    return 0;
}

static int degree(int x, int y)
{
    return (x < V_N - 1 && seg_h[y][x]) + (y < V_N - 1 && seg_v[y][x]) + (x > 0 && seg_h[y][x - 1]) + (y > 0 && seg_v[y - 1][x]);
}

static void simplify(int a, int b, int part)
{
    float dx = chain[b][0] - chain[a][0], dy = chain[b][1] - chain[a][1], l = sqrtf(dx * dx + dy * dy), far = 0.0f;
    int i, at = -1;

    for (i = a + 1; i < b; i++) {
        float ex = chain[i][0] - chain[a][0], ey = chain[i][1] - chain[a][1];
        float d = l > 1e-6f ? fabsf(ex * dy - ey * dx) / l : sqrtf(ex * ex + ey * ey);

        if (d > far) {
            far = d;
            at = i;
        }
    }
    if (at >= 0 && far > 0.5f) {
        simplify(a, at, part);
        simplify(at, b, part);
    } else {
        line3(chain[a][0], chain[a][1], 0.0f, chain[b][0], chain[b][1], 0.0f, part);
    }
}

static void shores(void)
{
    int pass, x, y;

    /* lines that end first (at the view's edge), then the closed ones */
    for (pass = 0; pass < 2; pass++) {
        for (y = 0; y < V_N; y++) {
            for (x = 0; x < V_N; x++) {
                int cx = x, cy = y, px = x, py = y, n = 0, d = degree(x, y);

                if (d == 0 || (pass == 0 && d != 1)) {
                    continue;
                }
                while (step(&cx, &cy)) {                /* the middle of each edge: on a step's diagonal */
                    chain[n][0] = (float)(cx + vx0) - 0.5f * (float)(cx - px);
                    chain[n++][1] = (float)(cy + vy0) - 0.5f * (float)(cy - py);
                    px = cx;
                    py = cy;
                }
                if (n >= 2) {
                    if (n > 2 && cx == x && cy == y && d != 1) {  /* a loop: split, or Douglas-Peucker sees no line */
                        simplify(0, n / 2, GTACITY_FIELD);
                        simplify(n / 2, n - 1, GTACITY_FIELD);
                    } else {
                        simplify(0, n - 1, GTACITY_FIELD);
                    }
                }
                x--;                                    /* more may start here */
            }
        }
    }
}

/* One kind of edge in the view: along the rows (between y - 1 and y), then along the columns */
static void edges(const gtacity_map_t *m, edge_t (*fn)(const gtacity_map_t *, int, int, int, int), int x0, int x1, int y0, int y1)
{
    int x, y;

    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            edge_t e = fn(m, x, y - 1, x, y);

            if (e.part == SHORE) {
                mark(x, y, 0);
                e.part = 0;
            }
            run_add(e, x, y, 1);
        }
        run_end(x1 + 1, y, 1);
    }
    for (x = x0; x <= x1; x++) {
        for (y = y0; y <= y1; y++) {
            edge_t e = fn(m, x - 1, y, x, y);

            if (e.part == SHORE) {
                mark(x, y, 1);
                e.part = 0;
            }
            run_add(e, y, x, 0);
        }
        run_end(y1 + 1, x, 0);
    }
}

int gtacity_shapes(const gtacity_map_t *m, const gtacity_view_t *v, int flags, gtacity_shape_t *out, int max)
{
    int r = (int)ceilf(CUT / v->scale) + 1, x0, x1, y0, y1, x, y;

    r = r > R_MAX ? R_MAX : r;

    out_ = out;
    n_ = 0;
    max_ = max;
    view = *v;
    map_ = m;
    hide = (flags & GTACITY_HIDDEN) != 0;
    cos_a = cosf(v->angle);
    sin_a = sinf(v->angle);
    x0 = (int)floorf(v->x) - r;
    x1 = (int)floorf(v->x) + r;
    y0 = (int)floorf(v->y) - r;
    y1 = (int)floorf(v->y) + r;
    x0 = x0 < 1 ? 1 : x0;
    y0 = y0 < 1 ? 1 : y0;
    x1 = x1 > GTACITY_N - 1 ? GTACITY_N - 1 : x1;
    y1 = y1 > GTACITY_N - 1 ? GTACITY_N - 1 : y1;
    memset(seg_h, 0, sizeof seg_h);
    memset(seg_v, 0, sizeof seg_v);
    vx0 = x0;
    vy0 = y0;

    /* the edges: kerbs, roofs, shores; the railway; the roads' middles */
    edges(m, edge, x0, x1, y0, y1);
    edges(m, edge_over, x0, x1, y0, y1);
    if (flags & GTACITY_MIDDLES) {
        edges(m, edge_middle, x0, x1, y0, y1);
    }

    shores();

    /* the buildings' outer corners, from the roof down to what is next to it */
    if (flags & GTACITY_WALLS) {
        for (y = y0; y <= y1; y++) {
            for (x = x0; x <= x1; x++) {
                int h[4] = { m->roof[y - 1][x - 1], m->roof[y - 1][x], m->roof[y][x - 1], m->roof[y][x] };
                int hi = 0, lo = 0, top = 0, i;

                for (i = 0; i < 4; i++) {
                    hi = h[i] > hi ? h[i] : hi;
                }
                for (i = 0; i < 4; i++) {
                    if (h[i] == hi) {
                        top++;
                    } else if (h[i] > lo) {
                        lo = h[i];
                    }
                }
                if (hi > 0 && top == 1) {
                    line3((float)x, (float)y, (float)hi, (float)x, (float)y, (float)lo, GTACITY_BACK);
                }
            }
        }
    }
    return n_;
}
