/* See jacklines.h. GPL-2.0-or-later, as FITD. */
#include "common.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "jackfly.h"
#include "jackroom.h"
#include "jackseen.h"
#include "jacklines.h"
#include "jacktrace.h"

#define SHADES 3                /* two faces of one colour differ from this many of its 16 shades on */
#define DETAIL 40.0f            /* pixels: a smaller figure has only its outline */
#define CHAIN 600               /* pieces in one line */
#define HALVES 1600             /* the edges of a body's faces, each of its two faces for itself */
#define BRIDGE (JACK_FINE + 1)  /* points of the buffer: a shorter gap in a line is none, a shorter line neither */

int doomlines_wide;
uint8_t doomlines_light = 16;

/* ---- What goes out ---- */

static doomlines_shape_t *out;
static int n_out, max_out;

/* As wide as the round screen, its corners cut off; on a scope from edge to edge */
static float sx(float x) { return (x - 160.0f) / 160.0f * 1.3f; }
static float sy(float y) { return (100.0f - y) / 100.0f * 0.975f; }

#ifdef DOOMLINES_DIRECT
extern "C" void picture_put(int kind, int mask, int part, float a, float b, float c, float d);
#endif
extern "C" void doomlines_put(int kind, int mask, int part, float a, float b, float c, float d)
{
#ifdef DOOMLINES_DIRECT                 /* the Pico's: straight into the clock's display list (firmware/jack/src/picture.c) */
    if (n_out < max_out) { n_out++; picture_put(kind, mask, part, a, b, c, d); }
#else
    if (n_out < max_out) out[n_out++] = { (uint8_t)kind, (uint8_t)mask, (uint8_t)part, doomlines_light, { a, b, c, d } };
#endif
}

static void line(float x1, float y1, float x2, float y2, int part) { doomlines_put(DOOMLINES_LINE, 0xff, part, sx(x1), sy(y1), sx(x2), sy(y2)); }

/* The part of a line on the game's screen: from *a to *b of it. false: none */
static bool on_screen(float x1, float y1, float x2, float y2, float *a, float *b)
{
    const float p[4] = { x1 - x2, x2 - x1, y1 - y2, y2 - y1 }, q[4] = { x1, 319.9f - x1, y1, 199.9f - y1 };

    *a = 0.0f;
    *b = 1.0f;
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0.0f) { if (q[i] < 0.0f) return false; continue; }
        const float t = q[i] / p[i];
        if (p[i] < 0.0f) *a = std::max(*a, t); else *b = std::min(*b, t);
    }
    return *a < *b;
}

/* The pieces of a line at which seen says yes to the points of the buffer */
template <typename S, typename P> static void pieces(float x1, float y1, float x2, float y2, S seen, P piece)
{
    float a, b;

    if (!on_screen(x1, y1, x2, y2, &a, &b)) return;
    const int n = std::max(1, (int)ceilf(JACK_FINE * (b - a) * std::max(fabsf(x2 - x1), fabsf(y2 - y1))));
    int from = -1, last = -1;
    const auto at = [&](int i) { return a + (b - a) * (float)i / (float)n; };
    const auto end = [&]() {
        if (from >= 0 && (last - from >= BRIDGE || last - from >= n - 1)) piece(x1 + (x2 - x1) * at(from), y1 + (y2 - y1) * at(from), x1 + (x2 - x1) * at(last), y1 + (y2 - y1) * at(last));
        from = -1;
    };

    for (int i = 0; i <= n; i++) {
        const int x = std::clamp((int)(JACK_FINE * (x1 + (x2 - x1) * at(i))), 0, JACK_W - 1), y = std::clamp((int)(JACK_FINE * (y1 + (y2 - y1) * at(i))), 0, JACK_H - 1);

        if (!seen(x, y)) { if (from >= 0 && i - last > BRIDGE) end(); continue; }
        if (from < 0) from = i;
        last = i;
    }
    end();
}

