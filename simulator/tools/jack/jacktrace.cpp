/* See jacktrace.h. GPL-2.0-or-later. */
#include "jacktrace.h"

#include <math.h>
#include <string.h>

#include <algorithm>

enum { W = 320, H = 200 };
#define STRONG 26.0f            /* an edge starts at this step in light, */
#define WEAK   10.0f            /* and goes on down to this */
#define SHORT  9                /* pixels: shorter ones are the dither's */
#define TOL    1.3f
#define BESIDE 9                /* pixels: what counts as beside a line */
#define SMOOTH 3                /* points to each side */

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

static void smooth(const float *in, float *out)
{
    static const float k[7] = { 0.03f, 0.11f, 0.22f, 0.28f, 0.22f, 0.11f, 0.03f };
    static float t[W * H];

    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float s = 0.0f;
        for (int i = -3; i <= 3; i++) s += k[i + 3] * in[y * W + std::clamp(x + i, 0, W - 1)];
        t[y * W + x] = s;
    }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float s = 0.0f;
        for (int i = -3; i <= 3; i++) s += k[i + 3] * t[std::clamp(y + i, 0, H - 1) * W + x];
        out[y * W + x] = s;
    }
}

static float grad[W * H], gx[W * H], gy[W * H], off[W * H];    /* off: the crest from the pixel's middle, along step */
static int step[W * H];
static uint8_t edge[W * H];

/* The next pixel of the edge at o, straight on first; -1: none */
static int next(int o)
{
    static const int d[8] = { 1, -1, W, -W, W + 1, W - 1, -W + 1, -W - 1 };

    for (int k : d) if (edge[o + k] == 1) return o + k;
    return -1;
}

