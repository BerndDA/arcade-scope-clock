/*
 * What jackfly.cpp needs, from the game's own files: the drawings of its eight cameras (jackart.cpp) put into space, onto
 * the boxes against which its figures bump, and those boxes' edges. On the Mac only: for the Pico it is in the flash
 * (firmware/jack/tools/pack.cpp). GPL-2.0-or-later, as FITD.
 */
#include "common.h"

#include <math.h>

#include <algorithm>
#include <array>

#include "jackfly.h"
#include "jackroom.h"

extern const s16 cosTable[];

typedef std::array<float, 3> vec;
#define FAR 20000.0f            /* what no box is behind: the sky */
#define GROUND 0.0f             /* the floor and the shop's ceiling are no boxes */
#define CEILING (-3000.0f)

/* The rooms: 0 the shop, 1 the street, 2 the store room */
static const int16_t ROOMS[4][4] = { { -8500, -1700, -5300, 5100 }, {}, { -10900, -8700, -5300, 1200 }, {} };
static std::vector<fly_box> boxes, panes;       /* panes: the shop windows, seen through */

/* The gum machine on the counter: the game has one low box for it, we its stand and its glass; what else is on it is drawn
   by hand (gum()), the cameras' drawings of it only fit their own places */
static const int16_t GUM[3] = { -5650, -900, 1150 };            /* the middle of its foot */
#define GUM_STAND 130                           /* half as wide */
#define GUM_GLASS 180
#define GUM_NECK (-1190)                        /* y: the glass from here */
#define GUM_LID (-1555)
#define GUM_TOP (-1665)
static int gum_box = -1;                        /* the stand; the glass and the lid are the next */

static bool of_gum(const fly_stroke &s)
{
    const auto at = [&](const int16_t *p) { return abs(p[0] - GUM[0]) <= 260 && abs(p[2] - GUM[2]) <= 260 && p[1] < GUM[1] - 40 && p[1] > GUM_TOP - 60; };
    return s.kind == FLY_ROUND ? at(s.a) : at(s.a) && at(s.b);
}

static void rooms(void)
{
    boxes.clear();
    panes.clear();
    for (size_t r = 0; r < roomDataTable.size() && r < 3; r++) {
        const roomDataStruct &room = roomDataTable[r];
        const int at[3] = { (int)room.worldX * 10, -(int)room.worldY * 10, -(int)room.worldZ * 10 };

        for (size_t i = 0; i < room.hardColTable.size(); i++) {
            const hardColStruct &h = room.hardColTable[i];
            fly_box b = { { (int16_t)(h.zv.ZVX1 + at[0]), (int16_t)(h.zv.ZVY1 + at[1]), (int16_t)(h.zv.ZVZ1 + at[2]) }, { (int16_t)(h.zv.ZVX2 + at[0]), (int16_t)(h.zv.ZVY2 + at[1]), (int16_t)(h.zv.ZVZ2 + at[2]) }, (uint8_t)r, 0 };
            const int16_t *in = ROOMS[r];

            if (r == 0 && b.a[0] <= GUM[0] && b.b[0] >= GUM[0] && b.a[2] <= GUM[2] && b.b[2] >= GUM[2] && b.b[1] < GUM[1]) {
                const auto part = [&](int half, int from, int to) { boxes.push_back({ { (int16_t)(GUM[0] - half), (int16_t)to, (int16_t)(GUM[2] - half) }, { (int16_t)(GUM[0] + half), (int16_t)from, (int16_t)(GUM[2] + half) }, 0, 0 }); };
                gum_box = (int)boxes.size();
                part(GUM_STAND, GUM[1], GUM_NECK);
                part(GUM_GLASS, GUM_NECK, GUM_LID);
                part(GUM_GLASS + 20, GUM_LID, GUM_TOP);
                continue;
            }
            if (h.type == 9 || (r != 1 && b.b[1] - b.a[1] > 9000)) continue;             /* a zone; a house beside */
            if (b.a[1] == -2800 && b.b[1] == -500 && (r == 1 || (i >= 8 && b.b[0] - b.a[0] == 100))) { panes.push_back(b); continue; }
            if (r == 1) b.away = b.b[0] <= -1300 ? 16 : 0;
            else if (h.type != 3) b.away = (uint8_t)((b.b[0] <= in[0] + 100 ? 1 : 0) | (b.a[0] >= in[1] - 1 ? 2 : 0) | (b.b[2] <= in[2] + 100 ? 4 : 0) | (b.a[2] >= in[3] - 100 ? 8 : 0));
            boxes.push_back(b);
        }
    }
    if (boxes.size() > 255) { fprintf(stderr, "jackfly: %zu boxes\n", boxes.size()); exit(1); }
}

