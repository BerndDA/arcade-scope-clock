/* See jackfly.h. GPL-2.0-or-later, as FITD. */
#include "common.h"

#include <math.h>
#include <string.h>

#include <algorithm>

#include "jackfly.h"
#include "jacklines.h"
#include "jackseen.h"

extern const s16 cosTable[];
void SetPosCamera(int x, int y, int z);
void SetAngleCamera(int x, int y, int z);
void SetProjection(int x, int y, int a, int b, int c);

#define NEAR 60.0f
#define PAUSE 60                /* ticks after a flight: a camera that changes again before is a cut, as at a zone's border */

static struct { float at[3], m[3][3], focal[3]; } eye;
static struct { bool on; float t; int from, to; } fly;
bool jackfly_on(void) { return fly.on; }
/* The camera that follows: the eye, and what it looks at; which rooms are drawn (1 the shop, 2 the store room); when it
   begins, the way there from the game's own (from, where it is, where it looks), 0 to 1 */
static struct { bool on; float at[3], to[3]; int rooms, from; float gone, from_at[3], from_to[3]; } behind;
static uint8_t there[256];                      /* the boxes that hide something from here */

static const fly_box *boxes(const fly_data *d) { return (const fly_box *)(d + 1); }
static const fly_stroke *strokes(const fly_data *d) { return (const fly_stroke *)(boxes(d) + d->boxes); }

/* ---- The camera ---- */

/* As the engine turns a point (renderer.cpp's transformPoint()) */
static void look(const int *at, const int *angle, const int *focal)
{
    const auto c = [&](int i) { return (float)cosTable[angle[i] & 0x3ff] / 32768.0f; };
    const auto s = [&](int i) { return (float)cosTable[(angle[i] + 0x100) & 0x3ff] / 32768.0f; };
    const float xc = c(0), xs = s(0), yc = c(1), ys = s(1), zc = c(2), zs = s(2);

    for (int k = 0; k < 3; k++) {
        const float p[3] = { k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f };
        const float x = p[0] * ys - p[2] * yc, z = p[0] * yc + p[2] * ys, y = p[1] * xs - z * xc;

        eye.m[0][k] = x * zs - y * zc;
        eye.m[1][k] = x * zc + y * zs;
        eye.m[2][k] = p[1] * xc + z * xs;
        eye.at[k] = (float)at[k];
        eye.focal[k] = (float)focal[k];
    }
}

struct seen_t { float x, y, z; };               /* before its place on the screen */
static seen_t JACK_HOT turn(const float *p)
{
    const float d[3] = { p[0] - eye.at[0], p[1] - eye.at[1], p[2] - eye.at[2] };
    const auto r = [&](int i) { return eye.m[i][0] * d[0] + eye.m[i][1] * d[1] + eye.m[i][2] * d[2]; };

    return { r(0), r(1), r(2) + eye.focal[0] };
}
static seen_t cut(const seen_t &a, const seen_t &b) { const float t = (NEAR - a.z) / (b.z - a.z); return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, NEAR }; }
static jack_point screen(const seen_t &p) { return { p.x * eye.focal[1] / p.z + 160.0f, p.y * eye.focal[2] / p.z + 100.0f, p.z }; }

/* Whether a box is beside the picture or behind the eye as a whole: known by five planes, each a little outside */
static struct { float n[3], at; } planes[5];
static void edges(void)
{
    for (int i = 0; i < 5; i++) {
        const int axis = i >> 1;                /* 0: left, right; 1: above, below; 2: behind */
        const float far = axis == 0 ? 162.0f : 102.0f, f = axis == 2 ? 0.0f : i & 1 ? -eye.focal[1 + axis] : eye.focal[1 + axis], z = axis == 2 ? 1.0f : far;

        planes[i].at = eye.focal[0] * z - (axis == 2 ? NEAR - 1.0f : 0.0f);
        for (int k = 0; k < 3; k++) {
            planes[i].n[k] = eye.m[axis == 2 ? 0 : axis][k] * f + eye.m[2][k] * z;
            planes[i].at -= planes[i].n[k] * eye.at[k];
        }
    }
}
static bool JACK_HOT beside(const fly_box &b)
{
    for (const auto &p : planes) {
        float most = p.at;                      /* at its corner farthest inside */
        for (int k = 0; k < 3; k++) most += p.n[k] * (float)(p.n[k] > 0.0f ? b.b[k] : b.a[k]);
        if (most < 0.0f) return true;
    }
    return false;
}