/* Whether one of two primitives is seen at a point or beside it */
static bool JACK_HOT near(int x, int y, int one, int two)
{
    const uint16_t *o = &jack_ids[y][x];
    const auto is = [one, two = two ? two : one](int id) { return id == one || id == two; };

    if (is(*o)) return true;                    /* mostly */
    if (x > 0 && y > 0 && x < JACK_W - 1 && y < JACK_H - 1)
        return is(o[-1]) || is(o[1]) || is(o[-JACK_W]) || is(o[JACK_W]) || is(o[-JACK_W - 1]) || is(o[-JACK_W + 1]) || is(o[JACK_W - 1]) || is(o[JACK_W + 1]);
    for (int b = std::max(0, y - 1); b <= std::min(JACK_H - 1, y + 1); b++) for (int a = std::max(0, x - 1); a <= std::min(JACK_W - 1, x + 1); a++) if (is(jack_ids[b][a])) return true;
    return false;
}

/* ---- Figures and things ---- */

/* jacktrace.h. Here, because the Pico has only this file of the two */
void jacktrace_thin(const float (*p)[2], uint8_t *keep, int a, int b, float tol)
{
    const float dx = p[b][0] - p[a][0], dy = p[b][1] - p[a][1], len = hypotf(dx, dy);
    float most = tol;
    int at = -1;

    for (int i = a + 1; i < b; i++) {
        const float ex = p[i][0] - p[a][0], ey = p[i][1] - p[a][1], d = len < 0.01f ? hypotf(ex, ey) : fabsf(ex * dy - ey * dx) / len;
        if (d > most) { most = d; at = i; }
    }
    if (at < 0) return;
    keep[at] = 1;
    jacktrace_thin(p, keep, a, at, tol);
    jacktrace_thin(p, keep, at, b, tol);
}

/* Pieces that meet become polylines again, thinned: a figure's outline is many short edges, each at least an orbit */
static void JACK_HOT chains(std::vector<jack_stroke> &s, int part, float tol, float least)
{
    static float p[CHAIN + 2][2];
    static uint8_t keep[CHAIN + 2];
    const auto close = [](float a, float b, float c, float d) { return fabsf(a - c) < 0.8f && fabsf(b - d) < 0.8f; };

    while (!s.empty()) {
        std::vector<jack_stroke> way = { s.back() };
        s.pop_back();
        for (bool more = true; more && way.size() < CHAIN;) {
            more = false;
            for (size_t i = 0; i < s.size(); i++) {
                jack_stroke q = s[i];
                const jack_stroke turned = { q.x2, q.y2, q.x1, q.y1 };
                const jack_stroke &a = way.front(), &b = way.back();

                if (close(b.x2, b.y2, q.x1, q.y1)) way.push_back(q);
                else if (close(b.x2, b.y2, q.x2, q.y2)) way.push_back(turned);
                else if (close(a.x1, a.y1, q.x2, q.y2)) way.insert(way.begin(), q);
                else if (close(a.x1, a.y1, q.x1, q.y1)) way.insert(way.begin(), turned);
                else continue;
                s[i] = s.back();
                s.pop_back();
                more = true;
                break;
            }
        }
        float all = 0.0f;
        for (const jack_stroke &q : way) all += hypotf(q.x2 - q.x1, q.y2 - q.y1);
        if (all < least) continue;
        int n = 0;
        p[n][0] = way[0].x1; p[n][1] = way[0].y1; keep[n++] = 1;
        for (const jack_stroke &q : way) { p[n][0] = q.x2; p[n][1] = q.y2; keep[n++] = 0; }
        keep[n - 1] = 1;
        if (close(p[0][0], p[0][1], p[n - 1][0], p[n - 1][1]) && n > 3) keep[n / 2] = 1;       /* a ring */
        for (int i = 1, from = 0; i < n; i++) if (keep[i]) { jacktrace_thin(p, keep, from, i, tol); from = i; }
        for (int i = 1, from = 0; i < n; i++) if (keep[i]) {
            if (hypotf(p[i][0] - p[from][0], p[i][1] - p[from][1]) >= 1.0f) line(p[from][0], p[from][1], p[i][0], p[i][1], part);
            from = i;
        }
    }
}

