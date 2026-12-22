/* Doom's view as strokes, see doomlines.h. GPL-2.0-or-later, as Doom. */
#include <math.h>
#include <string.h>

#include "doomstat.h"
#include "i_swap.h"
#include "p_local.h"
#include "p_spec.h"
#include "r_data.h"
#include "r_local.h"
#include "r_sky.h"
#include "v_patch.h"
#include "w_wad.h"
#include "z_zone.h"

#include "doomlines.h"

/*
 * Screen coordinates here: u to the right, v up, both in units of half the view's width (Doom's 90 degrees reach
 * from u -1 to 1). The round screen's edge is at 1, so above Doom's picture there is more of the world than the
 * game shows; below it the status goes. Doom's pixels are 1.2 times as high as wide.
 */
#define TALL    1.2f
#define COLS    320             /* Doom's columns: how finely walls hide each other */
#define BOTTOM  (-0.75f)        /* Doom's picture ends here (100 of 160 pixels, 1.2 high): the weapon's lower end */
#define RADIUS  1.3f
#define NEAR    1.0f
#define FAR     1100.0f         /* map units: walls beyond are dim */
#define SEGS    256             /* Doom's own MAXDRAWSEGS */
#define STROKES 3000
#define THINGS  130             /* Doom's 128 sprites, the weapon and its flash */

typedef struct { float u1, v1, u2, v2, w1, w2; uint8_t part; int16_t thing; } stroke_t;   /* w: 1 / depth */
static stroke_t strokes[STROKES];
static int n_strokes, wanted;

static float wtop[COLS], wbot[COLS];      /* what is still open in a column */
static float vx, vy, vz, vc, vs;        /* the camera */

extern int switchlist[], numswitches, *texturewidthmask;

static float f(fixed_t a) { return (float)a / 65536.0f; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float col_u(int c) { return ((float)c + 0.5f) * 2.0f / COLS - 1.0f; }

static void add(float u1, float v1, float w1, float u2, float v2, float w2, int part, int thing)
{
    if (n_strokes < STROKES)
        strokes[n_strokes++] = (stroke_t){ u1, v1, u2, v2, w1, w2, (uint8_t)part, (int16_t)thing };
}

/* ------------------------------------------------------------------ walls */

/* A visible wall piece: where it lies on the screen, the heights on both its sides */
typedef struct {
    float u1, u2, w1, w2;       /* its whole seg's ends (cut at the camera's plane), 1 / depth there */
    int x1, x2;                 /* its visible columns */
    float ff, fc, bf, bc;       /* front and back, floor and ceiling, less the camera's height */
    boolean solid, sky;         /* sky: both ceilings are, so nothing between them */
    float scale1, scale2;
    int sil;
    float bsil, tsil;
    const seg_t *seg;
} wall_t;
static wall_t walls[SEGS];
static int n_walls;

static float w_at(const wall_t *a, float u)
{
    const float d = a->u2 - a->u1;

    return d < 1e-6f ? a->w1 : a->w1 + (a->w2 - a->w1) * (u - a->u1) / d;
}
static float v_at(const wall_t *a, float h, float u) { return TALL * h * w_at(a, u); }

static void to_view(const vertex_t *p, float *x, float *z)
{
    const float dx = f(p->x) - vx, dy = f(p->y) - vy;

    *z = dx * vc + dy * vs;
    *x = dx * vs - dy * vc;
}

/* A level edge of the wall at height h, where the columns are still open */
static void edge(const wall_t *a, float h)
{
    const float ua = maxf(a->u1, (float)a->x1 * 2.0f / COLS - 1.0f), ub = minf(a->u2, (float)(a->x2 + 1) * 2.0f / COLS - 1.0f);
    float from = 0.0f, last_gap = 0.0f, last_u = ua;
    boolean on = false;

    if (ub <= ua) return;
    for (int c = a->x1; c <= a->x2; c++) {
        const float u = col_u(c), v = v_at(a, h, u);
        const float gap = minf(wtop[c] - v, v - wbot[c]);         /* > 0: open */
        const boolean open = gap > 0.0f && wtop[c] > wbot[c];
        float x = u;

        if (c == a->x1) x = ua;
        else if (open != on) {                                  /* where it crosses the border */
            const float g0 = fabsf(last_gap), g1 = fabsf(gap);

            x = g0 + g1 < 0.05f && g0 + g1 > 0.0f ? last_u + (u - last_u) * g0 / (g0 + g1) : (last_u + u) / 2.0f;
        }
        if (open && !on) from = x;
        if (!open && on) add(from, v_at(a, h, from), w_at(a, from), x, v_at(a, h, x), w_at(a, x), DOOMLINES_WALLS, -1);
        on = open;
        last_gap = gap;
        last_u = u;
    }
    if (on) add(from, v_at(a, h, from), w_at(a, from), ub, v_at(a, h, ub), w_at(a, ub), DOOMLINES_WALLS, -1);
}

/* The lines that meet at a vertex, from the map */
#define VERTS 4096
#define LINKS 8192
static uint16_t first[VERTS + 1], link[LINKS];
static int known_map = -1, known_lines;

static void index_map(void)
{
    const int id = gameepisode * 100 + gamemap;

    if (id == known_map && numlines == known_lines) return;
    known_map = id;
    known_lines = numlines;
    memset(first, 0, sizeof first);
    if (numlines * 2 > LINKS) { known_lines = 0; return; }
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < numlines; i++) {
            const int e[2] = { (int)(lines[i].v1 - vertexes), (int)(lines[i].v2 - vertexes) };

            for (int k = 0; k < 2; k++) {
                if (e[k] >= VERTS) continue;
                if (pass) link[--first[e[k]]] = (uint16_t)i;
                else first[e[k]]++;
            }
        }
        if (!pass) for (int i = 1; i <= VERTS; i++) first[i] = (uint16_t)(first[i] + first[i - 1]);
    }
}