/* ---- A drawing into space ---- */

struct view_t { vec at; float m[3][3], f[3]; };
static view_t view(const fly_camera &c)
{
    const auto co = [&](int i) { return (float)cosTable[c.angle[i] & 0x3ff] / 32768.0f; };
    const auto si = [&](int i) { return (float)cosTable[(c.angle[i] + 0x100) & 0x3ff] / 32768.0f; };
    view_t v;

    for (int k = 0; k < 3; k++) {
        const float px = k == 0, py = k == 1, pz = k == 2, x = px * si(1) - pz * co(1), z = px * co(1) + pz * si(1), y = py * si(0) - z * co(0);

        v.m[0][k] = x * si(2) - y * co(2);
        v.m[1][k] = x * co(2) + y * si(2);
        v.m[2][k] = py * co(0) + z * si(0);
        v.at[(size_t)k] = c.at[k];
        v.f[k] = c.focal[k];
    }
    return v;
}

struct face { int axis; float at; };            /* axis 3: the sky */
struct look_t { vec o, d; float t; face f; vec at(float s) const { return { o[0] + d[0] * s, o[1] + d[1] * s, o[2] + d[2] * s }; } };

static bool stands(const fly_box &b, const vec &e)       /* as jackfly.cpp's hides() */
{
    const int16_t *r = ROOMS[b.room];
    bool in = true;

    if ((b.away & 1 && e[0] <= r[0]) || (b.away & 2 && e[0] >= r[1]) || (b.away & 4 && e[2] <= r[2]) || (b.away & 8 && e[2] >= r[3]) || (b.away & 16 && e[0] < FLY_FRONT)) return false;
    for (size_t k = 0; k < 3; k++) in &= e[k] > (float)b.a[k] - 80.0f && e[k] < (float)b.b[k] + 80.0f;
    return !in;
}

/* What is first behind a point of the picture */
static look_t ray(const view_t &v, float x, float y, bool glass)
{
    const float q[3] = { (x - 160.0f) / v.f[1], (y - 100.0f) / v.f[2], 1.0f };
    look_t h;

    for (size_t k = 0; k < 3; k++) {
        h.d[k] = v.m[0][k] * q[0] + v.m[1][k] * q[1] + v.m[2][k] * q[2];
        h.o[k] = v.at[k] - v.m[2][k] * v.f[0];
    }
    h.t = FAR;
    h.f = { 3, 0.0f };
    const auto box = [&](const fly_box &b) {
        float t0 = -1e9f, t1 = 1e9f;
        int axis = 0;

        if (!stands(b, v.at)) return;
        for (int k = 0; k < 3; k++) {
            const float o = h.o[(size_t)k], d = h.d[(size_t)k];

            if (fabsf(d) < 1e-9f) { if (o < b.a[k] || o > b.b[k]) return; continue; }
            const float s = ((float)b.a[k] - o) / d, e = ((float)b.b[k] - o) / d;
            if (std::min(s, e) > t0) { t0 = std::min(s, e); axis = k; }
            t1 = std::min(t1, std::max(s, e));
        }
        if (t0 < t1 && t0 > v.f[0] && t0 < h.t) { h.t = t0; h.f = { axis, h.o[(size_t)axis] + h.d[(size_t)axis] * t0 }; }
    };
    const auto flat = [&](float at, float x1, float x2, float z1, float z2) {
        const float t = (at - h.o[1]) / h.d[1];

        if (!(t > v.f[0] && t < h.t)) return;
        const vec p = h.at(t);
        if (p[0] >= x1 && p[0] <= x2 && p[2] >= z1 && p[2] <= z2) { h.t = t; h.f = { 1, at }; }
    };
    for (const fly_box &b : boxes) box(b);
    if (glass) for (const fly_box &b : panes) box(b);
    flat(GROUND, -12000.0f, 12000.0f, -12000.0f, 12000.0f);
    flat(CEILING, ROOMS[0][0], ROOMS[0][1], ROOMS[0][2], ROOMS[0][3]);
    return h;
}