static void ball(int id, const jack_prim &p)
{
    const jack_point &c = jack_points[p.first];
    const float rx = std::max(1.0f, p.size * 1.2f), ry = std::max(0.8f, p.size);
    int mask = 0;

    if (c.x < 0.0f || c.x >= 320.0f || c.y < 0.0f || c.y >= 200.0f) return;
    for (int k = 0; k < 8; k++) {                               /* octant 0 from the leftmost point, clockwise */
        const float a = ((float)k + 0.5f) * 0.78539816f;
        const int x = std::clamp((int)(JACK_FINE * (c.x - rx * cosf(a))), 0, JACK_W - 1), y = std::clamp((int)(JACK_FINE * (c.y - ry * sinf(a))), 0, JACK_H - 1);

        if (near(x, y, id, id)) mask |= 1 << k;
    }
    if (mask) doomlines_put(DOOMLINES_ELLIPSE, mask, DOOMLINES_THINGS, sx(c.x), sy(c.y), sx(160.0f + rx), sy(100.0f - ry));
}

/* An edge as one of its two faces has it: from its corner k to the next. a, b: its ends in 16ths, the same for both.
   corner: face * 256 + k. Three words, so they are sorted quickly */
struct half_t { uint32_t a, b, corner; };
static half_t halves[HALVES];

static uint32_t sixteenths(const jack_point &p)
{
    const auto of = [](float v) { return (uint32_t)(lrintf(std::clamp(v * 16.0f, -32000.0f, 32000.0f)) + 32768); };
    return of(p.x) << 16 | of(p.y);
}

/* Jack of the title: his face is what one has to see of him. He is known by his spring, that many lines of its colour; his
   eyes and his mouth have a colour each, which nothing else of him has */
#define SPRING 9
#define EYE 9
#define MOUTH 5
static bool is_jack(const jack_body &it)
{
    int n = 0;

    for (int i = it.from; i < it.to; i++) n += jack_prims[i].kind == JACK_LINE && jack_prims[i].color >> 4 == SPRING;
    return n > 20;
}

static bool thin_line(const jack_prim &p) { return p.kind == JACK_LINE && (p.color >> 4 != SPRING || p.color == SPRING * 16 + 15); }   /* black ones on his face: not drawn */

/* near(), or one of those is there */
static bool near_thin(int x, int y, int one, int two, const jack_body &it)
{
    if (near(x, y, one, two)) return true;
    for (int b = std::max(0, y - 1); b <= std::min(JACK_H - 1, y + 1); b++) for (int a = std::max(0, x - 1); a <= std::min(JACK_W - 1, x + 1); a++) {
        const int id = jack_ids[b][a] - 1;
        if (id >= it.from && id < it.to && thin_line(jack_prims[id])) return true;
    }
    return false;
}