/* ---- What hides ---- */

static bool JACK_HOT hides(const fly_data *d, const fly_box &b)
{
    const int16_t *r = d->rooms[b.room];

    if ((b.away & 1 && eye.at[0] <= r[0]) || (b.away & 2 && eye.at[0] >= r[1]) || (b.away & 4 && eye.at[2] <= r[2]) || (b.away & 8 && eye.at[2] >= r[3])) return false;
    if (b.away & 16 && eye.at[0] < FLY_FRONT) return false;
    for (int k = 0; k < 3; k++) if (eye.at[k] <= (float)b.a[k] - 80.0f || eye.at[k] >= (float)b.b[k] + 80.0f) return true;
    return false;                               /* we fly through it */
}

/* As long as the eye rests: the walls of the frame before, and of the room's strokes only those that were in the picture */
static uint32_t in_picture[FLY_WHOLE / 32];
static enum { MOVES, RESTS, KNOWN } still;       /* known: in_picture is, too */
static bool line_in;                            /* the last line() was in the picture */

static void JACK_HOT walls(const fly_data *d)
{
    static decltype(eye) last;
    static bool any;

    still = any && !memcmp(&last, &eye, sizeof eye) ? still == MOVES ? RESTS : still : MOVES;
    last = eye;
    any = true;
    if (still != MOVES) { jack_walls_again(); return; }
    edges();
    for (int i = 0; i < d->boxes; i++) {
        const fly_box &b = boxes(d)[i];

        if (!(there[i] = hides(d, b))) continue;
        if ((b.b[0] - b.a[0] <= 100) + (b.b[1] - b.a[1] <= 100) + (b.b[2] - b.a[2] <= 100) >= 2) continue;   /* a bar: not worth its time */
        if (beside(b)) continue;
        seen_t at[8];                           /* its corners, bit k: the farther one along axis k */
        uint8_t have = 0;
        for (int k = 0; k < 6; k++) {
            const int axis = k >> 1, u = (axis + 1) % 3, w = (axis + 2) % 3;
            const int16_t *side = k & 1 ? b.b : b.a;
            seen_t v[4];
            jack_point out[8];
            int n = 0;

            if (k & 1 ? eye.at[axis] <= side[axis] : eye.at[axis] >= side[axis]) continue;
            for (int c = 0; c < 4; c++) {
                const int i = (k & 1) << axis | (c == 1 || c == 2) << u | (c >= 2) << w;

                if (!(have >> i & 1)) {
                    const float p[3] = { (float)(i & 1 ? b.b : b.a)[0], (float)(i & 2 ? b.b : b.a)[1], (float)(i & 4 ? b.b : b.a)[2] };
                    at[i] = turn(p);
                    have |= (uint8_t)(1 << i);
                }
                v[c] = at[i];
            }
            for (int c = 0; c < 4; c++) {
                const seen_t &p = v[c], &q = v[(c + 1) & 3];

                if (p.z >= NEAR) out[n++] = screen(p);
                if ((p.z >= NEAR) != (q.z >= NEAR)) out[n++] = screen(cut(p, q));
            }
            if (n >= 3) jack_wall(out, n);
        }
    }
}

/* ---- The strokes ---- */

static float sx(float x) { return (x - 160.0f) / 160.0f * 1.3f; }
static float sy(float y) { return (100.0f - y) / 100.0f * 0.975f; }