/* The heights a wall fills, seen from sector a (b behind it, or nothing): up to two spans */
static int spans(const sector_t *a, const sector_t *b, float s[2][2])
{
    int n = 0;

    if (!b) {
        s[0][0] = f(a->floorheight); s[0][1] = f(a->ceilingheight);
        return s[0][1] > s[0][0];
    }
    const float af = f(a->floorheight), ac = f(a->ceilingheight), bf = f(b->floorheight), bc = f(b->ceilingheight);
    const boolean sky = a->ceilingpic == skyflatnum && b->ceilingpic == skyflatnum;

    if (af < bf) { s[n][0] = af; s[n][1] = minf(bf, ac); n++; }
    if (ac > bc && !sky) { s[n][0] = maxf(bc, af); s[n][1] = ac; n++; }
    return n;
}

/* Upright strokes that are there: one a vertex and height */
typedef struct { const vertex_t *p; float lo, hi; } upright_t;
static upright_t posts[1024];
static int n_posts;

static void post(const vertex_t *p, float u, float w, float lo, float hi, int c)
{
    float v1 = maxf(TALL * (lo - vz) * w, wbot[c]), v2 = minf(TALL * (hi - vz) * w, wtop[c]);

    for (int i = 0; i < n_posts && v2 > v1; i++) {
        if (posts[i].p != p || posts[i].hi <= v1 || posts[i].lo >= v2) continue;
        if (posts[i].lo <= v1) v1 = posts[i].hi;
        else v2 = posts[i].lo;                                  /* (what lies above it, if any, is lost) */
    }
    if (v2 - v1 < 0.004f || n_posts == (int)(sizeof posts / sizeof posts[0])) return;
    posts[n_posts++] = (upright_t){ p, v1, v2 };
    add(u, v1, w, u, v2, w, DOOMLINES_WALLS, -1);
}

/* The upright edge at a seg's end, if the wall really has one there: not where the BSP cut it, nor where the
   next line goes straight on with the same heights */
static void corner(const wall_t *a, const vertex_t *p, float u, float w, int c)
{
    const line_t *l = a->seg->linedef;
    const int i = (int)(p - vertexes);
    float mine[2][2], other[2][2];
    const int n = spans(a->seg->frontsector, a->seg->backsector, mine);
    const sector_t *on_a = NULL, *on_b = NULL;      /* the straight one's sectors, on the player's side and behind */
    boolean straight = false;
    int others = 0;

    if ((p != l->v1 && p != l->v2) || i >= VERTS || u < -1.0f || u > 1.0f) return;
    for (int k = first[i]; k < first[i + 1]; k++) {
        const line_t *o = &lines[link[k]];

        if (o == l || !o->frontsector) continue;
        /* the side the player is on (its front is on the right hand of v1 to v2) */
        const boolean front = (vx - f(o->v1->x)) * f(o->dy) - (vy - f(o->v1->y)) * f(o->dx) > 0.0f;
        const sector_t *sa = front ? o->frontsector : o->backsector, *sb = front ? o->backsector : o->frontsector;

        if (sa ? !spans(sa, sb, other) && (!sb || !spans(sb, sa, other)) : false) continue;   /* nothing to see on it */
        others++;
        const float ax = f(l->dx) * (p == l->v1 ? 1.0f : -1.0f), ay = f(l->dy) * (p == l->v1 ? 1.0f : -1.0f);
        const float bx = f(o->dx) * (p == o->v1 ? 1.0f : -1.0f), by = f(o->dy) * (p == o->v1 ? 1.0f : -1.0f);

        if (ax * bx + ay * by < -0.95f * sqrtf((ax * ax + ay * ay) * (bx * bx + by * by))
            && ((p == l->v1) == (p == o->v2)) == (front == (a->seg->frontsector == l->frontsector && a->seg->sidedef == &sides[l->sidenum[0]]))) {
            straight = true;                                    /* and seen from the same side: else it's a silhouette */
            on_a = sa;
            on_b = sb;
        }
    }
    for (int k = 0; k < n; k++) {
        float lo = mine[k][0], hi = mine[k][1];

        if (straight && on_a && others == 1) {                          /* only what the next one doesn't have */
            const int m = spans(on_a, on_b, other);

            for (int j = 0; j < m; j++) {
                if (other[j][0] <= lo && other[j][1] >= hi) hi = lo;
                else if (other[j][0] <= lo && other[j][1] > lo) lo = other[j][1];
                else if (other[j][1] >= hi && other[j][0] < hi) hi = other[j][0];
                else if (other[j][0] > lo && other[j][1] < hi) { post(p, u, w, lo, other[j][0], c); lo = other[j][1]; }
            }
        }
        if (hi > lo) post(p, u, w, lo, hi, c);
    }
}

static void switches(const wall_t *a);

static void wall(const drawseg_t *d)
{
    const seg_t *s = d->curline;
    float xa, za, xb, zb;
    wall_t *a = &walls[n_walls];

    if (n_walls == SEGS) return;
    to_view(s->v1, &xa, &za);
    to_view(s->v2, &xb, &zb);
    if (za < NEAR && zb < NEAR) return;
    const boolean cut1 = za < NEAR, cut2 = zb < NEAR;
    if (cut1) { xa += (xb - xa) * (NEAR - za) / (zb - za); za = NEAR; }
    if (cut2) { xb += (xa - xb) * (NEAR - zb) / (za - zb); zb = NEAR; }
    n_walls++;
    *a = (wall_t){ .u1 = xa / za, .u2 = xb / zb, .w1 = 1.0f / za, .w2 = 1.0f / zb, .x1 = d->x1, .x2 = d->x2,
                   .scale1 = f(d->scale1), .scale2 = f(d->scale2), .sil = d->silhouette, .bsil = f(d->bsilheight), .tsil = f(d->tsilheight), .seg = s };
    a->ff = f(s->frontsector->floorheight) - vz;
    a->fc = f(s->frontsector->ceilingheight) - vz;
    a->solid = !s->backsector;
    if (s->backsector) {
        a->bf = f(s->backsector->floorheight) - vz;
        a->bc = f(s->backsector->ceilingheight) - vz;
        a->sky = s->frontsector->ceilingpic == skyflatnum && s->backsector->ceilingpic == skyflatnum;
        a->solid = a->bc <= a->ff || a->bf >= a->fc || a->bc <= a->bf;
    }

    /* what it draws */
    if (!s->backsector) {
        edge(a, a->ff);
        edge(a, a->fc);
    } else {
        if (a->bf != a->ff) edge(a, a->ff);
        if (a->bf > a->ff && a->bf < a->fc) edge(a, a->bf);
        if (a->bc != a->fc && !a->sky) edge(a, a->fc);
        if (a->bc < a->fc && a->bc > a->ff && !a->sky) edge(a, a->bc);
    }
    if (!cut1 && fabsf(a->u1 - ((float)a->x1 * 2.0f / COLS - 1.0f)) < 4.0f / COLS) corner(a, s->v1, a->u1, a->w1, a->x1);
    if (!cut2 && fabsf(a->u2 - ((float)(a->x2 + 1) * 2.0f / COLS - 1.0f)) < 4.0f / COLS) corner(a, s->v2, a->u2, a->w2, a->x2);

    switches(a);

    /* what it hides */
    for (int c = a->x1; c <= a->x2; c++) {
        const float u = maxf(a->u1, minf(a->u2, col_u(c)));

        if (a->solid) { wtop[c] = wbot[c] = 0.0f; continue; }
        wtop[c] = minf(wtop[c], v_at(a, a->sky ? a->bc : minf(a->fc, a->bc), u));
        wbot[c] = maxf(wbot[c], v_at(a, maxf(a->ff, a->bf), u));
        if (wtop[c] <= wbot[c]) wtop[c] = wbot[c] = 0.0f;
    }
}