/* A pupil in the middle of each eye: its faces, those that touch */
static void pupils(const jack_body &it)
{
    float eye[4][3] = {};                       /* area, middle times area */
    int whose[JACK_BODIES], faces[JACK_BODIES], n = 0;

    for (int i = it.from; i < it.to && n < JACK_BODIES; i++) if (jack_prims[i].kind == JACK_POLY && jack_prims[i].color >> 4 == EYE) { whose[n] = n; faces[n++] = i; }
    const auto touch = [](const jack_prim &a, const jack_prim &b) {
        for (int i = 0; i < a.n; i++) for (int k = 0; k < b.n; k++) if (fabsf(jack_points[a.first + i].x - jack_points[b.first + k].x) + fabsf(jack_points[a.first + i].y - jack_points[b.first + k].y) < 0.1f) return true;
        return false;
    };
    for (int i = 0; i < n; i++) for (int k = 0; k < i; k++) if (whose[k] != whose[i] && touch(jack_prims[faces[i]], jack_prims[faces[k]])) { const int from = whose[i], to = whose[k]; for (int j = 0; j < n; j++) if (whose[j] == from) whose[j] = to; }
    for (int e = 0, m = 0; e < n && m < 4; e++) {
        float *at = eye[m], seen = 0.0f;

        for (int i = 0; i < n; i++) if (whose[i] == e) {
            const jack_prim &p = jack_prims[faces[i]];
            const jack_point *q = &jack_points[p.first];

            for (int k = 1; k + 1 < p.n; k++) {
                const float a = 0.5f * ((q[k].x - q[0].x) * (q[k + 1].y - q[0].y) - (q[k + 1].x - q[0].x) * (q[k].y - q[0].y));
                at[0] += a; at[1] += a * (q[0].x + q[k].x + q[k + 1].x) / 3.0f; at[2] += a * (q[0].y + q[k].y + q[k + 1].y) / 3.0f;
            }
        }
        if (at[0] < 10.0f) { at[0] = at[1] = at[2] = 0.0f; continue; }
        const float x = at[1] / at[0], y = at[2] / at[0], round = std::clamp(0.2f * sqrtf(at[0]), 0.8f, 3.0f);
        const int px = (int)(JACK_FINE * x), py = (int)(JACK_FINE * y);
        m++;
        if (px < 0 || py < 0 || px >= JACK_W || py >= JACK_H) continue;
        for (int i = 0; i < n; i++) if (whose[i] == e && near(px, py, faces[i] + 1, faces[i] + 1)) seen = 1.0f;
        if (seen > 0.0f) doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_THINGS, sx(x), sy(y), sx(160.0f + round * 1.2f), sy(100.0f - round));
    }
}

static void JACK_HOT body(const jack_body &it)
{
    std::vector<jack_stroke> outline, inside, face;
    const bool jack = is_jack(it);
    int n = 0;

    if (std::none_of(&jack_prims[it.from], &jack_prims[it.to], [](const jack_prim &p) { return p.seen; })) return;     /* behind something */

    for (int i = it.from; i < it.to; i++) {
        const jack_prim &p = jack_prims[i];
        const jack_point *q = &jack_points[p.first];

        if (jack && (p.kind == JACK_BALL || thin_line(p))) continue;
        if (p.kind != JACK_POLY && !p.seen) continue;
        if (p.kind == JACK_BALL) { ball(i + 1, p); continue; }
        if (p.kind == JACK_LINE) {
            pieces(q[0].x, q[0].y, q[1].x, q[1].y, [&](int x, int y) { return near(x, y, i + 1, i + 1); }, [&](float a, float b, float c, float d) { inside.push_back({ a, b, c, d }); });
            continue;
        }
        uint32_t to = 0;
        for (int k = 0; k < p.n && n < HALVES; k++) {
            const jack_point &a = q[k], &b = q[(k + 1) % p.n];
            const uint32_t from = k ? to : sixteenths(a);

            to = sixteenths(b);
            halves[n++] = { std::min(from, to), std::max(from, to), (uint32_t)(i + 1) << 8 | (uint32_t)k };
        }
    }
    std::sort(halves, halves + n, [](const half_t &a, const half_t &b) { return a.a != b.a ? a.a < b.a : a.b != b.b ? a.b < b.b : a.corner < b.corner; });
    for (int i = 0, end; i < n; i = end) {      /* two faces of the body that look this way; one of them missing: its outline */
        const half_t &h = halves[i];
        const int one = (int)(h.corner >> 8), corner = (int)(h.corner & 255);
        int two = 0;

        for (end = i + 1; end < n && halves[end].a == h.a && halves[end].b == h.b; end++) if ((int)(halves[end].corner >> 8) != one) two = (int)(halves[end].corner >> 8);
        if (!jack_prims[one - 1].seen && !(two && jack_prims[two - 1].seen) && !jack) continue;
        const jack_prim &a = jack_prims[one - 1];
        const jack_point &p = jack_points[a.first + corner], &q = jack_points[a.first + (corner + 1) % a.n];

        if (two) {
            const jack_prim &b = jack_prims[two - 1];

            if (jack) {
                const int c = a.color >> 4, e = b.color >> 4;
                if (c != e && (c == EYE || e == EYE || c == MOUTH || e == MOUTH)) pieces(p.x, p.y, q.x, q.y, [&](int x, int y) { return near_thin(x, y, one, two, it); }, [&](float a, float b, float c, float d) { face.push_back({ a, b, c, d }); });
                continue;
            }
            if (it.bottom - it.top < DETAIL) continue;
            if ((a.color >> 4) == (b.color >> 4) && abs((a.color & 15) - (b.color & 15)) < SHADES) continue;
        }
        pieces(p.x, p.y, q.x, q.y, [&](int x, int y) { return jack ? near_thin(x, y, one, two, it) : near(x, y, one, two); }, [&](float a, float b, float c, float d) { (two ? inside : outline).push_back({ a, b, c, d }); });
    }
    /* A stroke is an orbit at least, however short: a small figure has to do with few */
    const float tall = it.bottom - it.top, tol = std::clamp(1.6f - tall * 0.012f, 0.6f, 1.6f);
    doomlines_light = (uint8_t)std::clamp(8.0f + tall * 0.1f, 8.0f, 16.0f);
    chains(outline, DOOMLINES_THINGS, tol, std::min(4.0f, 0.25f * tall));
    if (jack) {
        doomlines_light = 16;
        chains(face, DOOMLINES_THINGS, 0.5f, 2.0f);
        pupils(it);
    }
    doomlines_light = 10;
    chains(inside, DOOMLINES_THINGS, tol + 0.3f, 6.0f);
    doomlines_light = 16;
}

