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
#include "doomtrace.h"

/*
 * Screen coordinates here: u to the right, v up, both in units of half the view's width (Doom's 90 degrees reach
 * from u -1 to 1). The round screen's edge is at 1, so above Doom's picture there is more of the world than the
 * game shows; below it the status goes. On a scope (doomlines_wide) it is at 0.8 above and below, and the status in
 * the lower corners. Doom's pixels are 1.2 times as high as wide.
 */
#define TALL    1.2f
#define COLS    320             /* Doom's columns: how finely walls hide each other */
#define BOTTOM  (-0.75f)        /* Doom's picture ends here (100 of 160 pixels, 1.2 high): the weapon's lower end */
#define RADIUS  1.3f
#define NEAR    1.0f
#define FAR     700.0f          /* map units: walls beyond are dim */
#define FULL    100.0f          /* up to here they are bright, then less and less */
/* Room for a frame, kept small for the Pico (the most in the game's demos: doomlines_most). What doesn't fit is left out */
#define SEGS    128             /* wall pieces */
#define STROKES 720             /* the walls' strokes */
#define THINGS  130             /* Doom's 128 sprites, the weapon and its flash */
#define COVERS  4096            /* columns covered by all the sprites together */
#define POSTS   256

typedef struct { float u1, v1, u2, v2, w1, w2; } stroke_t;    /* w: 1 / depth */
static stroke_t strokes[STROKES];
static int n_strokes, wanted;
int doomlines_most[5];          /* strokes, wall pieces, posts, covers, things: the fullest frame so far */

static float wtop[COLS], wbot[COLS];      /* what is still open in a column */
static float vx, vy, vz, vc, vs;        /* the camera */

extern int *texturewidthmask;
extern fixed_t *textureheight;

static float f(fixed_t a) { return (float)a / 65536.0f; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float col_u(int c) { return ((float)c + 0.5f) * 2.0f / COLS - 1.0f; }

static void add(float u1, float v1, float w1, float u2, float v2, float w2)
{
    if (n_strokes < STROKES)
        strokes[n_strokes++] = (stroke_t){ u1, v1, u2, v2, w1, w2 };
}

/* ------------------------------------------------------------------ walls */

int doomlines_wide;
uint8_t doomlines_light = 16;

/* A wall's light at a distance: evenly less for each doubling, at FAR a third, which is a dim one's */
static uint8_t light(float z)
{
    const float x = 16.0f - 10.7f * log2f(maxf(z, FULL) / FULL) / log2f(FAR / FULL);

    return (uint8_t)(maxf(x, 5.3f) + 0.5f);
}

static boolean has_keys(void)
{
    const player_t *p = &players[displayplayer];

    for (int i = 0; i < NUMCARDS; i++) if (p->cards[i]) return true;
    return false;
}
/* The picture's upper and lower edge in a column */
static void edges(float u, float *hi, float *lo)
{
    const float r = doomlines_wide ? DOOMLINES_HIGH / RADIUS : sqrtf(maxf(0.0f, 1.0f - u * u));

    *hi = r;
    *lo = maxf(BOTTOM, -r);
    if (doomlines_wide && (u > 0.70f || u < (has_keys() ? -0.48f : -0.67f))) *lo = -0.665f;     /* over the status */
}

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
        if (!open && on) add(from, v_at(a, h, from), w_at(a, from), x, v_at(a, h, x), w_at(a, x));
        on = open;
        last_gap = gap;
        last_u = u;
    }
    if (on) add(from, v_at(a, h, from), w_at(a, from), ub, v_at(a, h, ub), w_at(a, ub));
}

/* The lines that meet at a vertex: first[i] to first[i + 1] in link (doomtrace.c; the Pico has them in its flash) */
static const uint16_t *first, *link;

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
static upright_t posts[POSTS];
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
    add(u, v1, w, u, v2, w);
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

    if ((p != l->v1 && p != l->v2) || u < -1.0f || u > 1.0f) return;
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

/* A floor that hurts who stands on it: nukage, slime, lava (P_PlayerInSpecialSector). Not 11, the trap at the end of
   E1M8: it looks like any floor in the game, too */
static boolean hurts(const sector_t *s) { return s->special == 4 || s->special == 5 || s->special == 7 || s->special == 16; }

/* What is seen of such floors in each column, from lo to hi (v * 16384): the two nearest, for the waves */
#define POOLS 2
typedef struct { int16_t hi, lo; } pool_t;
/* Until the sprites come, in the memory of theirs: the Pico has none to spare */
static union { pool_t pool[COLS][POOLS]; struct { float hi[COLS], lo[COLS]; } open; } columns;
#define pools columns.pool
static boolean any_pool;