static bool same(const face &a, const face &b) { return a.axis == b.axis && fabsf(a.at - b.at) <= 80.0f; }

static vec onto(const view_t &v, float x, float y, const face &f, bool glass)
{
    const look_t h = ray(v, x, y, glass);

    if (f.axis == 3) return h.at(FAR);
    const float t = (f.at - h.o[(size_t)f.axis]) / h.d[(size_t)f.axis];
    return h.at(t > v.f[0] && t < FAR ? t : h.t);
}

static int16_t whole(float x) { return (int16_t)std::clamp((int)lrintf(x), -32000, 32000); }
static void put(std::vector<fly_stroke> &o, const vec &a, const vec &b, int kind, int box = 0, int side = 0)
{
    fly_stroke s = {};

    for (size_t k = 0; k < 3; k++) { s.a[k] = whole(a[k]); s.b[k] = whole(b[k]); }
    s.kind = (uint8_t)kind;
    s.box = (uint8_t)box;
    s.side = (uint8_t)side;
    o.push_back(s);
}

static void drawing(std::vector<fly_stroke> &o, const jack_mark *m, int n, const view_t &v, float glass_to)
{
    for (const jack_mark *end = m + n; m < end; m++) {
        const bool glass = std::max(m->b, m->round ? m->b : m->d) < glass_to;           /* above it: painted on the window */
        if (m->round) {
            const look_t h = ray(v, m->a, m->b, glass);
            put(o, h.at(h.t), { m->c / v.f[1] * h.t, m->d / v.f[2] * h.t, 0.0f }, FLY_ROUND);
            continue;
        }
        const float dx = m->c - m->a, dy = m->d - m->b;
        const int looks = std::clamp((int)ceilf(hypotf(dx, dy) / 4.0f), 2, 24);
        face f[24];
        int most = 0, which = 0;

        for (int i = 0; i < looks; i++) { const float t = ((float)i + 0.5f) / (float)looks; f[i] = ray(v, m->a + dx * t, m->b + dy * t, glass).f; }
        const auto part = [&](float s, float e, const face &g) { put(o, onto(v, m->a + dx * s, m->b + dy * s, g, glass), onto(v, m->a + dx * e, m->b + dy * e, g, glass), FLY_LINE); };
        for (int i = 0; i < looks; i++) { const int c = (int)std::count_if(f, f + looks, [&](const face &g) { return same(g, f[i]); }); if (c > most) { most = c; which = i; } }
        /* Along an edge it flickers between the faces beside it: onto the one that has most of it */
        if (10 * most >= 7 * looks) { part(0.0f, 1.0f, f[which]); continue; }
        for (int i = 0, j; i < looks; i = j) {
            for (j = i + 1; j < looks && same(f[j], f[i]); j++) {}
            if (j - i >= 2 || looks < 4) part((float)i / (float)looks, (float)j / (float)looks, f[i]);
        }
    }
}

/* ---- The boxes' edges ---- */

static bool filled(const vec &p)
{
    if (p[1] > GROUND) return true;
    for (const fly_box &b : boxes) if (p[0] > b.a[0] && p[0] < b.b[0] && p[1] > b.a[1] && p[1] < b.b[1] && p[2] > b.a[2] && p[2] < b.b[2]) return true;
    return false;
}