/* ---- The room ---- */

/* Its lines are chosen without the figures: they stay when one walks past, and end at it */
static void room(void)
{
    const jack_mark *m;
    const int n = jackroom(&m);
    const auto free = [](int x, int y) { return !jack_ids[y][x]; };

    for (const jack_mark *end = m + n; m < end; m++) {
        if (!m->round) { pieces(m->a, m->b, m->c, m->d, free, [](float a, float b, float x, float y) { line(a, b, x, y, DOOMLINES_DIM); }); continue; }
        int mask = 0;
        for (int k = 0; k < 8; k++) {
            const float a = ((float)k + 0.5f) * 0.78539816f;
            const int x = (int)(JACK_FINE * (m->a - m->c * cosf(a))), y = (int)(JACK_FINE * (m->b - m->d * sinf(a)));
            if (x >= 0 && y >= 0 && x < JACK_W && y < JACK_H && free(x, y)) mask |= 1 << k;
        }
        if (mask) doomlines_put(DOOMLINES_ELLIPSE, mask, DOOMLINES_DIM, sx(m->a), sy(m->b), sx(160.0f + m->c), sy(100.0f - m->d));
    }
}

/* ---- Texts ---- */

#ifdef JACK_LEAN                        /* firmware/jack: theirs are cut out */
#define engine_PrintFont(...)
#define engine_SelectedMessage(...)
#define engine_SimpleMessage(...)
#else
/* The engine's three (font.cpp is built with other names for them), so a text is known as such */
void engine_PrintFont(int x, int y, char *surface, u8 *s);
void engine_SelectedMessage(int x, int y, int index, int color1, int color2);
void engine_SimpleMessage(int x, int y, int index, int color);
#endif

struct text_t { int x, y, w; bool chosen; std::string s; };
static std::vector<text_t> texts;

static void note(int x, int y, const u8 *s, bool chosen)
{
    const int w = ExtGetSizeFont((u8 *)s);

#ifndef JACK_LEAN
    if (std::all_of(uiLayer.begin(), uiLayer.end(), [](u8 c) { return !c; })) texts.clear();   /* a new page */
#endif
    if (!*s) return;
    texts.erase(std::remove_if(texts.begin(), texts.end(), [&](const text_t &t) { return abs(t.y - y) < 6 && t.x < x + w && x < t.x + t.w; }), texts.end());
    texts.push_back({ x, y, w, chosen, (const char *)s });
}

void PrintFont(int x, int y, char *surface, u8 *s) { note(x, y, s, false); engine_PrintFont(x, y, surface, s); }

