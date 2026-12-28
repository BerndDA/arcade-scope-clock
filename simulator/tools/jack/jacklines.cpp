/* See jacklines.h. GPL-2.0-or-later, as FITD. */
#include "common.h"

#include <math.h>

#include <algorithm>
#include <map>
#include <vector>

#include "jackart.h"
#include "jacklines.h"
#include "jacksys.h"
#include "jacktrace.h"

#define SHADES 3                /* two faces of one colour differ from this many of its 16 shades on */
#define DETAIL 40.0f            /* pixels: a smaller figure has only its outline */
#define BRIDGE 3                /* points of the buffer: a shorter gap in a line is none, a shorter line neither */

int doomlines_wide;
uint8_t doomlines_light = 16;
int jacklines_room = 300;

/* ---- What goes out ---- */

static doomlines_shape_t *out;
static int n_out, max_out, cost;

/* As wide as the round screen, its corners cut off; on a scope from edge to edge */
static float sx(float x) { return (x - 160.0f) / 160.0f * 1.3f; }
static float sy(float y) { return (100.0f - y) / 100.0f * 0.975f; }

extern "C" void doomlines_put(int kind, int mask, int part, float a, float b, float c, float d)
{
    const float len = kind == DOOMLINES_LINE ? hypotf(c - a, d - b) : 5.0f * std::max(c, d);

    cost += (int)std::clamp(len / 0.45f * (part == DOOMLINES_DIM ? 1.0f : 3.0f * (float)doomlines_light / 16.0f) + 0.5f, 1.0f, 16.0f);
    if (n_out < max_out) out[n_out++] = { (uint8_t)kind, (uint8_t)mask, (uint8_t)part, doomlines_light, { a, b, c, d } };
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
static bool near(int x, int y, int one, int two)
{
    for (int b = std::max(0, y - 1); b <= std::min(JACK_H - 1, y + 1); b++) for (int a = std::max(0, x - 1); a <= std::min(JACK_W - 1, x + 1); a++)
        if (jack_ids[b][a] && (jack_ids[b][a] == one || jack_ids[b][a] == two)) return true;
    return false;
}

/* ---- Figures and things ---- */

/* Pieces that meet become polylines again, thinned: a figure's outline is many short edges, each at least an orbit */
static void chains(std::vector<jack_stroke> &s, int part, float tol, float least)
{
    static float p[4096][2];
    static uint8_t keep[4096];
    const auto close = [](float a, float b, float c, float d) { return fabsf(a - c) < 0.8f && fabsf(b - d) < 0.8f; };

    while (!s.empty()) {
        std::vector<jack_stroke> way = { s.back() };
        s.pop_back();
        for (bool more = true; more && way.size() < 4000;) {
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

/* An edge between two of a body's faces that look this way; one of them missing: its outline */
struct edge_t { float x1, y1, x2, y2; int one, two; };

static void body(int from, int to)
{
    std::map<std::array<int, 4>, edge_t> edges;
    std::vector<jack_stroke> outline, inside;
    float top = 200.0f, bottom = 0.0f;

    for (int i = from; i < to; i++) {
        const jack_prim &p = jack_prims[(size_t)i];
        const jack_point *q = &jack_points[p.first];

        for (int k = 0; k < p.n; k++) { top = std::min(top, q[k].y); bottom = std::max(bottom, q[k].y); }
        if (p.kind == JACK_BALL) { ball(i + 1, p); continue; }
        if (p.kind == JACK_LINE) {
            pieces(q[0].x, q[0].y, q[1].x, q[1].y, [&](int x, int y) { return near(x, y, i + 1, i + 1); }, [&](float a, float b, float c, float d) { inside.push_back({ a, b, c, d }); });
            continue;
        }
        if (p.size <= 0.0f) continue;                           /* its back */
        for (int k = 0; k < p.n; k++) {
            const jack_point &a = q[k], &b = q[(k + 1) % p.n];
            std::array<int, 4> key = { (int)lrintf(a.x * 16.0f), (int)lrintf(a.y * 16.0f), (int)lrintf(b.x * 16.0f), (int)lrintf(b.y * 16.0f) };

            if (std::make_pair(key[0], key[1]) > std::make_pair(key[2], key[3])) { std::swap(key[0], key[2]); std::swap(key[1], key[3]); }
            edge_t &e = edges.try_emplace(key, edge_t{ a.x, a.y, b.x, b.y, 0, 0 }).first->second;
            if (!e.one) e.one = i + 1; else if (e.one != i + 1) e.two = i + 1;
        }
    }
    for (const auto &[key, e] : edges) {
        const bool border = !e.two;

        if (!border) {
            const jack_prim &a = jack_prims[(size_t)e.one - 1], &b = jack_prims[(size_t)e.two - 1];

            if (bottom - top < DETAIL) continue;
            if ((a.color >> 4) == (b.color >> 4) && abs((a.color & 15) - (b.color & 15)) < SHADES) continue;
        }
        pieces(e.x1, e.y1, e.x2, e.y2, [&](int x, int y) { return near(x, y, e.one, e.two); }, [&](float a, float b, float c, float d) { (border ? outline : inside).push_back({ a, b, c, d }); });
    }
    /* A stroke is an orbit at least, however short: a small figure has to do with few */
    const float tall = bottom - top, tol = std::clamp(1.6f - tall * 0.012f, 0.6f, 1.6f);
    doomlines_light = (uint8_t)std::clamp(8.0f + tall * 0.1f, 8.0f, 16.0f);
    chains(outline, DOOMLINES_THINGS, tol, std::min(4.0f, 0.25f * tall));
    doomlines_light = 10;
    chains(inside, DOOMLINES_THINGS, tol + 0.3f, 6.0f);
    doomlines_light = 16;
}

/* ---- The room ---- */

/* Traced once for each picture; its lines are chosen without the figures, so they stay when one walks past */
static const std::vector<jack_chain> &room(void)
{
    static std::map<uint64_t, std::vector<jack_chain>> known;
    uint64_t h = 14695981039346656037ull;

    for (int i = 0; i < 320 * 200; i++) h = (h ^ physicalScreen[i] ^ (uint64_t)jack_masks[i] << 8) * 1099511628211ull;
    const auto [it, fresh] = known.try_emplace(h);
    if (fresh) it->second = jacktrace(physicalScreen, currentGamePalette[0].data(), jack_masks);     /* (the engine's palette: the one shown may be fading) */
    return it->second;
}

/* ---- Texts ---- */

/* The engine's three (font.cpp is built with other names for them), so a text is known as such */
void engine_PrintFont(int x, int y, char *surface, u8 *s);
void engine_SelectedMessage(int x, int y, int index, int color1, int color2);
void engine_SimpleMessage(int x, int y, int index, int color);

struct text_t { int x, y, w; bool chosen; std::string s; };
static std::vector<text_t> texts;

static void note(int x, int y, const u8 *s, bool chosen)
{
    const int w = ExtGetSizeFont((u8 *)s);

    if (std::all_of(uiLayer.begin(), uiLayer.end(), [](u8 c) { return !c; })) texts.clear();   /* a new page */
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

static void draw_texts(void)
{
    /* What the engine has wiped off its layer is gone */
    texts.erase(std::remove_if(texts.begin(), texts.end(), [](const text_t &t) {
        for (int y = std::max(0, t.y); y < std::min(200, t.y + 14); y++) for (int x = std::max(0, t.x); x < std::min(320, t.x + t.w); x++) if (uiLayer[(size_t)(y * 320 + x)]) return false;
        return true;
    }), texts.end());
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
    n_out = cost = 0;
    draw_texts();
    for (int i = 0, k = 0; i < (int)jack_prims.size(); i = k) {
        while (k < (int)jack_prims.size() && jack_prims[(size_t)k].body == jack_prims[(size_t)i].body) k++;
        body(i, k);
    }
    if (jack_prims.empty() && texts.size() > 2) return n_out;   /* a page to read: its paper says nothing */
    if (const std::vector<jack_mark> *drawn = jackart(physicalScreen)) {        /* by hand */
        for (const jack_mark &m : *drawn) {
            if (!m.round) {
                pieces(m.a, m.b, m.c, m.d, [](int x, int y) { return !jack_ids[y][x]; }, [](float a, float b, float x, float y) { line(a, b, x, y, DOOMLINES_DIM); });
                continue;
            }
            int mask = 0;
            for (int k = 0; k < 8; k++) {
                const float a = ((float)k + 0.5f) * 0.78539816f;
                const int x = (int)(JACK_FINE * (m.a - m.c * cosf(a))), y = (int)(JACK_FINE * (m.b - m.d * sinf(a)));
                if (x >= 0 && y >= 0 && x < JACK_W && y < JACK_H && !jack_ids[y][x]) mask |= 1 << k;
            }
            if (mask) doomlines_put(DOOMLINES_ELLIPSE, mask, DOOMLINES_DIM, sx(m.a), sy(m.b), sx(160.0f + m.c), sy(100.0f - m.d));
        }
        return n_out;
    }
    /* What the lines cost is counted with the figures away: a line hidden for a moment brings no other */
    float left = (float)jacklines_room;
    for (const jack_chain &c : room()) {
        float want = 0.0f;

        for (const jack_stroke &s : c.s) want += std::max(1.0f, hypotf(sx(s.x2) - sx(s.x1), sy(s.y2) - sy(s.y1)) / 0.45f);
        if (want > left) continue;
        left -= want;
        for (const jack_stroke &s : c.s)
            pieces(s.x1, s.y1, s.x2, s.y2, [](int x, int y) { return !jack_ids[y][x]; }, [](float a, float b, float x, float y) { line(a, b, x, y, DOOMLINES_DIM); });
    }
    return n_out;
}