/* Of all boxes as one body: where two of them are flush there is none */
static void edges(std::vector<fly_stroke> &o)
{
    const size_t first = o.size();

    for (size_t i = 0; i < boxes.size(); i++) for (int c = 0; c < 12; c++) {
        const fly_box &b = boxes[i];
        const size_t axis = (size_t)(c >> 2), u = (axis + 1) % 3, w = (axis + 2) % 3;
        const float pu = c & 1 ? b.b[u] : b.a[u], pw = c & 2 ? b.b[w] : b.a[w];
        std::vector<float> cuts = { (float)b.a[axis], (float)b.b[axis] };

        if (b.room == 1 && b.a[0] > -1000) continue;                    /* the fountain: its drawing says more */
        for (const fly_box &x : boxes) for (const float t : { (float)x.a[axis], (float)x.b[axis] }) if (t > cuts[0] && t < (float)b.b[axis]) cuts.push_back(t);
        std::sort(cuts.begin(), cuts.end());
        int now = -1;
        float from = 0.0f;
        const auto end = [&](float to) {
            vec p, q;

            p[u] = q[u] = pu; p[w] = q[w] = pw; p[axis] = from; q[axis] = to;
            if (now < 0 || to - from < 100.0f) return;
            for (size_t k = first; k < o.size(); k++) {                 /* another box has it */
                const fly_stroke &s = o[k];
                if ((size_t)(s.side >> 3) == axis && fabsf((float)s.a[u] - pu) < 30.0f && fabsf((float)s.a[w] - pw) < 30.0f && s.a[axis] <= from + 30.0f && s.b[axis] >= to - 30.0f) return;
            }
            put(o, p, q, FLY_EDGE, (int)i, (int)(axis << 3) | now);
        };
        for (size_t k = 0; k + 1 < cuts.size(); k++) {
            int in = 0, n = 0, side = -1;

            if (cuts[k + 1] - cuts[k] < 1.0f) continue;
            for (int d = 0; d < 4; d++) {
                vec p;
                p[axis] = (cuts[k] + cuts[k + 1]) * 0.5f;
                p[u] = pu + (d & 1 ? 25.0f : -25.0f);
                p[w] = pw + (d & 2 ? 25.0f : -25.0f);
                if (filled(p)) { in |= 1 << d; n++; }
            }
            if (n == 1) side = (in & 5 ? 1 : 0) | (in & 3 ? 2 : 0);     /* it looks away from the one that is filled */
            else if (n == 3 || in == 6 || in == 9) side = 4;
            if (side != now) { end(cuts[k]); now = side; from = cuts[k]; }
        }
        end(cuts.back());
    }
}

/* ---- What two drawings have both ---- */

static float away(const vec &p, const fly_stroke &s)
{
    float l = 0.0f, t = 0.0f, d = 0.0f;

    for (size_t k = 0; k < 3; k++) { const float e = (float)(s.b[k] - s.a[k]); l += e * e; t += e * (p[k] - (float)s.a[k]); }
    t = l > 0.0f ? std::clamp(t / l, 0.0f, 1.0f) : 0.0f;
    for (size_t k = 0; k < 3; k++) { const float e = (float)s.a[k] + (float)(s.b[k] - s.a[k]) * t - p[k]; d += e * e; }
    return sqrtf(d);
}

static bool along(const fly_stroke &a, const fly_stroke &b)
{
    float ab = 0.0f, aa = 0.0f, bb = 0.0f;

    for (int k = 0; k < 3; k++) { const float x = (float)(a.b[k] - a.a[k]), y = (float)(b.b[k] - b.a[k]); ab += x * y; aa += x * x; bb += y * y; }
    return ab * ab > 0.94f * aa * bb;
}

static bool in_drawing(const fly_stroke &s, const std::vector<fly_stroke> &all, int from, int to)
{
    int n = 0;

    if (s.kind == FLY_ROUND) {
        for (int i = from; i < to; i++) {
            const fly_stroke &o = all[(size_t)i];
            if (o.kind == FLY_ROUND && hypotf(hypotf((float)(o.a[0] - s.a[0]), (float)(o.a[1] - s.a[1])), (float)(o.a[2] - s.a[2])) < 60.0f + 0.5f * (float)s.b[1]) return true;
        }
        return false;
    }
    for (int k = 0; k < 7; k++) {
        const float t = ((float)k + 0.5f) / 7.0f;
        const vec p = { s.a[0] + (float)(s.b[0] - s.a[0]) * t, s.a[1] + (float)(s.b[1] - s.a[1]) * t, s.a[2] + (float)(s.b[2] - s.a[2]) * t };

        for (int i = from; i < to; i++) if (all[(size_t)i].kind != FLY_ROUND && along(s, all[(size_t)i]) && away(p, all[(size_t)i]) < 120.0f) { n++; break; }
    }
    return n >= 4;
}