static void message(int x, int y, int index, bool chosen)
{
    const textEntryStruct *t = getTextFromIdx(index);

    if (t) note(x - t->width / 2, y, t->textPtr, chosen);
}

void SelectedMessage(int x, int y, int index, int c1, int c2) { message(x, y, index, true); engine_SelectedMessage(x, y, index, c1, c2); }
void SimpleMessage(int x, int y, int index, int color) { message(x, y, index, false); engine_SimpleMessage(x, y, index, color); }

/* The accents of DOS (code page 437), which the clock's font lacks here */
static std::string plain(const std::string &s)
{
    static const char map[] = "CueaaaaceeeiiiAAEaAooouuyOUcLYPfaiounN";
    std::string o = s;

    for (char &c : o) {
        const int k = (u8)c;
        if (k >= 0x80 && k < 0x80 + (int)sizeof map - 1) c = map[k - 0x80];
        else if (k == 0xe1) c = 's';
    }
    return o;
}

#ifdef JACK_LEAN
void jacklines_option(int x, int y, const char *s, bool chosen) { note(x - ExtGetSizeFont((u8 *)s) / 2, y, (const u8 *)s, chosen); }
#endif
void jacklines_wipe(int x1, int y1, int x2, int y2)
{
    texts.erase(std::remove_if(texts.begin(), texts.end(), [=](const text_t &t) { return t.x >= x1 - 2 && t.x + t.w <= x2 + 4 && t.y >= y1 - 2 && t.y + 12 <= y2 + 4; }), texts.end());
}
#ifndef JACK_LEAN
/* A window drawn anew: what stood in it is gone, also where the new texts lie over it */
void engine_AffBigCadre(int x, int y, int width, int height);
void AffBigCadre(int x, int y, int width, int height)
{
    jacklines_wipe(x - width / 2, y - height / 2, x + width / 2, y + height / 2);
    engine_AffBigCadre(x, y, width, height);
}
#endif

static void draw_texts(void)
{
#ifndef JACK_LEAN
    /* What the engine has wiped off its layer is gone */
    texts.erase(std::remove_if(texts.begin(), texts.end(), [](const text_t &t) {
        for (int y = std::max(0, t.y); y < std::min(200, t.y + 14); y++) for (int x = std::max(0, t.x); x < std::min(320, t.x + t.w); x++) if (uiLayer[(size_t)(y * 320 + x)]) return false;
        return true;
    }), texts.end());
#endif
    /* A book prints word by word: those of a line together again */
    std::vector<text_t> lines = texts;
    std::sort(lines.begin(), lines.end(), [](const text_t &a, const text_t &b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    for (size_t i = 0; i + 1 < lines.size();) {
        text_t &t = lines[i];
        const text_t &n = lines[i + 1];

        if (t.y != n.y || t.chosen != n.chosen || n.x - t.x - t.w > 16) { i++; continue; }
        t.s += " " + n.s;
        t.w = n.x + n.w - t.x;
        lines.erase(lines.begin() + (long)i + 1);
    }
    for (const text_t &t : lines) {
        const std::string c = plain(t.s);
        const float wide = sx(160.0f + (float)t.w), one = doomlines_text_width(c.c_str(), 1.0f), h = std::min(0.080f, wide / std::max(0.01f, one)), w = one * h;
        const float x = sx((float)t.x + (float)t.w * 0.5f) - w * 0.5f, y = sy((float)t.y + 12.0f);

        doomlines_light = t.chosen ? 16 : 11;
        doomlines_text(c.c_str(), x, y, h, DOOMLINES_OWN);
        if (t.chosen) doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, x, y - 0.03f, x + w, y - 0.03f);
    }
    doomlines_light = 16;
}

/* ---- The whole ---- */

int jacklines_shapes(doomlines_shape_t *o, int max)
{
    out = o;
    max_out = max;
    n_out = 0;
    jack_see();
    draw_texts();
    for (int i = 0; i < jack_n_bodies; i++) body(jack_bodies[i]);
    if (jackfly_room()) return n_out;
    if (jack_n_prims || texts.size() <= 2) room();              /* else a page to read: its paper says nothing */
    return n_out;
}