static void JACK_HOT line(const fly_stroke &s)
{
    line_in = false;
    const float pa[3] = { (float)s.a[0], (float)s.a[1], (float)s.a[2] }, pb[3] = { (float)s.b[0], (float)s.b[1], (float)s.b[2] };
    seen_t a = turn(pa), b = turn(pb);

    if (a.z < NEAR && b.z < NEAR) return;
    if (a.z < NEAR) a = cut(a, b); else if (b.z < NEAR) b = cut(b, a);
    const float ax = a.x * eye.focal[1], ay = a.y * eye.focal[2], bx = b.x * eye.focal[1], by = b.y * eye.focal[2];
    if ((ax < -161.0f * a.z && bx < -161.0f * b.z) || (ax > 161.0f * a.z && bx > 161.0f * b.z) || (ay < -101.0f * a.z && by < -101.0f * b.z) || (ay > 101.0f * a.z && by > 101.0f * b.z)) return;     /* beside the picture, as most are */
    const jack_point p = screen(a), q = screen(b);
    const float dx = q.x - p.x, dy = q.y - p.y, wa = 1.0f / p.z, wb = 1.0f / q.z, k[4] = { -dx, dx, -dy, dy }, l[4] = { p.x, 319.9f - p.x, p.y, 199.9f - p.y };
    float t0 = 0.0f, t1 = 1.0f;

    for (int i = 0; i < 4; i++) {
        if (k[i] == 0.0f) { if (l[i] < 0.0f) return; continue; }
        const float t = l[i] / k[i];
        if (k[i] < 0.0f) t0 = std::max(t0, t); else t1 = std::min(t1, t);
    }
    if (t0 >= t1) return;
    const float len = (t1 - t0) * std::max(fabsf(dx), fabsf(dy));
    if (len < (behind.on ? 4.0f : 1.0f)) return;
    line_in = true;
    const int n = std::max(1, (int)ceilf(len * 0.34f));  /* a look at every third pixel */
    int from = -1, last = -1;
    const auto end = [&]() {
        if (from >= 0 && (last - from >= 1 || n <= 1)) {
            const float c = t0 + (t1 - t0) * (float)from / (float)n, e = t0 + (t1 - t0) * (float)last / (float)n;
            doomlines_put(DOOMLINES_LINE, 0xff, s.side & FLY_BRIGHT ? DOOMLINES_WALLS : DOOMLINES_DIM, sx(p.x + dx * c), sy(p.y + dy * c), sx(p.x + dx * e), sy(p.y + dy * e));
        }
        from = -1;
    };

    for (int i = 0; i <= n; i++) {
        const float t = t0 + (t1 - t0) * (float)i / (float)n;

        if (!jack_open(p.x + dx * t, p.y + dy * t, wa + (wb - wa) * t)) { if (from >= 0 && i - last > 1) end(); continue; }
        if (from < 0) from = i;
        last = i;
    }
    end();
}

static void ellipse(const fly_stroke &s)
{
    const float c[3] = { (float)s.a[0], (float)s.a[1], (float)s.a[2] };
    const seen_t v = turn(c);

    if (v.z < NEAR) return;
    const jack_point p = screen(v);
    float rx = (float)s.b[0] * eye.focal[1] / v.z;
    const float ry = (float)s.b[1] * eye.focal[2] / v.z;
    if (s.side) {                               /* on a side: the narrower, the more it is seen from beside */
        const int axis = s.side >> 3 & 3;
        const float t = fabsf(eye.at[axis] - (float)s.a[axis]) / v.z;
        if (t < 0.35f) return;
        rx *= std::min(t, 1.0f);
    }
    if (behind.on && rx < 1.5f) return;
    if (rx < 100.0f && ry < 100.0f && jack_open(p.x, p.y, 1.0f / v.z)) doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_DIM, sx(p.x), sy(p.y), sx(160.0f + rx), sy(100.0f - ry));
}

/* Of a box's edge a face that looks here */
static bool faces(const fly_stroke &s)
{
    const int axis = s.side >> 3 & 3;

    if (!there[s.box]) return false;
    if (s.side & 4) return true;
    for (int i = 0; i < 2; i++) {
        const int u = (axis + 1 + i) % 3;
        if (s.side >> i & 1 ? eye.at[u] > (float)s.a[u] : eye.at[u] < (float)s.a[u]) return true;
    }
    return false;
}

/* A room as one: 0 the shop, 1 the store room */
static void JACK_HOT whole(const fly_data *d, int room)
{
    const fly_stroke *all = strokes(d);
    const uint16_t *number = (const uint16_t *)(all + d->from[FLY_CAMERAS + 2]);

    for (int i = d->whole[room]; i < d->whole[room + 1]; i++) {
        uint32_t &in = in_picture[i / 32];
        const uint32_t bit = 1u << i % 32;

        if (still == KNOWN && !(in & bit)) continue;
        const fly_stroke &s = all[number[i]];
        if (s.kind == FLY_ROUND) { ellipse(s); in |= bit; continue; }
        line_in = false;
        if (s.kind == FLY_LINE || faces(s)) line(s);
        if (line_in) in |= bit; else in &= ~bit;
    }
}