/* ---------------------------------------------------------------- sprites */

#define SW 324                  /* a weapon can be wide; a pixel's margin */
#define SH 204
static uint8_t opaque[SH][SW], light[SH][SW], inner[SH][SW], seen[SH][SW];
static int sw, sh;
static float px[4096], py[4096];
static uint8_t brk[4096], keep[4096];

/* A sprite on the screen: where its pixel x, y is, and what it hides */
typedef struct { const wall_t *on; float s0, h0, lo_h, hi_h; float u0, v0, du, dv, w; boolean flip, glass; int c1, c2, part; float hi[COLS], lo[COLS]; } thing_t;
static thing_t things[THINGS];
static void mark(const thing_t *t, float s1, float h1, float s2, float h2);
static int n_things;

static void load(const patch_t *p, const byte *pal)
{
    sw = SHORT(p->width) + 2;
    sh = SHORT(p->height) + 2;
    if (sw > SW) sw = SW;
    if (sh > SH) sh = SH;
    memset(opaque, 0, sizeof opaque);
    memset(light, 0, sizeof light);
    for (int x = 0; x < sw - 2; x++) {
        const column_t *c = (const column_t *)((const byte *)p + LONG(p->columnofs[x]));

        while (c->topdelta != 0xff) {
            const byte *s = (const byte *)c + 3;

            for (int i = 0; i < c->length; i++) {
                const int y = c->topdelta + i;
                const byte *rgb = pal + 3 * s[i];

                if (y >= sh - 2) break;
                opaque[y + 1][x + 1] = 1;
                light[y + 1][x + 1] = (uint8_t)((rgb[0] * 77 + rgb[1] * 150 + rgb[2] * 29) >> 8);
            }
            c = (const column_t *)((const byte *)c + c->length + 4);
        }
    }
}

/* Patches of m that are smaller than least change sides (both the specks and the holes) */
static void despeckle(uint8_t m[SH][SW], int least, boolean inside)
{
    static uint32_t q[SW * SH];

    memset(seen, 0, sizeof seen);
    for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) {
        if (seen[y][x] || (inside && !opaque[y][x])) continue;
        const uint8_t v = m[y][x];
        int n = 1;
        boolean border = false;

        q[0] = (uint32_t)(y * SW + x);
        seen[y][x] = 1;
        for (int j = 0; j < n; j++) for (int k = 0; k < 4; k++) {
            const int a = (int)(q[j] % SW) + (k == 0) - (k == 1), b = (int)(q[j] / SW) + (k == 2) - (k == 3);

            if (a < 0 || b < 0 || a >= sw || b >= sh) { border = true; continue; }
            if (seen[b][a] || m[b][a] != v || (inside && !opaque[b][a])) continue;
            seen[b][a] = 1;
            q[n++] = (uint32_t)(b * SW + a);
        }
        if (n < least && !border) for (int j = 0; j < n; j++) m[q[j] / SW][q[j] % SW] = !v;
    }
}

/* The light parts: smoothed over r pixels, brighter than the middle light (Otsu) of what is lighter than from.
   Returns that cut */
static int lighter(int r, int from)
{
    static uint16_t mean[SH][SW];
    int h[256] = { 0 }, all = 0;
    float sum = 0.0f, sb = 0.0f, best = -1.0f;
    int nb = 0, cut = 255;

    for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) {
        int n = 0, s = 0;

        inner[y][x] = 0;
        if (!opaque[y][x]) continue;
        for (int b = y - r; b <= y + r; b++) for (int a = x - r; a <= x + r; a++)
            if (a >= 0 && b >= 0 && a < sw && b < sh && opaque[b][a]) { n++; s += light[b][a]; }
        mean[y][x] = (uint16_t)(s / n);
        if (mean[y][x] <= from) continue;
        h[mean[y][x]]++;
        all++;
    }
    for (int i = 0; i < 256; i++) sum += (float)i * (float)h[i];
    for (int i = 0; i < 256; i++) {
        nb += h[i];
        sb += (float)i * (float)h[i];
        if (!nb || nb == all) continue;
        const float d = sb / (float)nb - (sum - sb) / (float)(all - nb), g = d * d * (float)nb * (float)(all - nb);

        if (g > best) { best = g; cut = i; }
    }
    for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) inner[y][x] = opaque[y][x] && mean[y][x] > cut;
    return cut;
}

static void thin(int a, int b, float tol)
{
    float far = tol;
    int at = -1;
    const float dx = px[b] - px[a], dy = py[b] - py[a], len = sqrtf(dx * dx + dy * dy);

    for (int i = a + 1; i < b; i++) {
        const float ex = px[i] - px[a], ey = py[i] - py[a], d = len < 0.01f ? sqrtf(ex * ex + ey * ey) : fabsf(ex * dy - ey * dx) / len;

        if (d > far) { far = d; at = i; }
    }
    if (at < 0) return;
    keep[at] = 1;
    thin(a, at, tol);
    thin(at, b, tol);
}