/* The floor in front of a wall is what is open below the wall's foot */
static void pool(const wall_t *a)
{
    if (a->ff >= 0.0f || !hurts(a->seg->frontsector)) return;
    for (int c = a->x1; c <= a->x2; c++) {
        const int lo = (int)(wbot[c] * 16384.0f), hi = (int)(minf(wtop[c], v_at(a, a->ff, maxf(a->u1, minf(a->u2, col_u(c))))) * 16384.0f);
        int k = 0;

        if (hi <= lo) continue;
        while (k < POOLS && pools[c][k].hi > pools[c][k].lo && lo - pools[c][k].hi > 32) k++;   /* 32: it goes straight on */
        if (k == POOLS) continue;
        if (pools[c][k].hi <= pools[c][k].lo) pools[c][k].lo = (int16_t)lo;
        pools[c][k].hi = (int16_t)hi;
        any_pool = true;
    }
}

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
    pool(a);

    /* what it hides */
    for (int c = a->x1; c <= a->x2; c++) {
        const float u = maxf(a->u1, minf(a->u2, col_u(c)));

        if (a->solid) { wtop[c] = wbot[c] = 0.0f; continue; }
        wtop[c] = minf(wtop[c], v_at(a, a->sky ? a->bc : minf(a->fc, a->bc), u));
        wbot[c] = maxf(wbot[c], v_at(a, maxf(a->ff, a->bf), u));
        if (wtop[c] <= wbot[c]) wtop[c] = wbot[c] = 0.0f;
    }
}

/* ---------------------------------------------------------------- switches */

/* What is drawn on a wall: its top left corner s0 along the seg, h0 high; only between lo and hi */
typedef struct { const wall_t *on; float s0, h0, lo, hi; } spot_t;

/* A stroke on a wall from x1, y1 to x2, y2: units to the right and down from the panel's top left corner at s0 along
   the seg, h0 high. Only where the wall is there and its columns still open */
static void mark(const spot_t *t, float x1, float y1, float x2, float y2)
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
            && h > t->lo - 0.1f && h < t->hi + 0.1f && along > -0.1f && along < len + 0.1f;

        if (open && !on) memcpy(from, p, sizeof from);
        if (!open && on) add(from[0], from[1], from[2], last[0], last[1], last[2]);
        on = open;
        memcpy(last, p, sizeof last);
    }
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
    const spot_t t = { .on = a, .s0 = hypotf(f(l->dx), f(l->dy)) / 2.0f - CARD_W * big / 2.0f - f(a->seg->offset), .h0 = a->bc + 64.0f, .lo = lo, .hi = hi };
    const int n = maxf(a->w1, a->w2) * CARD_H * big * RADIUS < 0.05f ? 5 : card(key, v);
    if (n == 5) card(key, v);                                   /* far: the card alone */
    for (int i = 0; i < n; i++) mark(&t, v[i][0] * big, v[i][1] * big, v[i][2] * big, v[i][3] * big);
}

/* A door: a panel in its outline and a grip at the bottom, moving up with it. By its texture, so a secret door, which
   looks like the wall beside it in Doom, too, isn't given away */
static boolean is_door(int tex)
{
    static const char *const names[] = { "BIGDOOR1", "BIGDOOR2", "BIGDOOR3", "BIGDOOR4", "BIGDOOR5", "BIGDOOR6", "BIGDOOR7",
                                         "DOOR1", "DOOR3", "EXITDOOR", "SPCDOOR1", "SPCDOOR2", "SPCDOOR3", "SPCDOOR4" };
    enum { N = sizeof names / sizeof names[0] };
    static int16_t door[N];
    static boolean known;

    if (!known) for (int i = 0; i < N; i++) door[i] = (int16_t)R_CheckTextureNumForName((char *)names[i]);
    known = true;
    for (int i = 0; i < N; i++) if (tex && door[i] == tex) return true;
    return false;
}
static void door_panel(const wall_t *a, float lo, float hi)
{
    const line_t *l = a->seg->linedef;
    const float in = 7.0f, w = hypotf(f(l->dx), f(l->dy)) - 2.0f * in, h = a->fc - a->ff - 2.0f * in;     /* h: closed */
    const float size = maxf(a->w1, a->w2) * h * RADIUS;

    if (!is_door(a->seg->sidedef->toptexture) || w < 8.0f || h < 16.0f || size < 0.04f) return;
    const spot_t t = { .on = a, .s0 = in - f(a->seg->offset), .h0 = a->bc + in + h, .lo = lo, .hi = hi };
    mark(&t, 0.0f, 0.0f, w, 0.0f);
    mark(&t, w, 0.0f, w, h);
    mark(&t, w, h, 0.0f, h);
    mark(&t, 0.0f, h, 0.0f, 0.0f);
    if (size > 0.12f) mark(&t, w * 0.3f, h - 8.0f, w * 0.7f, h - 8.0f);
}