static void JACK_HOT drawing(const fly_data *d, int i, int without)
{
    for (const fly_stroke *s = strokes(d) + d->from[i], *e = strokes(d) + d->from[i + 1]; s < e; s++) {
        if (s->too & without) continue;
        if (s->kind == FLY_ROUND) ellipse(*s); else if (s->kind == FLY_LINE || faces(*s)) line(*s);
    }
}

/* First the one's drawing, last the other's, between them both, but not twice what both have; the boxes' edges where
   neither has a line */
bool jackfly_room(void)
{
    const fly_data *d = jackfly_data();

    if (behind.on) {                            /* all the drawings of the shop as one */
        static int rooms;
        if (still == KNOWN && behind.rooms != rooms) still = RESTS;
        if (behind.rooms & 1) whole(d, 0);
        if (behind.rooms & 2) whole(d, 1);
        rooms = behind.rooms;
        if (still == RESTS) still = KNOWN;
        if (behind.gone < 0.6f) drawing(d, behind.from, 0);
        return true;
    }
    if (!fly.on) return false;
    const bool a = fly.t < 0.8f, b = fly.t > 0.3f, first = fly.t <= 0.6f;

    if (a) drawing(d, fly.from, first ? 0 : 1 << fly.to);
    if (b) drawing(d, fly.to, first && a ? 1 << fly.from : 0);
    if (fly.t > 0.05f && fly.t < 0.95f) drawing(d, FLY_CAMERAS, (a ? 1 << fly.from : 0) | (b ? 1 << fly.to : 0));
    return true;
}

/* ---- The flight ---- */

static int turned(int from, int to) { return ((to - from + 512) & 1023) - 512; }

/* Where the shop's two doors are; the store room is behind the one, the street before the other */
static const int16_t DOOR[2][3] = { { -8600, -1050, -4300 }, { -1600, -1050, -2100 } };
static int place(const fly_camera &c) { return c.at[0] < -8600 ? 0 : c.at[0] > 5000 ? 2 : 1; }          /* (the one before the window looks in: no way round) */

static void view(const int *at, const int *angle, const int *focal)
{
    const roomDataStruct &r = roomDataTable[(size_t)currentRoom];

    SetAngleCamera(angle[0], angle[1], angle[2]);
    SetPosCamera(at[0] - r.worldX * 10, at[1] + r.worldY * 10, at[2] + r.worldZ * 10);
    SetProjection(160, 100, focal[0], focal[1], focal[2]);
}

/* The toy train in the shop window is made for the camera before it (7) only: its loop lies below the sill, and larger.
   Seen from there it is the same moved towards that camera until it stands on the sill, and that much smaller; for
   another eye that is the same as an eye farther away, the depth less. */
#define TRAIN 24                /* its body */
#define WINDOW 7
#define SILL (-500.0f)
static void figure(const fly_data *d, const tObject &o, const int *at, const int *angle, const int *focal)
{
    sBody *b = HQR_Get(HQ_Bodys, o.bodyNum);
    const auto draw = [&]() { AffObjet(o.worldX + o.stepX, o.worldY + o.stepY, o.worldZ + o.stepZ, o.alpha, o.beta, o.gamma, b); };

    if (!b) return;
    if (o.bodyNum != TRAIN) { draw(); return; }
    const fly_camera &c = d->cameras[WINDOW];
    const int other[3] = { c.at[0], c.at[1], c.at[2] }, turn[3] = { c.angle[0], c.angle[1], c.angle[2] }, lens[3] = { c.focal[0], c.focal[1], c.focal[2] };
    float from[3];                              /* where that camera's lines of sight meet */

    look(other, turn, lens);
    for (int k = 0; k < 3; k++) from[k] = eye.at[k] - eye.m[2][k] * eye.focal[0];
    look(at, angle, focal);
    const float s = (SILL - from[1]) / ((float)(o.worldY + o.stepY - roomDataTable[(size_t)currentRoom].worldY * 10) - from[1]);
    int far[3];
    for (int k = 0; k < 3; k++) far[k] = (int)(from[k] + (eye.at[k] - eye.m[2][k] * eye.focal[0] - from[k]) / s + eye.m[2][k] * eye.focal[0]);
    view(far, angle, focal);
    jack_nearer = s;
    draw();
    jack_nearer = 1.0f;
    view(at, angle, focal);
}