std::vector<jack_chain> jacktrace(const uint8_t *picture, const uint8_t *pal, const uint32_t *masks)
{
    static float in[W * H], out[W * H];
    std::vector<jack_chain> all;

    memset(grad, 0, sizeof grad);
    for (int c = 0; c < 3; c++) {                               /* each colour for itself; the steepest counts */
        for (int i = 0; i < W * H; i++) in[i] = pal[3 * picture[i] + c];
        smooth(in, out);
        for (int y = 1; y < H - 1; y++) for (int x = 1; x < W - 1; x++) {
            const float *p = out + y * W + x;
            const float a = (p[1 - W] + 2.0f * p[1] + p[1 + W] - p[-1 - W] - 2.0f * p[-1] - p[-1 + W]) * 0.5f, b = (p[W - 1] + 2.0f * p[W] + p[W + 1] - p[-W - 1] - 2.0f * p[-W] - p[-W + 1]) * 0.5f, g = hypotf(a, b);
            const int o = y * W + x;

            if (g > grad[o]) { grad[o] = g; gx[o] = a; gy[o] = b; }
        }
    }
    /* The border of what can hide something is a real one, however faint */
    for (int y = 2; y < H - 2; y++) for (int x = 2; x < W - 2; x++) {
        const int o = y * W + x;
        if (masks && (masks[o] != masks[o + 1] || masks[o] != masks[o + W])) for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) edge[o + b * W + a] |= 0x80;
    }
    static uint8_t mask[W * H];
    for (int i = 0; i < W * H; i++) { mask[i] = edge[i] >> 7; edge[i] = 0; if (mask[i]) grad[i] *= 1.8f; }

    /* Only the crest of each step, and what hangs on a strong one: 2 a crest, 1 kept */
    std::vector<int> todo;
    for (int y = 2; y < H - 2; y++) for (int x = 2; x < W - 2; x++) {
        const int o = y * W + x;
        const float ax = fabsf(gx[o]), ay = fabsf(gy[o]);
        const int d = ax > 2.4f * ay ? 1 : ay > 2.4f * ax ? W : gx[o] * gy[o] > 0.0f ? W + 1 : W - 1;

        if (grad[o] < WEAK || grad[o] < grad[o - d] || grad[o] <= grad[o + d]) continue;
        edge[o] = 2;
        const float l = grad[o - d], r = grad[o + d], bend = 2.0f * grad[o] - l - r;
        step[o] = d;
        off[o] = bend > 0.0f ? 0.5f * (r - l) / bend : 0.0f;
        if (grad[o] >= STRONG) todo.push_back(o);
    }
    for (int o : todo) edge[o] = 1;
    while (!todo.empty()) {
        const int o = todo.back();
        todo.pop_back();
        for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) if (edge[o + b * W + a] == 2) { edge[o + b * W + a] = 1; todo.push_back(o + b * W + a); }
    }
    /* Pixels to polylines: from the ends first, then the rings */
    static float raw[W * H][2], p[W * H][2];
    static uint8_t keep[W * H];
    for (int pass = 0; pass < 2; pass++) for (int o = 2 * W; o < (H - 2) * W; o++) {
        if (edge[o] != 1) continue;
        int around = 0, n = 0;
        for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) if ((a || b) && edge[o + b * W + a] == 1) around++;
        if (!pass && around != 1) continue;
        float sum = 0.0f;
        for (int q = o; q >= 0; q = next(q)) {
            edge[q] = 0;
            raw[n][0] = (float)(q % W) + 0.5f + off[q] * (step[q] == W ? 0.0f : step[q] == W - 1 ? -1.0f : 1.0f);
            raw[n][1] = (float)(q / W) + 0.5f + off[q] * (step[q] == 1 ? 0.0f : 1.0f);
            keep[n++] = 0;
            sum += grad[q];
        }
        if (n < SHORT) continue;
        for (int i = 0; i < n; i++) {                           /* what the dither still shakes: a mean along the line */
            const int k = std::min({ SMOOTH, i, n - 1 - i });
            p[i][0] = p[i][1] = 0.0f;
            for (int j = i - k; j <= i + k; j++) for (int c = 0; c < 2; c++) p[i][c] += raw[j][c] / (float)(2 * k + 1);
        }
        keep[0] = keep[n - 1] = 1;
        jacktrace_thin(p, keep, 0, n - 1, TOL);
        jack_chain c = { sum / (float)n * sqrtf((float)std::min(n, 100)), {} };
        for (int i = 1, from = 0; i < n; i++) if (keep[i]) { c.s.push_back({ p[from][0], p[from][1], p[i][0], p[i][1] }); from = i; }
        all.push_back(c);
    }
    std::stable_sort(all.begin(), all.end(), [](const jack_chain &a, const jack_chain &b) { return a.weight > b.weight; });
    /* The best first; one that runs beside lines already there the same way (floorboards, bricks) counts little */
    static uint8_t beside[W * H][4], now[W * H];                /* how many lines of these four directions pass near */
    std::vector<jack_chain> sorted;
    const auto walk = [](const jack_chain &c, auto f) {
        for (const jack_stroke &s : c.s) {
            const float dx = s.x2 - s.x1, dy = s.y2 - s.y1;
            const int n = (int)hypotf(dx, dy) + 1, way = (int)lrintf(atan2f(dy, dx) / 3.14159265f * 4.0f + 8.0f) & 3;
            for (int i = 0; i <= n; i++) f(std::clamp((int)(s.x1 + dx * (float)i / (float)n), 0, W - 1), std::clamp((int)(s.y1 + dy * (float)i / (float)n), 0, H - 1), way);
        }
    };
    memset(beside, 0, sizeof beside);
    while (!all.empty()) {
        size_t best = 0;
        float most = -1.0f;

        for (size_t i = 0; i < all.size() && all[i].weight > most; i++) {       /* (sorted: none after that can be better) */
            int n = 0, sum = 0;
            walk(all[i], [&](int x, int y, int way) { n++; sum += std::min<int>(beside[y * W + x][way], 3); });
            const float w = all[i].weight * expf(-1.1f * (float)sum / (float)std::max(n, 1));
            if (w > most) { most = w; best = i; }
        }
        sorted.push_back(all[best]);
        all.erase(all.begin() + (long)best);
        memset(now, 0, sizeof now);
        walk(sorted.back(), [&](int x, int y, int way) {
            for (int b = std::max(0, y - BESIDE); b <= std::min(H - 1, y + BESIDE); b++) for (int a = std::max(0, x - BESIDE); a <= std::min(W - 1, x + BESIDE); a++)
                if (!(now[b * W + a] & 1 << way)) { now[b * W + a] |= (uint8_t)(1 << way); if (beside[b * W + a][way] < 255) beside[b * W + a][way]++; }
        });
    }
    return sorted;
}