static void pixel_line(const thing_t *t, int id, int a, int b, int part)
{
    /* the margin's pixel off; flipped sprites count from the right */
    const float xa = t->flip ? (float)(sw - 1) - px[a] : px[a] - 1.0f, xb = t->flip ? (float)(sw - 1) - px[b] : px[b] - 1.0f;

    if (t->on) { mark(t, xa, py[a] - 1.0f, xb, py[b] - 1.0f); return; }
    add(t->u0 + xa * t->du, t->v0 - (py[a] - 1.0f) * t->dv, t->w, t->u0 + xb * t->du, t->v0 - (py[b] - 1.0f) * t->dv, t->w, part, id);
}

/* The borders of a mask as strokes: round each region along the pixels' edges, through their middles, thinned.
   A border inside (of) ends where it meets the outline */
static void outline(uint8_t m[SH][SW], boolean inside, const thing_t *t, int id, float tol, int part)
{
    static const int8_t dx[4] = { 1, 0, -1, 0 }, dy[4] = { 0, 1, 0, -1 };

    memset(seen, 0, sizeof seen);
    for (int y0 = 1; y0 < sh - 1; y0++) for (int x0 = 1; x0 < sw - 1; x0++) {
        if (!m[y0][x0] || m[y0 - 1][x0] || (seen[y0][x0] & 1)) continue;
        int x = x0, y = y0, d = 0, n = 0;       /* along the pixel's upper edge to the right, the region on the right hand */

        do {
            /* the pixel on the right hand and the one outside, for the edge that starts at corner x, y going d */
            const int ix = d == 0 || d == 3 ? x : x - 1, iy = d == 0 || d == 1 ? y : y - 1;
            const int ox = ix + dy[d], oy = iy - dx[d];

            if (d == 0) seen[iy][ix] |= 1;
            px[n] = (float)x + 0.5f * (float)dx[d];
            py[n] = (float)y + 0.5f * (float)dy[d];
            brk[n] = inside && !opaque[oy][ox];
            keep[n] = 0;
            n++;
            x += dx[d];
            y += dy[d];
            /* next: turn left if the pixel ahead on the left is in, else straight on, else right */
            for (int k = 3; k < 6; k++) {
                const int e = (d + k) & 3, ax = e == 0 || e == 3 ? x : x - 1, ay = e == 0 || e == 1 ? y : y - 1;

                if (m[ay][ax] && !m[ay - dx[e]][ax + dy[e]]) { d = e; break; }
            }
        } while ((x != x0 || y != y0 || d != 0) && n < 4094);
        if (n < 4) continue;
        /* start a border inside at a break, if it has one */
        int start = 0;
        for (int i = 0; i < n; i++) if (brk[i]) { start = i; break; }
        if (start) {
            static float tx[4096], ty[4096];
            static uint8_t tb[4096];

            for (int i = 0; i < n; i++) { tx[i] = px[(i + start) % n]; ty[i] = py[(i + start) % n]; tb[i] = brk[(i + start) % n]; }
            memcpy(px, tx, sizeof px); memcpy(py, ty, sizeof py); memcpy(brk, tb, sizeof brk);
        }
        px[n] = px[0]; py[n] = py[0]; brk[n] = brk[0]; keep[n] = 0;
        for (int a = 0; a < n;) {
            if (brk[a]) { a++; continue; }
            int b = a;
            while (b < n && !brk[b + 1]) b++;
            if (b - a >= 2) {
                keep[a] = keep[b] = 1;
                if (px[a] == px[b] && py[a] == py[b]) {         /* a ring: its farthest point splits it */
                    int far = a;
                    float most = 0.0f;

                    for (int i = a; i < b; i++) {
                        const float q = (px[i] - px[a]) * (px[i] - px[a]) + (py[i] - py[a]) * (py[i] - py[a]);
                        if (q > most) { most = q; far = i; }
                    }
                    keep[far] = 1;
                    thin(a, far, tol);
                    thin(far, b, tol);
                } else thin(a, b, tol);
                for (int i = a, j = a + 1; j <= b; j++) if (keep[j]) { pixel_line(t, id, i, j, part); i = j; }
            }
            a = b + 1;
        }
    }
}

/* ---------------------------------------------------------------- switches */

/* A stroke on a wall from x1, y1 to x2, y2: units to the right and down from the panel's top left corner at s0 along
   the seg, h0 high. Only where the wall is there and its columns still open */
static void mark(const thing_t *t, float x1, float y1, float x2, float y2)
{
    const wall_t *a = t->on;
    const seg_t *s = a->seg;
    float ax, az, bx, bz, from[3] = { 0 }, last[3] = { 0 };
    boolean on = false;

    to_view(s->v1, &ax, &az);
    to_view(s->v2, &bx, &bz);
    const float len = hypotf(bx - ax, bz - az);
    if (len < 0.5f) return;
    bx = (bx - ax) / len; bz = (bz - az) / len;
    const float s1 = t->s0 + x1, s2 = t->s0 + x2, z1 = az + bz * s1, z2 = az + bz * s2;
    if (z1 < NEAR || z2 < NEAR) return;
    const float p1[3] = { (ax + bx * s1) / z1, TALL * (t->h0 - y1) / z1, 1.0f / z1 }, p2[3] = { (ax + bx * s2) / z2, TALL * (t->h0 - y2) / z2, 1.0f / z2 };
    const int n = 2 + (int)((fabsf(p2[0] - p1[0]) + fabsf(p2[1] - p1[1])) * 200.0f);
    for (int i = 0; i <= n + 1; i++) {
        const float m = i > n ? 1.0f : (float)i / (float)n;
        const float p[3] = { p1[0] + (p2[0] - p1[0]) * m, p1[1] + (p2[1] - p1[1]) * m, p1[2] + (p2[2] - p1[2]) * m };
        const int c = (int)floorf((p[0] + 1.0f) * COLS / 2.0f);
        const float h = p[1] / p[2] / TALL, d = p[0] - ax * p[2], along = fabsf(bx) > fabsf(bz) ? d / (p[2] * bx) : (1.0f / p[2] - az) / bz;
        const boolean open = i <= n && c >= a->x1 && c <= a->x2 && p[1] < wtop[c] && p[1] > wbot[c]
            && h > t->lo_h - 0.1f && h < t->hi_h + 0.1f && along > -0.1f && along < len + 0.1f;

        if (open && !on) memcpy(from, p, sizeof from);
        if (!open && on) add(from[0], from[1], from[2], last[0], last[1], last[2], DOOMLINES_WALLS, -1);
        on = open;
        memcpy(last, p, sizeof last);
    }
}