static void figures(const fly_data *d, const int *at, const int *angle, const int *focal)
{
    for (int i = 0; i < NbAffObjets; i++) {
        if (Index[i] & 0x8000) continue;
        const tObject &o = ListObjets[(size_t)Index[i]];

        if (o.indexInWorld == -1 || o.bodyNum == -1 || o.objectType & (AF_SPECIAL | AF_OBJ_2D)) continue;
        figure(d, o, at, angle, focal);
    }
}

/* ---- A camera that follows ---- */

bool jackfly_follow;

/* How far from p towards q nothing solid is in the way, 0 to 1; low things don't count, one looks over them */
static float way(const fly_data *d, const float *p, const float *q)
{
    float most = 1.0f;

    for (int i = 0; i < d->boxes; i++) {
        const fly_box &b = boxes(d)[i];
        float t0 = 0.0f, t1 = 1.0f;

        for (int k = 0; k < 3; k++) {
            const float s = q[k] - p[k], l = (float)b.a[k] - 150.0f, h = (float)b.b[k] + 150.0f;

            if (fabsf(s) < 1.0f) { if (p[k] < l || p[k] > h) t1 = -1.0f; continue; }
            t0 = std::max(t0, std::min((l - p[k]) / s, (h - p[k]) / s));
            t1 = std::min(t1, std::max((l - p[k]) / s, (h - p[k]) / s));
        }
        if (t0 <= t1 && t0 > 0.0f) most = std::min(most, t0);
    }
    return most;
}

/* Whoever stands before Jack's box talks to him: close to his face then; to hers from beside the box while she gives him
   something, with cuts, as in a film */
#define JACK_BODY 16
static const float JACK_HEAD[3] = { -5700.0f, -1720.0f, 2421.0f }, JACK_EYE[3] = { -4640.0f, -1820.0f, 2650.0f };
static const float HER_HEAD[3] = { -5330.0f, -1230.0f, 2440.0f }, HER_EYE[3] = { -5700.0f, -1480.0f, 3200.0f };
#define GIVES 48                /* her movement with the sweets */
#define MIRROR_BODY 14          /* she with the mirror in her hand */
#define HER_TICKS 100           /* so long her face, then his again */
/* The gum machine: the dime, the handle and the bending down, all one movement; seen past the glass */
#define PLAYS 63
static const float GUM_AT[3] = { -5420.0f, -1290.0f, 1130.0f }, GUM_EYE[3] = { -5700.0f, -1580.0f, 80.0f };
/* The game follows a toy for a moment: they come out from the wall, there is no place behind them */
#define SMALL 1000.0f
/* The marionette before her: both from the side, the oil between them */
#define STRINGS 37
static const float SIDE_EYE[3] = { -2300.0f, -1350.0f, 2050.0f };
/* The drum at the open chest: her face, then the toys on their way into it, one after the other; her face again for each
   that is in */
#define DRUM_BODY 1
#define DRUMS 87
static const float CHEST[3] = { -5000.0f, -450.0f, -1600.0f }, DRUM_AT[3] = { -4750.0f, -1130.0f, -446.0f }, DRUM_EYE[3] = { -4350.0f, -1500.0f, -1450.0f }, TOYS_EYE[3] = { -4150.0f, -1250.0f, -3800.0f };

/* Where a figure is, in all rooms' space; false: there is none */
static bool figure_at(int body, const roomDataStruct &r, float *x, float *z)
{
    for (const tObject &o : ListObjets) if (o.indexInWorld != -1 && o.bodyNum == body) { *x = (float)(o.worldX + o.stepX + r.worldX * 10); *z = (float)(o.worldZ + o.stepZ - r.worldZ * 10); return true; }
    return false;
}

/* The three that dance: how many are left, and where the first of them is */
static int dancers(const roomDataStruct &r, float *x, float *z)
{
    static const int8_t BODIES[] = { 0, 2, 3 };
    float least = 1e9f;
    int n = 0;

    for (const int b : BODIES) {
        float at[2];
        if (!figure_at(b, r, &at[0], &at[1])) continue;
        const float far = hypotf(at[0] - CHEST[0], at[1] - CHEST[2]);
        n++;
        if (far < least) { least = far; *x = at[0]; *z = at[1]; }
    }
    return n;
}