/* The gum machine: the gum balls on the sides to be seen, and in front the coin's slot and the flap */
static void gum(std::vector<fly_stroke> &o)
{
    static const int16_t BALLS[][2] = { { -115, 55 }, { -38, 60 }, { 40, 54 }, { 116, 62 }, { -75, 130 }, { 2, 136 }, { 78, 128 }, { -30, 205 } };
    const float x = GUM[0], z = GUM[2], front = x + GUM_STAND + 5.0f;
    const auto front_box = [&](float w, float y1, float y2) {
        put(o, { front, y1, z - w }, { front, y1, z + w }, FLY_LINE, 0, FLY_BRIGHT); put(o, { front, y2, z - w }, { front, y2, z + w }, FLY_LINE, 0, FLY_BRIGHT);
        put(o, { front, y1, z - w }, { front, y2, z - w }, FLY_LINE, 0, FLY_BRIGHT); put(o, { front, y1, z + w }, { front, y2, z + w }, FLY_LINE, 0, FLY_BRIGHT);
    };

    for (const auto &p : BALLS) for (int side = 0; side < 3; side++) {
        const float y = (float)(GUM_NECK - p[1]), out = GUM_GLASS + 5.0f;
        put(o, side == 0 ? vec{ x + out, y, z + p[0] } : vec{ x + p[0], y, side == 1 ? z + out : z - out }, { 33.0f, 33.0f, 0.0f }, FLY_ROUND, 0, side == 0 ? 4 : 4 | 2 << 3);
    }
    for (const float w : { -1.0f, 1.0f }) put(o, { x - GUM_GLASS, GUM_LID, z + w * (GUM_GLASS + 25.0f) }, { x + GUM_GLASS, GUM_LID, z + w * (GUM_GLASS + 25.0f) }, FLY_LINE, 0, FLY_BRIGHT);   /* the lid's lower edge */
    front_box(55.0f, -960.0f, -1040.0f);
    put(o, { front, -1090.0f, z - 30.0f }, { front, -1140.0f, z + 30.0f }, FLY_LINE, 0, FLY_BRIGHT);
}

/* Jack's box, the same way (the game has a thin wall for each of its sides, which hide): its edges, the two borders, stars
   and notes in front and at both ends */
static const int16_t BOX[2][3] = { { -5900, -1400, 2200 }, { -5500, -900, 2600 } };
static bool of_jack(const fly_stroke &s)
{
    const auto at = [&](const int16_t *p) { for (int k = 0; k < 3; k++) if (p[k] < BOX[0][k] - 60 || p[k] > BOX[1][k] + (k == 1 ? -5 : 60)) return false; return true; };
    return at(s.a) && (s.kind == FLY_ROUND || at(s.b));
}

static void jack(std::vector<fly_stroke> &o)
{
    /* Across from the middle, up from the foot */
    static const int16_t FRONT[][4] = {
        { -68, 200, 0, 410 }, { 0, 410, 68, 200 }, { 68, 200, -110, 330 }, { -110, 330, 110, 330 }, { 110, 330, -68, 200 },
        { -120, 90, -120, 230 }, { -120, 230, -60, 180 }, { -120, 90, -175, 85 },
        { 120, 85, 120, 225 }, { 120, 225, 175, 175 }, { 120, 85, 65, 80 } };
    static const int16_t END[][4] = {
        { -95, 215, -40, 375 }, { -40, 375, 15, 215 }, { 15, 215, -125, 315 }, { -125, 315, 45, 315 }, { 45, 315, -95, 215 },
        { 75, 150, 90, 320 }, { 90, 320, 165, 300 }, { 165, 300, 155, 185 }, { 75, 150, 45, 145 }, { 155, 185, 125, 180 },
        { -70, 80, -80, 175 }, { -80, 175, -125, 175 }, { -70, 80, -100, 75 } };
    const float x1 = BOX[0][0], x2 = BOX[1][0], z1 = BOX[0][2], z2 = BOX[1][2], x = (x1 + x2) * 0.5f, z = (z1 + z2) * 0.5f, foot = BOX[1][1], out = 5.0f;
    const auto bright = [&](const vec &a, const vec &b) { put(o, a, b, FLY_LINE, 0, FLY_BRIGHT); };

    for (const float y : { (float)BOX[0][1], (float)BOX[0][1] + 45.0f, foot - 45.0f, foot }) {
        bright({ x2 + out, y, z1 }, { x2 + out, y, z2 });
        for (const float e : { z1 - out, z2 + out }) bright({ x1, y, e }, { x2, y, e });
    }
    bright({ x1, (float)BOX[0][1], z1 }, { x1, (float)BOX[0][1], z2 });
    for (const float u : { x1, x2 }) for (const float w : { z1, z2 }) bright({ u, (float)BOX[0][1], w }, { u, foot, w });
    for (const auto &p : FRONT) put(o, { x2 + out, foot - p[1], z - p[0] }, { x2 + out, foot - p[3], z - p[2] }, FLY_LINE);
    for (const auto &p : END) for (int i = 0; i < 2; i++) {
        const float at = i ? z2 + out : z1 - out, to = i ? 1.0f : -1.0f;
        put(o, { x + to * p[0], foot - p[1], at }, { x + to * p[2], foot - p[3], at }, FLY_LINE);
    }
}