/* A switch's panel in its texture: round what differs between its two pictures */
typedef struct { short x, y, w, h; } panel_t;
static panel_t panels[MAXSWITCHES];

static const byte *texel_column(int tex, int x) { return R_GetColumn(tex, x); }

static const panel_t *panel(int k)
{
    panel_t *p = &panels[k];
    const int one = switchlist[2 * k], two = switchlist[2 * k + 1], w = texturewidthmask[one] + 1, h = textureheight[one] >> FRACBITS;
    int x1 = w, y1 = h, x2 = -1, y2 = -1;

    if (p->w) return p;
    for (int x = 0; x < w; x++) {
        byte c[256];

        memcpy(c, texel_column(one, x), (size_t)h);             /* (the next call may free it) */
        const byte *d = texel_column(two, x);
        for (int y = 0; y < h; y++) if (c[y] != d[y]) {
            if (x < x1) x1 = x;
            if (x > x2) x2 = x;
            if (y < y1) y1 = y;
            if (y > y2) y2 = y;
        }
    }
    if (x2 - x1 >= 32) { x1 = w / 2 - 10; x2 = w / 2 + 10; y1 = 25; y2 = 45; }  /* SW1DIRT's wall differs too */
    x1 = x1 > 6 ? x1 - 6 : 0; y1 = y1 > 6 ? y1 - 6 : 0;
    x2 = x2 + 6 < w ? x2 + 6 : w - 1; y2 = y2 + 6 < h ? y2 + 6 : h - 1;
    *p = (panel_t){ (short)x1, (short)y1, (short)(x2 - x1 + 1), (short)(y2 - y1 + 1) };
    return p;
}

/* ------------------------------------------------------- keys, exit signs */

char doomlines_key(int special)
{
    switch (special) {
    case 26: case 32: case 99: case 133: return 'B';
    case 28: case 33: case 134: case 135: return 'R';
    case 27: case 34: case 136: case 137: return 'Y';
    default: return 0;
    }
}

/* A key card, CARD_W x CARD_H, with its colour's letter: the phosphor has only one colour. Lines, y down */
#define CARD_W 14.0f
#define CARD_H 16.0f
#define CARD_LINES 40
static int card(char letter, float v[CARD_LINES][4])
{
    static const float frame[5][4] = { { 0, 3, 3, 0 }, { 3, 0, 14, 0 }, { 14, 0, 14, 16 }, { 14, 16, 0, 16 }, { 0, 16, 0, 3 } };
    float w;
    const int n = 5 + doomlines_letter(letter, v + 5, CARD_LINES - 5, &w);

    memcpy(v, frame, sizeof frame);
    for (int i = 5; i < n; i++) for (int k = 0; k < 4; k += 2) {
        v[i][k] = CARD_W / 2.0f + (v[i][k] - w / 2.0f) * 5.0f;
        v[i][k + 1] = 13.0f - v[i][k + 1] * 5.0f;
    }
    return n;
}

/* On the face of a door that needs a key: its card, moving up with the door */
static void key_door(const wall_t *a, float lo, float hi)
{
    const line_t *l = a->seg->linedef;
    const char key = doomlines_key(l->special);
    const float big = 3.0f;
    float v[CARD_LINES][4];

    if (!key || hi - lo < 8.0f) return;
    const thing_t t = { .on = a, .s0 = hypotf(f(l->dx), f(l->dy)) / 2.0f - CARD_W * big / 2.0f - f(a->seg->offset), .h0 = a->bc + 64.0f, .lo_h = lo, .hi_h = hi };
    const int n = maxf(a->w1, a->w2) * CARD_H * big * RADIUS < 0.05f ? 5 : card(key, v);
    if (n == 5) card(key, v);                                   /* far: the card alone */
    for (int i = 0; i < n; i++) mark(&t, v[i][0] * big, v[i][1] * big, v[i][2] * big, v[i][3] * big);
}

/* The lit EXIT on the signs' texture: pixels 2 to 29 across, 3 to 13 down */
static void exit_sign(const thing_t *t)
{
    float x = 2.5f;

    for (const char *s = "EXIT"; *s; s++) {
        float v[16][4], w;
        const int n = doomlines_letter(*s, v, 16, &w);

        for (int i = 0; i < n; i++) mark(t, x + v[i][0] * 5.0f, 13.0f - v[i][1] * 5.0f, x + v[i][2] * 5.0f, 13.0f - v[i][3] * 5.0f);
        x += w * 5.0f + 2.4f;
    }
}

static int lighter(int r, int from);
static void despeckle(uint8_t m[SH][SW], int least, boolean inside);
static void outline(uint8_t m[SH][SW], boolean inside, const thing_t *t, int id, float tol, int part);