static bool before_jack(const float *head)
{
    static bool on;

    if (currentRoom != 0 || hypotf(head[0] - JACK_HEAD[0], head[2] - JACK_HEAD[2]) > (on ? 950.0f : 750.0f)) return on = false;
    on = false;
    for (const tObject &x : ListObjets) on |= x.indexInWorld != -1 && x.bodyNum == JACK_BODY;
    return on;
}

bool jackfly_follows(void) { return jackfly_follow && jackfly_data() && (currentRoom == 0 || currentRoom == 2) && currentCameraTargetActor >= 0 && jackroom_camera() >= 0; }

static unsigned follow(const fly_data *d, unsigned (*frame)(void), unsigned ticks, int from)
{
    if (!jackfly_follows()) { behind.on = false; return 0; }
    const tObject &o = ListObjets[(size_t)currentCameraTargetActor];
    const roomDataStruct &r = roomDataTable[(size_t)currentRoom];
    const float a = (float)o.beta * 0.0061359232f, head[3] = { (float)(o.worldX + o.stepX + r.worldX * 10), (float)(o.worldY + o.stepY - r.worldY * 10) - 1300.0f, (float)(o.worldZ + o.stepZ - r.worldZ * 10) };
    const float ahead[2] = { sinf(a), -cosf(a) };
    float eye[3] = { head[0] - ahead[0] * 2100.0f, head[1] - 800.0f, head[2] - ahead[1] * 2100.0f }, to[3] = { head[0] + ahead[0] * 900.0f, head[1] + 300.0f, head[2] + ahead[1] * 900.0f };
    const int16_t *shop = d->rooms[0], *store = d->rooms[2], *here = d->rooms[currentRoom];
    const float door = hypotf(head[0] - (float)DOOR[0][0], head[2] - (float)DOOR[0][2]);
    const bool through = door < 2600.0f && fabsf(head[2] - (float)DOOR[0][2]) < 700.0f;         /* it may stay behind in the other room */
    const int16_t in[4] = { through ? store[0] : here[0], through ? shop[1] : here[1], here[2], here[3] };

    eye[0] = std::clamp(eye[0], (float)in[0] + 150.0f, (float)in[1] - 150.0f);
    eye[2] = std::clamp(eye[2], (float)in[2] + 150.0f, (float)in[3] - 150.0f);
    const float free = std::max(0.5f, way(d, head, eye));
    for (int k = 0; k < 3; k++) eye[k] = head[k] + (eye[k] - head[k]) * free;
    static enum { BEHIND, HIS, HERS, GUM, TOY, SIDE, DRUM, DANCE } last_shot;
    static unsigned given;
    const bool talk = before_jack(head), gives = talk && (o.ANIM == GIVES || o.bodyNum == MIRROR_BODY), gum = currentRoom == 0 && o.ANIM == PLAYS && hypotf(head[0] - GUM_AT[0], head[2] - GUM_AT[2]) < 800.0f;
    const float tall = (float)(o.worldY + o.stepY - o.zv.ZVY1);
    static float stood[3];
    static unsigned still, left;
    static int toys;
    float px = 0.0f, pz = 0.0f, tx = CHEST[0], tz = CHEST[2];
    const bool moved = fabsf(head[0] - stood[0]) + fabsf(head[2] - stood[1]) + fabsf((float)o.beta - stood[2]) > 1.0f;
    still = moved ? 0 : still + ticks;
    stood[0] = head[0]; stood[1] = head[2]; stood[2] = (float)o.beta;
    const bool stands = currentRoom == 0 && still >= 12;        /* who walks wants to see where to */
    const bool strings = stands && tall >= SMALL && figure_at(STRINGS, r, &px, &pz) && hypotf(px - head[0], pz - head[2]) < 1900.0f;
    const bool drums = stands && o.bodyNum == DRUM_BODY && o.ANIM == DRUMS && hypotf(head[0] - CHEST[0], head[2] - CHEST[2]) < 1700.0f;
    const int now_toys = drums ? dancers(r, &tx, &tz) : 0;
    left = !drums || now_toys < toys ? 0 : left + ticks;        /* since the last one went in */
    toys = now_toys;
    const auto shot = tall < SMALL ? TOY : drums ? (left < 130 || !toys ? DRUM : DANCE) : strings ? SIDE : gum ? GUM : !talk ? BEHIND : gives && given < HER_TICKS ? HERS : HIS;
    const bool cut = shot != last_shot && (shot >= HERS || last_shot >= HERS);
    given = gives ? given + ticks : 0;
    if (shot == TOY) {                          /* before it, a little to the side */
        const float side[2] = { ahead[0] * 0.87f - ahead[1] * 0.5f, ahead[1] * 0.87f + ahead[0] * 0.5f }, foot = head[1] + 1300.0f;
        const float at[3] = { head[0] + side[0] * 1500.0f, foot - tall - 450.0f, head[2] + side[1] * 1500.0f }, it[3] = { head[0], foot - tall * 0.6f, head[2] };
        for (int k = 0; k < 3; k++) { eye[k] = at[k]; to[k] = it[k]; }
    } else if (shot == SIDE) {
        const float it[3] = { (head[0] + px) * 0.5f, -760.0f, (head[2] + pz) * 0.5f };
        for (int k = 0; k < 3; k++) { eye[k] = SIDE_EYE[k]; to[k] = it[k]; }
        eye[2] = it[2];
    } else if (shot == DRUM || shot == DANCE) {
        const float it[3] = { CHEST[0] + (tx - CHEST[0]) * 0.55f, CHEST[1], CHEST[2] + (tz - CHEST[2]) * 0.55f };
        for (int k = 0; k < 3; k++) { eye[k] = shot == DRUM ? DRUM_EYE[k] : TOYS_EYE[k]; to[k] = shot == DRUM ? DRUM_AT[k] : it[k]; }
    } else if (shot != BEHIND) for (int k = 0; k < 3; k++) { eye[k] = shot == GUM ? GUM_EYE[k] : shot == HERS ? HER_EYE[k] : JACK_EYE[k]; to[k] = shot == GUM ? GUM_AT[k] : shot == HERS ? HER_HEAD[k] : JACK_HEAD[k]; }
    last_shot = shot;
    const float soon = behind.on && !cut ? 1.0f - expf(-(float)ticks / 18.0f) : 1.0f, look_soon = behind.on && !cut ? 1.0f - expf(-(float)ticks / 10.0f) : 1.0f;
    for (int k = 0; k < 3; k++) { behind.at[k] += (eye[k] - behind.at[k]) * soon; behind.to[k] += (to[k] - behind.to[k]) * look_soon; }
    if (!behind.on) {
        behind.gone = 1.0f;
        if (from >= 0 && from != (int)WINDOW) {
            const fly_camera &c = d->cameras[from];
            const int p[3] = { c.at[0], c.at[1], c.at[2] }, q[3] = { c.angle[0], c.angle[1], c.angle[2] }, g[3] = { c.focal[0], c.focal[1], c.focal[2] };

            look(p, q, g);
            for (int k = 0; k < 3; k++) { behind.from_at[k] = ::eye.at[k]; behind.from_to[k] = ::eye.m[2][k]; }
            behind.from = from;
            behind.gone = 0.0f;
        }
    }
    behind.on = true;
    behind.rooms = door < 3000.0f ? 3 : currentRoom == 0 ? 1 : 2;
    float now[3], f[3], l = 0.0f;               /* the eye, and where it looks, on the way there, too */
    for (int k = 0; k < 3; k++) { now[k] = behind.at[k]; f[k] = behind.to[k] - behind.at[k]; l += f[k] * f[k]; }
    l = std::max(1.0f, sqrtf(l));
    if (behind.gone < 1.0f) {
        behind.gone = std::min(1.0f, behind.gone + (float)ticks / 55.0f);
        const float u = behind.gone, s = u * u * (3.0f - 2.0f * u);
        const int out = d->cameras[behind.from].at[0] > 5000;           /* from the street: by its door */

        for (int k = 0; k < 3; k++) {
            const float p = behind.from_at[k], q = behind.at[k], w = out ? 2.0f * (float)DOOR[1][k] - (p + q) * 0.5f : (p + q) * 0.5f;
            now[k] = (1.0f - s) * (1.0f - s) * p + 2.0f * s * (1.0f - s) * w + s * s * q;
            f[k] = behind.from_to[k] + (f[k] / l - behind.from_to[k]) * s;
        }
        l = std::max(0.01f, sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]));
        if (out && u < 0.45f) behind.rooms = 0; /* what one sees of it through the windows is too much */
    }

    const int at[3] = { (int)now[0], (int)now[1], (int)now[2] }, focal[3] = { 50, 230, 192 };
    const int angle[3] = { (int)lrintf(asinf(f[1] / l) * 162.97466f) & 1023, (int)lrintf(atan2f(f[0], f[2]) * 162.97466f) & 1023, 0 };
    look(at, angle, focal);
    view(at, angle, focal);
    jack_new();
    walls(d);
    for (const tObject &x : ListObjets) {       /* all there are: the game's list is that of its own camera */
        if (x.indexInWorld == -1 || x.bodyNum == -1 || x.objectType & (AF_SPECIAL | AF_OBJ_2D)) continue;
        const float middle[3] = { (float)(x.worldX + x.stepX + r.worldX * 10), (float)(x.worldY + x.stepY - r.worldY * 10) - 400.0f, (float)(x.worldZ + x.stepZ - r.worldZ * 10) };
        const seen_t v = turn(middle);
        const float wide = x.bodyNum == TRAIN ? 2000.0f : 1200.0f;      /* no figure reaches farther */
        if (v.z < -wide || fabsf(v.x) * ::eye.focal[1] > (std::max(v.z, 0.0f) + wide) * 160.0f + wide * ::eye.focal[1]) continue;
        figure(d, x, at, angle, focal);
    }
    const unsigned t = frame();
    const fly_camera &c = d->cameras[roomDataTable[(size_t)currentRoom].cameraIdxTable[(size_t)NumCamera]];
    int p[3], q[3], g[3];
    for (int k = 0; k < 3; k++) { p[k] = c.at[k]; q[k] = c.angle[k]; g[k] = c.focal[k]; }
    view(p, q, g);                              /* the game's own again */
    return t;
}