/* The shelves behind the counter: each camera's drawing has its own bits of each board, a dozen lines beside each other.
   Here each once, and on them a few toys in front view, the ones to be seen there in the game */
#define SHELF_X (-8000)                         /* their front */
#define SHELF_FROM (-1900)                      /* z */
#define SHELF_TO 5100
#define COUNTER (-900)                          /* its top */
static bool of_shelf(const fly_stroke &s)
{
    const auto at = [](const int16_t *p) { return (p[0] <= SHELF_X + 60 || (p[0] <= -6620 && p[1] >= COUNTER - 50)) && p[2] >= SHELF_FROM - 60 && p[2] <= SHELF_TO + 100; };
    return at(s.a) && (s.kind == FLY_ROUND || at(s.b));
}
/* On the counter's top only its edges */
static bool of_top(const fly_stroke &s)
{
    const auto at = [](const int16_t *p) { return p[0] >= -6700 && p[0] <= -5350 && p[1] >= COUNTER - 15 && p[1] <= COUNTER + 60 && p[2] >= -2100; };
    return s.kind != FLY_ROUND && at(s.a) && at(s.b);
}

struct toy_t { char what; int16_t z, y; };      /* its middle, the board it stands on */
static void shelves(std::vector<fly_stroke> &o)
{
    static const toy_t TOYS[] = {
        { 'b', -1350, -2500 }, { 'b', -850, -2500 }, { 'c', 700, -2500 }, { 'b', 2100, -2500 }, { 'd', 2850, -2500 }, { 'b', 4250, -2500 },
        { 'o', -1300, -2000 }, { 'x', -500, -2000 }, { 'k', 900, -2000 }, { 'o', 2300, -2000 }, { 'x', 3000, -2000 }, { 'c', 4200, -2000 },
        { 'k', -1200, -1500 }, { 'd', 500, -1500 }, { 'o', 1250, -1500 }, { 'k', 2500, -1500 }, { 'f', 3850, -1500 }, { 'x', 4600, -1500 },
        { 'x', -1000, -1000 }, { 'x', 200, -1000 }, { 'f', 1200, -1000 }, { 'x', 2700, -1000 }, { 'k', 4000, -1000 } };
    const float x = SHELF_X, in = SHELF_X - 60;
    const auto ln = [&](float z1, float y1, float z2, float y2) { put(o, { in, y1, z1 }, { in, y2, z2 }, FLY_LINE); };
    const auto rd = [&](float z, float y, float r) { put(o, { in, y, z }, { r, r, 0.0f }, FLY_ROUND, 0, 4); };

    for (const float y : { -2500.0f, -2000.0f, -1500.0f, -1000.0f, -500.0f }) put(o, { x, y, SHELF_FROM }, { x, y, SHELF_TO }, FLY_LINE);
    put(o, { -8400.0f, 0.0f, SHELF_FROM }, { x, 0.0f, SHELF_FROM }, FLY_LINE);
    for (int i = 0; i <= 4; i++) {              /* the uprights; below drawers, each with a knob */
        const float z = SHELF_FROM + 1750.0f * (float)i;
        put(o, { x, i == 0 || i == 4 ? -2500.0f : -2000.0f, z }, { x, 0.0f, z }, FLY_LINE);
        if (i < 4) put(o, { x + 5.0f, -250.0f, z + 875.0f }, { 45.0f, 45.0f, 0.0f }, FLY_ROUND, 0, 4);
    }
    for (const toy_t &t : TOYS) {
        const float z = t.z, y = t.y;

        switch (t.what) {
        case 'b':                               /* a bear */
            rd(z, y - 130.0f, 125.0f); rd(z, y - 330.0f, 85.0f); rd(z - 75.0f, y - 410.0f, 38.0f); rd(z + 75.0f, y - 410.0f, 38.0f);
            break;
        case 'o':                               /* a ball */
            rd(z, y - 160.0f, 155.0f); ln(z - 110.0f, y - 265.0f, z + 110.0f, y - 55.0f);
            break;
        case 'x':                               /* a box with a lid */
            ln(z - 210.0f, y, z - 210.0f, y - 270.0f); ln(z - 210.0f, y - 270.0f, z + 210.0f, y - 270.0f); ln(z + 210.0f, y - 270.0f, z + 210.0f, y); ln(z - 210.0f, y - 190.0f, z + 210.0f, y - 190.0f);
            break;
        case 'k':                               /* skittles */
            for (const float k : { -170.0f, 0.0f, 170.0f }) { ln(z + k - 60.0f, y, z + k - 20.0f, y - 250.0f); ln(z + k + 60.0f, y, z + k + 20.0f, y - 250.0f); rd(z + k, y - 295.0f, 40.0f); }
            break;
        case 'd':                               /* a drum */
            ln(z - 160.0f, y, z - 160.0f, y - 250.0f); ln(z + 160.0f, y, z + 160.0f, y - 250.0f); ln(z - 160.0f, y - 250.0f, z + 160.0f, y - 250.0f);
            ln(z - 160.0f, y - 250.0f, z - 53.0f, y); ln(z - 53.0f, y, z + 53.0f, y - 250.0f); ln(z + 53.0f, y - 250.0f, z + 160.0f, y);
            break;
        case 'c':                               /* a car */
            rd(z - 150.0f, y - 60.0f, 60.0f); rd(z + 150.0f, y - 60.0f, 60.0f);
            ln(z - 260.0f, y - 70.0f, z - 260.0f, y - 180.0f); ln(z - 260.0f, y - 180.0f, z + 260.0f, y - 180.0f); ln(z + 260.0f, y - 180.0f, z + 260.0f, y - 70.0f); ln(z - 260.0f, y - 70.0f, z + 260.0f, y - 70.0f);
            ln(z - 130.0f, y - 180.0f, z - 80.0f, y - 300.0f); ln(z - 80.0f, y - 300.0f, z + 90.0f, y - 300.0f); ln(z + 90.0f, y - 300.0f, z + 140.0f, y - 180.0f);
            break;
        default:                                /* the green face */
            rd(z, y - 180.0f, 175.0f); rd(z - 65.0f, y - 225.0f, 32.0f); rd(z + 65.0f, y - 225.0f, 32.0f); ln(z - 80.0f, y - 90.0f, z + 80.0f, y - 110.0f);
        }
    }
}