/* The switches of texture tex on a wall from height lo to hi, the texture's top row at height at */
static void on_wall(const wall_t *a, int tex, float lo, float hi, float at)
{
    const byte *pal = W_CacheLumpName("PLAYPAL", PU_CACHE);
    const side_t *side = a->seg->sidedef;
    static const panel_t sign = { 0, 0, 32, 16 };
    static int exits = -2;
    int k = 0;

    if (exits == -2) exits = R_CheckTextureNumForName("EXITSIGN");
    while (k < 2 * numswitches && switchlist[k] != tex) k++;
    if (!tex || (k == 2 * numswitches && tex != exits) || hi <= lo) return;
    const panel_t *p = tex == exits ? &sign : panel(k / 2);
    const float w = (float)(texturewidthmask[tex] + 1), off = f(a->seg->offset) + f(side->textureoffset);
    const float len = hypotf(f(a->seg->v2->x) - f(a->seg->v1->x), f(a->seg->v2->y) - f(a->seg->v1->y));
    const boolean tiles = textureheight[tex] == 128 * FRACUNIT;

    at += f(side->rowoffset);
    if (tiles) at -= 128.0f * floorf((at - hi) / 128.0f);        /* the topmost tile that reaches in */
    for (float h0 = at - (float)p->y; h0 > lo; h0 -= 128.0f) {
        for (float s0 = floorf(off / w) * w + (float)p->x - off; s0 < len; s0 += w) {
            const thing_t t = { .on = a, .s0 = s0, .h0 = h0, .lo_h = lo, .hi_h = hi };
            const float pw = (float)p->w, ph = (float)p->h;

            if (s0 + pw <= 0.0f || h0 - ph >= hi) continue;
            if (p == &sign) {
                if (maxf(a->w1, a->w2) * 10.0f * RADIUS > 0.012f) exit_sign(&t);
                continue;
            }
            mark(&t, 0.0f, 0.0f, pw, 0.0f);
            mark(&t, pw, 0.0f, pw, ph);
            mark(&t, pw, ph, 0.0f, ph);
            mark(&t, 0.0f, ph, 0.0f, 0.0f);
            if (maxf(a->w1, a->w2) * ph * RADIUS < 0.10f) continue;     /* far: the panel alone */
            /* what is on it: its two lights or its lever, traced as a sprite is */
            sw = p->w + 2;
            sh = p->h + 2;
            memset(opaque, 0, sizeof opaque);
            memset(light, 0, sizeof light);
            for (int x = 2; x < p->w - 2; x++) {
                const byte *c = texel_column(tex, p->x + x);

                for (int y = 2; y < p->h - 2; y++) {
                    const byte *rgb = pal + 3 * c[p->y + y];

                    opaque[y + 1][x + 1] = 1;
                    light[y + 1][x + 1] = (uint8_t)((rgb[0] * 77 + rgb[1] * 150 + rgb[2] * 29) >> 8);
                }
            }
            lighter(0, -1);
            for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) inner[y][x] = opaque[y][x] && !inner[y][x];     /* what is dark on the grey plate */
            despeckle(inner, 6, true);
            outline(inner, true, &t, -1, 1.0f, DOOMLINES_WALLS);
        }
        if (!tiles) break;
    }
}

/* Where Doom hangs a wall's textures: R_StoreWallRange */
static void switches(const wall_t *a)
{
    const side_t *side = a->seg->sidedef;
    const int flags = a->seg->linedef->flags;

    if (!a->seg->backsector) {
        on_wall(a, side->midtexture, a->ff, a->fc, flags & ML_DONTPEGBOTTOM ? a->ff + f(textureheight[side->midtexture]) : a->fc);
        return;
    }
    if (a->bc < a->fc && !a->sky) key_door(a, maxf(a->bc, a->ff), a->fc);
    if (a->bc < a->fc && !a->sky)
        on_wall(a, side->toptexture, maxf(a->bc, a->ff), a->fc, flags & ML_DONTPEGTOP ? a->fc : a->bc + f(textureheight[side->toptexture]));
    if (a->bf > a->ff)
        on_wall(a, side->bottomtexture, a->ff, minf(a->bf, a->fc), flags & ML_DONTPEGBOTTOM ? a->fc : a->bf);
}

/* What a sprite fills in each column, for what it hides */
static void cover(thing_t *t)
{
    t->c1 = COLS; t->c2 = -1;
    for (int c = 0; c < COLS; c++) {
        const float x = (col_u(c) - t->u0) / t->du;
        const int i = t->flip ? sw - 2 - (int)floorf(x) : 1 + (int)floorf(x);

        t->hi[c] = t->lo[c] = 0.0f;
        if (x < 0.0f || i < 1 || i > sw - 2) continue;
        int a = 1, b = sh - 2;
        while (a <= b && !opaque[a][i]) a++;
        while (b >= a && !opaque[b][i]) b--;
        if (a > b) continue;
        t->hi[c] = t->v0 - (float)(a - 1) * t->dv;
        t->lo[c] = t->v0 - (float)b * t->dv;
        if (c < t->c1) t->c1 = c;
        t->c2 = c;
    }
}

/* What the walls in front leave of a sprite: its columns' open part, by Doom's own rules (R_DrawSprite) */
static float open_hi[THINGS][COLS], open_lo[THINGS][COLS];

static boolean behind(const vissprite_t *s, const wall_t *a, float scale)
{
    const float lo = minf(a->scale1, a->scale2), hi = maxf(a->scale1, a->scale2);

    return hi < scale || (lo < scale && !R_PointOnSegSide(s->gx, s->gy, (seg_t *)a->seg));   /* the wall is behind it */
}

static void window(int id, const vissprite_t *s)
{
    for (int c = 0; c < COLS; c++) {
        const float u = col_u(c), r = sqrtf(maxf(0.0f, 1.0f - u * u));

        open_hi[id][c] = r;
        open_lo[id][c] = maxf(BOTTOM, -r);
    }
    if (!s) return;
    for (int i = 0; i < n_walls; i++) {
        const wall_t *a = &walls[i];

        if ((!a->solid && !a->sil) || behind(s, a, f(s->scale))) continue;
        for (int c = a->x1; c <= a->x2; c++) {
            const float u = maxf(a->u1, minf(a->u2, col_u(c)));

            if (a->solid) { open_hi[id][c] = open_lo[id][c] = 0.0f; continue; }
            if ((a->sil & SIL_BOTTOM) && f(s->gz) < a->bsil) open_lo[id][c] = maxf(open_lo[id][c], v_at(a, maxf(a->ff, a->bf), u));
            if ((a->sil & SIL_TOP) && f(s->gzt) > a->tsil && !a->sky) open_hi[id][c] = minf(open_hi[id][c], v_at(a, minf(a->fc, a->bc), u));
        }
    }
}

static void sprite(thing_t *t, int id, const vissprite_t *s, const patch_t *p, const byte *pal, float unit, boolean plain)
{
    const float size = unit * RADIUS;           /* a pixel, in picture units */
    const boolean own = s == NULL;
    const float tol = maxf(0.75f, (own ? 0.0075f : 0.010f) / size);
    const int least = (int)(0.0016f / (size * size)) + 6;

    load(p, pal);
    window(id, s);
    cover(t);
    despeckle(opaque, least / 2, false);
    outline(opaque, false, t, id, tol, t->part);
    if (plain || (float)(sh - 2) * size < 0.16f) return;        /* small: its outline tells enough */
    int cut = -1;
    for (int k = 0; k < (!own && (float)(sh - 2) * size > 0.45f ? 2 : 1); k++) {     /* large: its lightest parts too */
        cut = lighter(size < 0.012f ? 1 : 2, cut);
        despeckle(inner, own ? least / 2 : least, true);
        outline(inner, true, t, id, tol * (own ? 1.0f : 1.3f), t->part);
    }
}