unsigned jackfly(unsigned (*frame)(void), unsigned ticks_before)
{
    static int last = -1, rest;
    const fly_data *d = jackfly_data();
    const int from = last, to = jackroom_camera();

    last = to;
    if (rest > 0) rest -= (int)ticks_before;
    if (jackfly_follow && d && to >= 0) { if (const unsigned t = follow(d, frame, ticks_before, from)) return t; }
    else behind.on = false;
    if (!d || from < 0 || to < 0 || from == to || rest > 0 || currentRoom < 0) return 0;
    const fly_camera &a = d->cameras[from], &b = d->cameras[to];
    if (!place(a) && !place(b)) return 0;   /* in the store room the two look at each other: nothing to see on the way */
    const int door = place(a) == place(b) ? -1 : !place(a) || !place(b) ? 0 : 1;
    const float ticks = 30.0f + 0.05f * (float)abs(turned(a.angle[1], b.angle[1]));
    int at[3], angle[3], focal[3];

    fly = { true, 0.0f, from, to };
    for (float t = 1.0f; t < ticks;) {          /* (a slow frame only makes it coarser) */
        const float u = t / ticks, s = u * u * (3.0f - 2.0f * u);

        fly.t = u;
        for (int k = 0; k < 3; k++) {
            const float p = a.at[k], q = b.at[k];

            at[k] = (int)(door < 0 ? p + (q - p) * s : (1.0f - s) * (1.0f - s) * p + 2.0f * s * (1.0f - s) * (2.0f * (float)DOOR[door][k] - (p + q) * 0.5f) + s * s * q);
            angle[k] = (a.angle[k] + (int)lrintf((float)turned(a.angle[k], b.angle[k]) * s)) & 1023;
            focal[k] = (int)((float)a.focal[k] + (float)(b.focal[k] - a.focal[k]) * s);
        }
        look(at, angle, focal);
        view(at, angle, focal);
        jack_new();
        walls(d);
        figures(d, at, angle, focal);
        t += (float)frame();
    }
    fly.on = false;
    for (int k = 0; k < 3; k++) { at[k] = b.at[k]; angle[k] = b.angle[k]; focal[k] = b.focal[k]; }
    view(at, angle, focal);                     /* the game's own again */
    rest = PAUSE;
    return 1;
}