/* A room as one, for a camera of our own: of what several of its drawings (the best first) have the best one's, a floor
   of its own */
static void room(std::vector<uint16_t> &out, const std::vector<fly_stroke> &o, const fly_data &d, int number, std::initializer_list<int> drawings)
{
    const int16_t *in = ROOMS[number];
    const auto floor = [](const fly_stroke &s) { return s.kind != FLY_ROUND && s.a[1] > -60 && s.b[1] > -60; };
    const auto inside = [&](const fly_stroke &s) { return s.a[0] >= in[0] - 300 && s.a[0] <= in[1] + 300 && s.a[2] >= in[2] - 300 && s.a[2] <= in[3] + 300; };
    const size_t first = out.size();
    int have = 0;

    for (const int c : drawings) {
        for (int i = d.from[c]; i < d.from[c + 1]; i++) {
            const fly_stroke s = o[(size_t)i];
            if (!(s.too & have) && !floor(s) && inside(s) && !(number == 0 && (of_gum(s) || of_jack(s) || of_shelf(s) || of_top(s))) && (c != 7 || s.a[0] < -1650)) out.push_back((uint16_t)i);    /* (the window's lettering is for those outside) */
        }
        have |= 1 << c;
    }
    for (int i = d.from[FLY_CAMERAS]; i < d.from[FLY_CAMERAS + 1]; i++) {
        const fly_stroke s = o[(size_t)i];
        const fly_box &b = boxes[s.box];
        bool twice = false;

        for (int k = 1; k <= 2; k++) { const int u = ((s.side >> 3 & 3) + k) % 3; twice |= b.b[u] - b.a[u] <= 100 && s.a[u] == b.b[u]; }   /* a thin board: one line for it */
        if ((!(s.too & have) || (number == 0 && of_top(s)) || (s.box >= gum_box && s.box < gum_box + 3)) && !twice && !(number == 0 && (of_jack(s) || (of_shelf(s) && s.a[0] <= SHELF_X + 60) || (s.a[0] == s.b[0] && s.a[0] < -8600))) && b.room == number && inside(s)) out.push_back((uint16_t)i);
    }
    for (int i = d.from[FLY_CAMERAS + 1]; i < d.from[FLY_CAMERAS + 2]; i++) if (o[(size_t)i].a[0] == in[0]) out.push_back((uint16_t)i);
    fprintf(stderr, "jackfly: room %d: %zu strokes\n", number, out.size() - first);
}