/* The letter of a key lying there, by its picture; else 0 */
static char key_sprite(int lump)
{
    static const struct { short sprite; char letter; } keys[] = { { SPR_BKEY, 'B' }, { SPR_RKEY, 'R' }, { SPR_YKEY, 'Y' }, { SPR_BSKU, 'B' }, { SPR_RSKU, 'R' }, { SPR_YSKU, 'Y' } };

    for (int i = 0; i < 6; i++) {
        const spritedef_t *d = &sprites[keys[i].sprite];

        for (int k = 0; k < d->numframes; k++) if (d->spriteframes[k].lump[0] == lump) return keys[i].letter;
    }
    return 0;
}

/* A key: a card, and its letter above it, never smaller than can be read; the weapon would hide it on the card */
static void key_item(thing_t *t, int id, const vissprite_t *s, char letter)
{
    const float foot = t->v0 - (float)(sh - 2) * t->dv, mid = t->u0 + (float)(sw - 2) * t->du / 2.0f;
    const float half = maxf(0.045f / RADIUS, 4.0f * t->dv);     /* the letter's, in screen units */
    float v[CARD_LINES][4], w;
    int n = card(letter, v);

    t->u0 = mid - CARD_W * t->du / 2.0f;
    t->v0 = foot + CARD_H * t->dv;
    sw = (int)CARD_W + 2;
    sh = (int)CARD_H + 2;
    memset(opaque, 1, sizeof opaque);
    window(id, s);
    cover(t);
    for (int i = 0; i < 5; i++)
        add(t->u0 + v[i][0] * t->du, t->v0 - v[i][1] * t->dv, t->w, t->u0 + v[i][2] * t->du, t->v0 - v[i][3] * t->dv, t->w, t->part, id);
    n = doomlines_letter(letter, v, CARD_LINES, &w);
    for (int c = 0; c < COLS; c++) {                            /* it hides what is behind it, too */
        if (fabsf(col_u(c) - mid) > (w / 2.0f + 0.4f) * half) continue;
        if (c < t->c1 || c > t->c2 || t->hi[c] <= t->lo[c]) t->lo[c] = t->v0;
        t->hi[c] = t->v0 + 2.9f * half;
        if (c < t->c1) t->c1 = c;
        if (c > t->c2) t->c2 = c;
    }
    for (int i = 0; i < n; i++)
        add(mid + (v[i][0] - w / 2.0f) * half, t->v0 + (v[i][1] + 0.5f) * half, t->w, mid + (v[i][2] - w / 2.0f) * half, t->v0 + (v[i][3] + 0.5f) * half, t->w, t->part, id);
}

static void sprites_seen(const byte *pal)
{
    for (const vissprite_t *s = vissprites; s < vissprite_p && n_things < THINGS - 2; s++) {
        const patch_t *p = W_CacheLumpNum(firstspritelump + s->patch, PU_CACHE);
        const float dx = f(s->gx) - vx, dy = f(s->gy) - vy, z = dx * vc + dy * vs, x = dx * vs - dy * vc;
        thing_t *t = &things[n_things];

        if (z < NEAR) continue;
        t->w = 1.0f / z;
        t->flip = s->xiscale < 0;
        t->du = t->w;
        t->dv = TALL * t->w;
        t->u0 = (x - f(spriteoffset[s->patch])) * t->w;
        t->v0 = TALL * (f(s->gzt) - vz) * t->w;
        /* spectres, the dead and what splashes (blood, puffs, fog) hide nothing: close up they would fill the view */
        t->glass = (s->mobjflags & (MF_SHADOW | MF_CORPSE)) || (s->mobjflags & (MF_NOBLOCKMAP | MF_MISSILE)) == MF_NOBLOCKMAP;
        /* the dead are dim once they lie there, spectres always */
        t->part = (s->mobjflags & MF_SHADOW) || ((s->mobjflags & MF_CORPSE) && SHORT(p->height) < 32) ? DOOMLINES_DIM : DOOMLINES_THINGS;
        const char key = key_sprite(s->patch);
        if (key) {
            load(p, pal);
            key_item(t, n_things, s, key);
        } else sprite(t, n_things, s, p, pal, t->w, t->part == DOOMLINES_DIM);
        n_things++;
    }
}

static void weapon(const byte *pal)
{
    const player_t *pl = &players[displayplayer];

    for (int i = 0; i < NUMPSPRITES; i++) {
        const pspdef_t *w = &pl->psprites[i];

        if (!w->state || n_things == THINGS) continue;
        const spriteframe_t *fr = &sprites[w->state->sprite].spriteframes[w->state->frame & FF_FRAMEMASK];
        const int lump = fr->lump[0];
        thing_t *t = &things[n_things];

        t->w = i ? 10.0f : 11.0f;               /* nearer than all else, the weapon before its flash */
        t->flip = fr->flip[0];
        t->du = 1.0f / 160.0f;
        t->dv = TALL / 160.0f;
        t->u0 = (f(w->sx) - 160.0f - f(spriteoffset[lump])) / 160.0f;
        t->v0 = TALL * (100.0f - (f(w->sy) - f(spritetopoffset[lump]))) / 160.0f;
        t->part = DOOMLINES_OWN;
        t->glass = false;
        sprite(t, n_things, NULL, W_CacheLumpNum(firstspritelump + lump, PU_CACHE), pal, t->du, i > 0);
        n_things++;
    }
}

/* ------------------------------------------------------------- the picture */

static doomlines_shape_t *out;
static int n_out, max_out;

void doomlines_put(int kind, int mask, int part, float a, float b, float c, float d)
{
    wanted++;
    if (n_out < max_out) out[n_out++] = (doomlines_shape_t){ (uint8_t)kind, (uint8_t)mask, (uint8_t)part, { a, b, c, d } };
}