/* The lit EXIT on the signs' texture: pixels 2 to 29 across, 3 to 13 down */
static void exit_sign(const spot_t *t)
{
    float x = 2.5f;

    for (const char *s = "EXIT"; *s; s++) {
        float v[16][4], w;
        const int n = doomlines_letter(*s, v, 16, &w);

        for (int i = 0; i < n; i++) mark(t, x + v[i][0] * 5.0f, 13.0f - v[i][1] * 5.0f, x + v[i][2] * 5.0f, 13.0f - v[i][3] * 5.0f);
        x += w * 5.0f + 2.4f;
    }
}

/* The next point of a polyline (doomtrace.h): true at its last one */
static boolean point(const uint8_t **p, float *x, float *y)
{
    const uint8_t *b = *p;

    *x = (float)((b[0] | (b[2] & 3) << 8) - 2) / 2.0f;
    *y = (float)((b[1] | (b[2] & 12) << 6) - 2) / 2.0f;
    *p += 3;
    return (b[2] & DOOMTRACE_LAST) != 0;
}
static int i16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }

/* The switches of texture tex on a wall from height lo to hi, the texture's top row at height at */
static void on_wall(const wall_t *a, int tex, float lo, float hi, float at)
{
    const side_t *side = a->seg->sidedef;
    static int exits = -2;

    if (exits == -2) exits = R_CheckTextureNumForName("EXITSIGN");
    if (!tex || hi <= lo) return;
    const uint8_t *panel = tex == exits ? NULL : doomtrace_panel(tex);
    if (!panel && tex != exits) return;
    const float px = panel ? (float)i16(panel) : 0.0f, py = panel ? (float)i16(panel + 2) : 0.0f, pw = panel ? (float)i16(panel + 4) : 32.0f, ph = panel ? (float)i16(panel + 6) : 16.0f;
    const uint8_t *end = panel ? panel + 10 + (panel[8] | panel[9] << 8) : NULL;
    const float w = (float)(texturewidthmask[tex] + 1), off = f(a->seg->offset) + f(side->textureoffset);
    const float len = hypotf(f(a->seg->v2->x) - f(a->seg->v1->x), f(a->seg->v2->y) - f(a->seg->v1->y));
    const boolean tiles = textureheight[tex] == 128 * FRACUNIT;

    at += f(side->rowoffset);
    if (tiles) at -= 128.0f * floorf((at - hi) / 128.0f);        /* the topmost tile that reaches in */
    for (float h0 = at - py; h0 > lo; h0 -= 128.0f) {
        for (float s0 = floorf(off / w) * w + px - off; s0 < len; s0 += w) {
            const spot_t t = { .on = a, .s0 = s0, .h0 = h0, .lo = lo, .hi = hi };

            if (s0 + pw <= 0.0f || h0 - ph >= hi) continue;
            if (!panel) {
                if (maxf(a->w1, a->w2) * 10.0f * RADIUS > 0.012f) exit_sign(&t);
                continue;
            }
            mark(&t, 0.0f, 0.0f, pw, 0.0f);
            mark(&t, pw, 0.0f, pw, ph);
            mark(&t, pw, ph, 0.0f, ph);
            mark(&t, 0.0f, ph, 0.0f, 0.0f);
            if (maxf(a->w1, a->w2) * ph * RADIUS < 0.10f) continue;     /* far: the panel alone */
            for (const uint8_t *p = panel + 10; p < end;) {     /* what is on it */
                float x1, y1, x2, y2;

                point(&p, &x1, &y1);
                for (boolean last = false; !last; x1 = x2, y1 = y2) {
                    last = point(&p, &x2, &y2);
                    mark(&t, x1, y1, x2, y2);
                }
            }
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
    if (a->bc < a->fc && !a->sky) door_panel(a, maxf(a->bc, a->ff), a->fc);
    if (a->bc < a->fc && !a->sky)
        on_wall(a, side->toptexture, maxf(a->bc, a->ff), a->fc, flags & ML_DONTPEGTOP ? a->fc : a->bc + f(textureheight[side->toptexture]));
    if (a->bf > a->ff)
        on_wall(a, side->bottomtexture, a->ff, minf(a->bf, a->fc), flags & ML_DONTPEGBOTTOM ? a->fc : a->bf);
}

/* ---------------------------------------------------------------- sprites */

/* From the nearest to the farthest, so what hides a sprite is there before it, and all of them before the walls. A
   sprite covers columns c1 to c2, in each from lo to hi (in covers, from at on; v * 16384) */
typedef struct { float w; int16_t c1, c2; uint16_t at; } thing_t;
static thing_t things[THINGS];
static int n_things, n_covers;
static struct { int16_t hi, lo; } covers[COVERS];

/* The one being drawn: where its pixel 0, 0 is and how large one is; its columns, what is open of them (by Doom's own
   rules, R_DrawSprite), what it fills */
static float u0, v0, du, dv, depth;
static boolean flip;
static int part, c1, c2;
#define open_hi columns.open.hi
#define open_lo columns.open.lo
static float fill_hi[COLS], fill_lo[COLS];

/* To the picture; on a scope cut at its upper and lower edge, which a steep line may pass between two columns (the round
   screen's is cut by the clock's own list) */
static void line(int kind, float ua, float va, float ub, float vb)
{
    const float e = DOOMLINES_HIGH / RADIUS;

    if (doomlines_wide && maxf(fabsf(va), fabsf(vb)) > e) {
        const float k = vb != va ? (ub - ua) / (vb - va) : 0.0f, a = maxf(-e, minf(e, va)), b = maxf(-e, minf(e, vb));

        if (a == b) return;
        ub = ua + (b - va) * k;
        ua += (a - va) * k;
        va = a;
        vb = b;
    }
    doomlines_put(DOOMLINES_LINE, 0xff, kind, RADIUS * ua, RADIUS * va, RADIUS * ub, RADIUS * vb);
}

/* A stroke of depth w1 to w2 without what the sprites so far hide of it; own: a part of the present sprite */
static void draw(float ua, float va, float w1, float ub, float vb, float w2, int kind, boolean own)
{
    const float x = ub - ua, y = vb - va, len = sqrtf(x * x + y * y);
    const float farthest = minf(w1, w2);
    const int a = (int)((minf(ua, ub) + 1.0f) * (COLS / 2)), b = (int)((maxf(ua, ub) + 1.0f) * (COLS / 2));
    const float least = own ? 0.008f : 0.012f;
    uint8_t front[THINGS];
    int n_front = 0, from = -1;

    if (len * RADIUS <= least) return;
    for (int i = 0; i < n_things; i++)                          /* those that can hide any of it */
        if (things[i].w > farthest * 1.0001f && things[i].c1 <= b && things[i].c2 >= a) front[n_front++] = (uint8_t)i;
    if (!n_front && !own && a >= 0 && b < COLS) {
        line(kind, ua, va, ub, vb);
        return;
    }
    const int n = 1 + (int)(len / 0.006f);
    const float step = 1.0f / (float)n;
    for (int i = 0; i <= n; i++) {
        boolean open = i < n;

        if (open) {
            const float m = ((float)i + 0.5f) * step, u = ua + x * m, v = va + y * m, w = (w1 + (w2 - w1) * m) * 1.0001f;
            const int c = (int)((u + 1.0f) * (COLS / 2));

            if (u < -1.0f || c >= COLS || (own && (v > open_hi[c] || v < open_lo[c]))) open = false;
            const int h = (int)(v * 16384.0f);
            for (int k = 0; k < n_front && open; k++) {
                const thing_t *t = &things[front[k]];

                if (c >= t->c1 && c <= t->c2 && t->w > w && h < covers[t->at + c - t->c1].hi && h > covers[t->at + c - t->c1].lo) open = false;
            }
        }
        if (open && from < 0) from = i;
        if (!open && from >= 0) {
            const float p = (float)from * step, q = (float)i * step;

            if ((q - p) * len * RADIUS > least) line(kind, ua + x * p, va + y * p, ua + x * q, va + y * q);
            from = -1;
        }
    }
}
static void stroke(float ua, float va, float ub, float vb) { draw(ua, va, depth, ub, vb, depth, part, true); }

static boolean behind(const vissprite_t *s, const wall_t *a, float scale)
{
    const float lo = minf(a->scale1, a->scale2), hi = maxf(a->scale1, a->scale2);

    return hi < scale || (lo < scale && !R_PointOnSegSide(s->gx, s->gy, (seg_t *)a->seg));   /* the wall is behind it */
}

/* What the walls in front leave of columns c1 to c2; s NULL: the weapon */
static void window(const vissprite_t *s)
{
    for (int c = c1; c <= c2; c++) {
        edges(col_u(c), &open_hi[c], &open_lo[c]);
    }
    if (!s) return;
    const float gz = f(s->gz), gzt = f(s->gzt), scale = f(s->scale);
    for (int i = 0; i < n_walls; i++) {
        const wall_t *a = &walls[i];

        if (a->x1 > c2 || a->x2 < c1 || (!a->solid && !a->sil) || behind(s, a, scale)) continue;
        for (int c = a->x1 > c1 ? a->x1 : c1; c <= a->x2 && c <= c2; c++) {
            const float u = maxf(a->u1, minf(a->u2, col_u(c)));

            if (a->solid) { open_hi[c] = open_lo[c] = 0.0f; continue; }
            if ((a->sil & SIL_BOTTOM) && gz < a->bsil) open_lo[c] = maxf(open_lo[c], v_at(a, maxf(a->ff, a->bf), u));
            if ((a->sil & SIL_TOP) && gzt > a->tsil && !a->sky) open_hi[c] = minf(open_hi[c], v_at(a, minf(a->fc, a->bc), u));
        }
    }
}

/* What a sprite of w pixels fills in each column; rows NULL: a card, h high */
static void fill(int w, int h, const uint8_t *rows)
{
    c1 = (int)ceilf((u0 + 1.0f) * (COLS / 2) - 0.5f);
    c2 = (int)floorf((u0 + (float)w * du + 1.0f) * (COLS / 2) - 0.5f);
    if (c1 < 0) c1 = 0;
    if (c2 > COLS - 1) c2 = COLS - 1;
    for (int c = c1; c <= c2; c++) {
        int i = (int)floorf((col_u(c) - u0) / du);

        fill_hi[c] = fill_lo[c] = 0.0f;
        if (i < 0 || i >= w) continue;
        if (flip) i = w - 1 - i;
        if (rows && !rows[2 * i + 1]) continue;
        fill_hi[c] = v0 - (rows ? (float)rows[2 * i] : 0.0f) * dv;
        fill_lo[c] = v0 - (rows ? (float)rows[2 * i + 1] : (float)h) * dv;
    }
}

/* It is drawn: from now on it hides what is behind it */
static void hide(void)
{
    if (c2 < c1 || n_things == THINGS || n_covers + c2 - c1 >= COVERS) return;
    things[n_things++] = (thing_t){ depth, (int16_t)c1, (int16_t)c2, (uint16_t)n_covers };
    for (int c = c1; c <= c2; c++) {
        const float hi = minf(fill_hi[c], open_hi[c]), lo = maxf(fill_lo[c], open_lo[c]);

        covers[n_covers].hi = (int16_t)(hi * 16384.0f);
        covers[n_covers++].lo = (int16_t)(hi > lo ? lo * 16384.0f : hi * 16384.0f);
    }
}

static void outline(const uint8_t *p, const uint8_t *end, int w)
{
    while (p < end) {
        float x1, y1, x2, y2;

        point(&p, &x1, &y1);
        for (boolean last = false; !last; x1 = x2, y1 = y2) {
            last = point(&p, &x2, &y2);
            stroke(u0 + (flip ? (float)w - x1 : x1) * du, v0 - y1 * dv, u0 + (flip ? (float)w - x2 : x2) * du, v0 - y2 * dv);
        }
    }
}

static void sprite(const vissprite_t *s, const uint8_t *t, boolean plain)
{
    static const float sizes[DOOMTRACE_LEVELS] = DOOMTRACE_SIZES;
    const int w = i16(t), h = i16(t + 2);
    const float size = du * RADIUS;             /* a pixel, in picture units */
    int k = 0;

    fill(w, h, t + 8 + 2 * (DOOMTRACE_LEVELS + 1));
    if (c2 < c1) return;
    window(s);
    while (k < DOOMTRACE_LEVELS - 1 && size * size < sizes[k] * sizes[k + 1]) k++;      /* the nearest */
    const uint8_t *from = t + (t[8 + 2 * k] | t[9 + 2 * k] << 8), *p = from + (from[0] | from[1] << 8), *q = from + (from[2] | from[3] << 8);
    const uint8_t *end = t + (s ? t[10 + 2 * k] | t[11 + 2 * k] << 8 : i16(t + 8) + (from[2] | from[3] << 8));
    outline(from + 4, p, w);
    if (plain || (float)h * size < 0.16f) return;               /* small: its outline tells enough */
    outline(p, q, w);
    if (s && (float)h * size > 0.45f) outline(q, end, w);         /* large: its lightest parts too */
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
static void key_item(const vissprite_t *s, const uint8_t *t, char letter)
{
    const float foot = v0 - (float)i16(t + 2) * dv, mid = u0 + (float)i16(t) * du / 2.0f;
    const float half = maxf(0.045f / RADIUS, 4.0f * dv);        /* the letter's, in screen units */
    float v[CARD_LINES][4], w;
    int n = card(letter, v);

    u0 = mid - CARD_W * du / 2.0f;
    v0 = foot + CARD_H * dv;
    doomlines_letter(letter, v + 5, 0, &w);
    const float reach = (w / 2.0f + 0.4f) * half;
    fill((int)CARD_W, (int)CARD_H, NULL);
    const int a = c1, b = c2;                                   /* the card's columns; its letter's may be more */
    for (int c = 0; c < COLS; c++) if (fabsf(col_u(c) - mid) <= reach) { if (c < c1 || c2 < c1) c1 = c; if (c > c2) c2 = c; }
    if (c2 < c1) return;
    window(s);
    for (int c = c1; c <= c2; c++) {                            /* it hides what is behind it, too */
        if (c < a || c > b) fill_lo[c] = fill_hi[c] = v0;
        if (fabsf(col_u(c) - mid) <= reach) fill_hi[c] = v0 + 2.9f * half;
    }
    for (int i = 0; i < 5; i++) stroke(u0 + v[i][0] * du, v0 - v[i][1] * dv, u0 + v[i][2] * du, v0 - v[i][3] * dv);
    n = doomlines_letter(letter, v, CARD_LINES, &w);
    for (int i = 0; i < n; i++)
        stroke(mid + (v[i][0] - w / 2.0f) * half, v0 + (v[i][1] + 0.5f) * half, mid + (v[i][2] - w / 2.0f) * half, v0 + (v[i][3] + 0.5f) * half);
}

static void sprites_seen(void)
{
    static uint8_t order[MAXVISSPRITES];
    static float w_of[MAXVISSPRITES];
    int n = 0;

    for (int i = 0; i < vissprite_p - vissprites; i++) {        /* the nearest first */
        const vissprite_t *s = &vissprites[i];
        const float z = (f(s->gx) - vx) * vc + (f(s->gy) - vy) * vs;
        int k = n;

        if (z < NEAR) continue;
        w_of[i] = 1.0f / z;
        for (; k && w_of[order[k - 1]] < w_of[i]; k--) order[k] = order[k - 1];
        order[k] = (uint8_t)i;
        n++;
    }
    for (int i = 0; i < n; i++) {
        const vissprite_t *s = &vissprites[order[i]];
        const uint8_t *t = doomtrace_sprite(s->patch);
        const char key = key_sprite(s->patch);

        depth = w_of[order[i]];
        flip = s->xiscale < 0;
        du = depth;
        dv = TALL * depth;
        u0 = ((f(s->gx) - vx) * vs - (f(s->gy) - vy) * vc - f(spriteoffset[s->patch])) * depth;
        v0 = TALL * (f(s->gzt) - vz) * depth;
        /* the dead are dim once they lie there, spectres always */
        part = (s->mobjflags & MF_SHADOW) || ((s->mobjflags & MF_CORPSE) && i16(t + 2) < 32) ? DOOMLINES_DIM : DOOMLINES_THINGS;
        if (key) key_item(s, t, key);
        else sprite(s, t, part == DOOMLINES_DIM);
        /* spectres, the dead and what splashes (blood, puffs, fog) hide nothing: close up they would fill the view */
        if (!((s->mobjflags & (MF_SHADOW | MF_CORPSE)) || (s->mobjflags & (MF_NOBLOCKMAP | MF_MISSILE)) == MF_NOBLOCKMAP)) hide();
    }
}

static void weapon(void)
{
    const player_t *pl = &players[displayplayer];

    for (int i = 0; i < NUMPSPRITES; i++) {
        const pspdef_t *w = &pl->psprites[i];

        if (!w->state) continue;
        const spriteframe_t *fr = &sprites[w->state->sprite].spriteframes[w->state->frame & FF_FRAMEMASK];
        const int lump = fr->lump[0];

        depth = i ? 10.0f : 11.0f;              /* nearer than all else, the weapon before its flash */
        flip = fr->flip[0];
        du = 1.0f / 160.0f;
        dv = TALL / 160.0f;
        u0 = (f(w->sx) - 160.0f - f(spriteoffset[lump])) / 160.0f;
        v0 = TALL * (100.0f - (f(w->sy) - f(spritetopoffset[lump]))) / 160.0f;
        part = DOOMLINES_OWN;
        sprite(NULL, doomtrace_sprite(lump), i > 0);
        hide();
    }
}

/* ------------------------------------------------------------------ waves */

/* On floors that hurt: small waves, each an arc up and one down (an orbit each), at fixed places of the map, up and
   down in turn. Far away every other one of every other row */
#define WAVES    40             /* the most in a frame */
#define WAVE_GAP 48.0f          /* map units from one to the next */
#define WAVE_R   7.0f           /* half an arc's width */
#define WAVE_H   3.0f
#define WAVE_FAR 640
#define WAVE_MID 448

static boolean pool_at(float u, float v)
{
    const int c = (int)floorf((u + 1.0f) * (COLS / 2)), h = (int)(v * 16384.0f);

    if (c < 0 || c >= COLS) return false;
    for (int k = 0; k < POOLS; k++) if (h > pools[c][k].lo && h < pools[c][k].hi) return true;
    return false;
}

/* Their arcs, before the sprites, behind the walls' strokes: u1, v1 the middle, u2, v2 the half axes, v2 < 0: downwards */
static void waves(void)
{
    static const int16_t rings[] = { 0, 128, 256, WAVE_MID, WAVE_FAR };     /* the nearest first */
    const int i0 = (int)floorf(vx / WAVE_GAP), j0 = (int)floorf(vy / WAVE_GAP);
    int left = WAVES;

    if (!any_pool) return;
    for (int ring = 0; ring < 4; ring++) {
        const int n = (int)((float)rings[ring + 1] * 1.42f / WAVE_GAP) + 1;

        for (int j = j0 - n; j <= j0 + n; j++) for (int i = i0 - n; i <= i0 + n; i++) {
            if (rings[ring] >= WAVE_MID && ((i | j) & 1)) continue;
            /* a row is half a gap off the next, and none lies quite in line */
            const float x = ((float)i + 0.5f * (float)(j & 1) + 0.06f * (float)((i * 5 + j * 3) & 3)) * WAVE_GAP;
            const float y = ((float)j + 0.10f * (float)((i * 3 + j) & 3)) * WAVE_GAP, dx = x - vx, dy = y - vy, z = dx * vc + dy * vs;

            if (z < NEAR || z < (float)rings[ring] || z >= (float)rings[ring + 1]) continue;
            const float w = 1.0f / z, u = (dx * vs - dy * vc) * w, r = WAVE_R * w, h = TALL * WAVE_H * w;
            if (fabsf(u) > 1.0f + 2.0f * r) continue;
            const sector_t *s = R_PointInSubsector((fixed_t)(x * 65536.0f), (fixed_t)(y * 65536.0f))->sector;
            const float v = TALL * (f(s->floorheight) - vz) * w;
            if (!hurts(s) || !pool_at(u, v)) continue;
            const boolean turn = ((leveltime >> 4) + i + j) & 1;

            for (int side = 0; side < 2; side++) {
                const float up = (side == 0) != turn ? h : -h, at = side ? u + r : u - r;

                if (pool_at(side ? u + 2.0f * r : u - 2.0f * r, v) && pool_at(at, v + up)) add(at, v, w, r, up, w);
            }
            if (!--left) return;
        }
    }
}

/* One of them, unless a sprite hides its middle or an end */
static void wave(const stroke_t *s)
{
    for (int k = -1; k <= 1; k++) {
        const int c = (int)floorf((s->u1 + (float)k * s->u2 + 1.0f) * (COLS / 2)), h = (int)((s->v1 + (k ? 0.0f : s->v2)) * 16384.0f);

        for (int i = 0; i < n_things; i++) {
            const thing_t *t = &things[i];

            if (c >= t->c1 && c <= t->c2 && t->w > s->w1 && h < covers[t->at + c - t->c1].hi && h > covers[t->at + c - t->c1].lo) return;
        }
    }
    doomlines_light = light(1.0f / s->w1);
    doomlines_put(DOOMLINES_ELLIPSE, s->v2 > 0.0f ? 0x0f : 0xf0, DOOMLINES_WALLS, RADIUS * s->u1, RADIUS * s->v1, RADIUS * s->u2, RADIUS * fabsf(s->v2));
}

/* ------------------------------------------------------------- the picture */

static doomlines_shape_t *out;
static int n_out, max_out;

#ifndef DOOMLINES_DIRECT                /* (the Pico's goes straight into the clock's display list) */
void doomlines_put(int kind, int mask, int part, float a, float b, float c, float d)
{
    wanted++;
    if (n_out < max_out) out[n_out++] = (doomlines_shape_t){ (uint8_t)kind, (uint8_t)mask, (uint8_t)part, doomlines_light, { a, b, c, d } };
}
#endif

/* Level strokes that go on where another ends become one: walls are cut by the BSP and by their textures. Found by
   where they start, in slices across the screen */
#define SLICES 128
static int slice(float u) { const int i = (int)((u + 1.0f) * (SLICES / 2)); return i < 0 ? 0 : i >= SLICES ? SLICES - 1 : i; }
static void join(void)
{
    static int16_t top[SLICES], next[STROKES];

    memset(top, 0xff, sizeof top);
    for (int i = n_strokes - 1; i >= 0; i--) { const int k = slice(strokes[i].u1); next[i] = top[k]; top[k] = (int16_t)i; }
    for (int i = 0; i < n_strokes; i++) {
        stroke_t *a = &strokes[i];

        if (a->w1 < 0.0f) continue;                             /* gone into another */
        for (boolean found = true; found;) {
            found = false;
            for (int k = slice(a->u2 - 0.004f); k <= slice(a->u2 + 0.004f) && !found; k++) for (int j = top[k]; j >= 0; j = next[j]) {
                stroke_t *b = &strokes[j];

                if (i == j || b->w1 < 0.0f || fabsf(a->u2 - b->u1) > 0.004f || fabsf(a->v2 - b->v1) > 0.004f) continue;
                const float ax = a->u2 - a->u1, ay = a->v2 - a->v1, bx = b->u2 - b->u1, by = b->v2 - b->v1;
                if (ax * bx + ay * by <= 0.0f || fabsf(ax * by - ay * bx) > 0.004f * sqrtf((ax + bx) * (ax + bx) + (ay + by) * (ay + by))) continue;
                a->u2 = b->u2; a->v2 = b->v2; a->w2 = b->w2;
                b->w1 = -1.0f;
                found = true;
                break;
            }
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

/* Below Doom's picture: health behind a cross, ammunition behind a cartridge; a ring round it all when hit. On a scope in
   the lower corners, the keys beside the health */
static void status(void)
{
    const player_t *p = &players[displayplayer];
    const ammotype_t a = weaponinfo[p->readyweapon].ammo;
    const float y = doomlines_wide ? -0.99f : -1.13f, h = 0.09f, left = doomlines_wide ? -1.22f : -0.46f, right = doomlines_wide ? 0.98f : 0.164f;

    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, left, y + h / 2, left + 0.08f, y + h / 2);
    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, left + 0.04f, y + h / 2 - 0.04f, left + 0.04f, y + h / 2 + 0.04f);
    number(p->health, left + 0.12f, y, h, DOOMLINES_OWN);
    if (a != am_noammo) {
        doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, right + 0.016f, y + h / 2, 0.016f, 0.045f);
        number(p->ammo[a], right + 0.066f, y, h, DOOMLINES_OWN);
    }
    char keys[4] = "";                                          /* the keys one has, in the middle */
    int n = 0;
    for (int i = 0; i < 3; i++) if (p->cards[i] || p->cards[i + 3]) keys[n++] = "BYR"[i];
    keys[n] = 0;
    doomlines_text(keys, doomlines_wide ? left + 0.36f : 0.02f - doomlines_text_width(keys, 0.075f) / 2.0f, y, 0.075f, DOOMLINES_OWN);
    if (p->damagecount > 0 && doomlines_wide) {
        const float x = RADIUS - 0.02f, e = DOOMLINES_HIGH - 0.02f;

        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, -x, -e, x, -e);
        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, x, -e, x, e);
        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, x, e, -x, e);
        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, -x, e, -x, -e);
    } else if (p->damagecount > 0) doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, 0.0f, 0.0f, 1.28f, 1.28f);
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
    doomlines_begin(o, max);
    n_strokes = n_walls = n_things = n_posts = n_covers = 0;
    vx = f(viewx); vy = f(viewy); vz = f(viewz); vc = f(viewcos); vs = f(viewsin);
    for (int c = 0; c < COLS; c++) {
        edges(col_u(c), &wtop[c], &wbot[c]);
    }
    memset(pools, 0, sizeof pools);
    any_pool = false;
    doomlines_links(&first, &link);
    for (const drawseg_t *d = drawsegs; d < ds_p; d++) wall(d);
    join();
    const int n_edges = n_strokes;
    waves();
    weapon();
    sprites_seen();
    status();
    for (int i = 0; i < n_edges; i++) {         /* the walls: last, as they are the first to go if it gets too much */
        const stroke_t *s = &strokes[i];

        if (s->w1 < 0.0f) continue;
        const float z = 2.0f / (s->w1 + s->w2);
        doomlines_light = light(z);
        draw(s->u1, s->v1, s->w1, s->u2, s->v2, s->w2, z > FAR ? DOOMLINES_DIM : DOOMLINES_WALLS, false);
    }
    for (int i = n_edges; i < n_strokes; i++) wave(&strokes[i]);
    doomlines_light = 16;
    const int now[5] = { n_strokes, n_walls, n_posts, n_covers, n_things };
    for (int i = 0; i < 5; i++) if (now[i] > doomlines_most[i]) doomlines_most[i] = now[i];
    return n_out;
}