const fly_data *jackfly_make(uint32_t *size)
{
    static std::vector<uint8_t> all;
    static char raw[1 << 18];
    static uint32_t none[320 * 200];
    std::vector<fly_stroke> o;
    std::vector<uint16_t> numbers;
    fly_data d = {};

    rooms();
    d.magic = FLY_MAGIC;
    d.boxes = (uint16_t)boxes.size();
    memcpy(d.rooms, ROOMS, sizeof d.rooms);
    for (int i = 0; i < FLY_CAMERAS; i++) {
        const cameraDataStruct &c = g_currentFloorCameraData[(size_t)i];
        palette_t pal;
        const jack_mark *m;

        d.cameras[i] = { { (int16_t)(c.x * 10), (int16_t)(-c.y * 10), (int16_t)(-c.z * 10) }, { (int16_t)c.alpha, (int16_t)c.beta, (int16_t)c.gamma }, { (int16_t)c.focal1, (int16_t)c.focal2, (int16_t)c.focal3 } };
        if (!LoadPak("CAMERA16", i, raw)) return NULL;
        copyPalette(raw + 64000, pal);
        convertPaletteIfRequired(pal);
        const int n = jackroom_marks((const uint8_t *)raw, pal[0].data(), none, &m);
        d.from[i] = (uint16_t)o.size();
        drawing(o, m, n, view(d.cameras[i]), i == 1 ? 200.0f : i == 7 ? 75.0f : 0.0f);
    }
    d.from[FLY_CAMERAS] = (uint16_t)o.size();
    edges(o);
    d.from[FLY_CAMERAS + 1] = (uint16_t)o.size();
    for (fly_stroke &s : o) for (int c = 0; c < FLY_CAMERAS; c++) if (in_drawing(s, o, d.from[c], d.from[c + 1])) s.too |= (uint8_t)(1 << c);
    for (const int r : { 0, 2 }) for (int z = ROOMS[r][2] + 650; z < ROOMS[r][3]; z += 1300) put(o, { (float)ROOMS[r][0], 0.0f, (float)z }, { (float)ROOMS[r][1], 0.0f, (float)z }, FLY_LINE);
    const size_t own = o.size();
    for (fly_stroke &s : o) if (s.kind == FLY_EDGE && s.box >= gum_box && s.box < gum_box + 3) s.side |= FLY_BRIGHT;
    gum(o);
    jack(o);
    shelves(o);
    d.from[FLY_CAMERAS + 2] = (uint16_t)o.size();
    room(numbers, o, d, 0, { 0, 3, 5, 4, 7 });
    for (size_t i = own; i < o.size(); i++) numbers.push_back((uint16_t)i);
    d.whole[1] = (uint16_t)numbers.size();
    room(numbers, o, d, 2, { 2, 6 });
    d.whole[2] = (uint16_t)numbers.size();
    if (numbers.size() > FLY_WHOLE) { fprintf(stderr, "jackfly: FLY_WHOLE is too small for %zu\n", numbers.size()); exit(1); }
    all.resize(sizeof d + boxes.size() * sizeof(fly_box) + o.size() * sizeof(fly_stroke) + numbers.size() * 2);
    memcpy(all.data(), &d, sizeof d);
    memcpy(all.data() + sizeof d, boxes.data(), boxes.size() * sizeof(fly_box));
    memcpy(all.data() + sizeof d + boxes.size() * sizeof(fly_box), o.data(), o.size() * sizeof(fly_stroke));
    memcpy(all.data() + all.size() - numbers.size() * 2, numbers.data(), numbers.size() * 2);
    if (size) *size = (uint32_t)all.size();
    return (const fly_data *)all.data();
}