static boolean hidden(const stroke_t *s, float u, float v, float w)
{
    const int c = (int)((u + 1.0f) * (COLS / 2));

    if (c < 0 || c >= COLS) return true;
    if (s->thing >= 0 && (v > open_hi[s->thing][c] || v < open_lo[s->thing][c])) return true;
    for (int i = 0; i < n_things; i++) {
        const thing_t *t = &things[i];

        if (i == s->thing || t->glass || t->w <= w * 1.0001f || c < t->c1 || c > t->c2) continue;
        if (v < minf(t->hi[c], open_hi[i][c]) && v > maxf(t->lo[c], open_lo[i][c])) return true;
    }
    return false;
}

/* A stroke without what the sprites in front of it hide */
static void draw(const stroke_t *s)
{
    const float du = s->u2 - s->u1, dv = s->v2 - s->v1, len = sqrtf(du * du + dv * dv);
    const int n = 1 + (int)(len / 0.006f);
    const int part = s->part == DOOMLINES_WALLS && 2.0f / (s->w1 + s->w2) > FAR ? DOOMLINES_DIM : s->part;
    int from = -1;

    for (int i = 0; i <= n; i++) {
        const float m = ((float)i + 0.5f) / (float)n;
        const boolean open = i < n && !hidden(s, s->u1 + du * m, s->v1 + dv * m, s->w1 + (s->w2 - s->w1) * m);

        if (open && from < 0) from = i;
        if (!open && from >= 0) {
            const float a = (float)from / (float)n, b = (float)i / (float)n;

            if ((b - a) * len * RADIUS > (s->thing >= 0 ? 0.008f : 0.012f))
                doomlines_put(DOOMLINES_LINE, 0xff, part, RADIUS * (s->u1 + du * a), RADIUS * (s->v1 + dv * a), RADIUS * (s->u1 + du * b), RADIUS * (s->v1 + dv * b));
            from = -1;
        }
    }
}

/* Level strokes that go on where another ends become one: walls are cut by the BSP and by their textures */
static void join(void)
{
    for (int i = 0; i < n_strokes; i++) {
        stroke_t *a = &strokes[i];

        for (int j = 0; j < n_strokes; j++) {
            stroke_t *b = &strokes[j];

            if (i == j || a->part != b->part || a->thing >= 0 || b->thing >= 0) continue;
            if (fabsf(a->u2 - b->u1) > 0.004f || fabsf(a->v2 - b->v1) > 0.004f) continue;
            const float ax = a->u2 - a->u1, ay = a->v2 - a->v1, bx = b->u2 - b->u1, by = b->v2 - b->v1;
            if (ax * bx + ay * by <= 0.0f || fabsf(ax * by - ay * bx) > 0.004f * sqrtf((ax + bx) * (ax + bx) + (ay + by) * (ay + by))) continue;
            a->u2 = b->u2; a->v2 = b->v2; a->w2 = b->w2;
            *b = strokes[--n_strokes];
            if (i == n_strokes) { i = j; a = &strokes[i]; }     /* a itself moved */
            j = -1;
        }
    }
}

/* Digits as seven segments; the cap height h */
static void number(int n, float x, float y, float h, int part)
{
    static const uint8_t seg[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    static const int8_t at[7][4] = { { 0, 2, 1, 2 }, { 1, 2, 1, 1 }, { 1, 1, 1, 0 }, { 0, 0, 1, 0 }, { 0, 1, 0, 0 }, { 0, 2, 0, 1 }, { 0, 1, 1, 1 } };
    char d[4];
    int k = 0;

    if (n < 0) n = 0;
    if (n > 999) n = 999;
    do d[k++] = (char)(n % 10); while (n /= 10);
    for (; k--; x += h * 0.8f)
        for (int i = 0; i < 7; i++)
            if (seg[(int)d[k]] >> i & 1)
                doomlines_put(DOOMLINES_LINE, 0xff, part, x + at[i][0] * h * 0.5f, y + at[i][1] * h * 0.5f, x + at[i][2] * h * 0.5f, y + at[i][3] * h * 0.5f);
}

/* Below Doom's picture: health behind a cross, ammunition behind a cartridge; a ring round it all when hit */
static void status(void)
{
    const player_t *p = &players[displayplayer];
    const ammotype_t a = weaponinfo[p->readyweapon].ammo;
    const float y = -1.13f, h = 0.09f;

    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, -0.46f, y + h / 2, -0.38f, y + h / 2);
    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, -0.42f, y + h / 2 - 0.04f, -0.42f, y + h / 2 + 0.04f);
    number(p->health, -0.34f, y, h, DOOMLINES_OWN);
    if (a != am_noammo) {
        doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, 0.18f, y + h / 2, 0.016f, 0.045f);
        number(p->ammo[a], 0.23f, y, h, DOOMLINES_OWN);
    }
    char keys[4] = "";                                          /* the keys one has, in the middle */
    int n = 0;
    for (int i = 0; i < 3; i++) if (p->cards[i] || p->cards[i + 3]) keys[n++] = "BYR"[i];
    keys[n] = 0;
    doomlines_text(keys, 0.02f - doomlines_text_width(keys, 0.075f) / 2.0f, y, 0.075f, DOOMLINES_OWN);
    if (p->damagecount > 0) doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, 0.0f, 0.0f, 1.28f, 1.28f);
}

int doomlines_wanted(void) { return wanted; }

void doomlines_begin(doomlines_shape_t *o, int max)
{
    out = o;
    max_out = max;
    n_out = wanted = 0;
}
int doomlines_count(void) { return n_out; }

int doomlines_shapes(doomlines_shape_t *o, int max)
{
    const byte *pal = W_CacheLumpName("PLAYPAL", PU_CACHE);

    doomlines_begin(o, max);
    n_strokes = n_walls = n_things = n_posts = 0;
    vx = f(viewx); vy = f(viewy); vz = f(viewz); vc = f(viewcos); vs = f(viewsin);
    for (int c = 0; c < COLS; c++) {
        const float u = col_u(c), r = sqrtf(1.0f - u * u);

        wtop[c] = r;
        wbot[c] = maxf(BOTTOM, -r);
    }
    index_map();
    for (const drawseg_t *d = drawsegs; d < ds_p; d++) wall(d);
    join();
    const int n = n_strokes;                    /* the walls: last, as they are the first to go if it gets too much */
    weapon(pal);
    sprites_seen(pal);
    status();
    for (int i = n; i < n_strokes; i++) draw(&strokes[i]);
    for (int i = 0; i < n; i++) draw(&strokes[i]);
    return n_out;
}
