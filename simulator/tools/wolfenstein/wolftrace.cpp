/*
 * The game's sprites as outlines, see wolftrace.h. The tracer is Doom's (../doom/doomtrace.c). GPL-2.0-or-later as that.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "wl_def.h"
#undef abs

#include "wolftrace.h"

#define SW 66                   /* a pixel's margin */
#define SH 66
#define SHADOW_ROW 57           /* from here down the darker greys are the shadow on the floor, no part of the thing */
static uint8_t opaque[SH][SW], light[SH][SW], inner[SH][SW], seen[SH][SW];
static const int sw = SW, sh = SH;
static float rim_x[4096], rim_y[4096];
static uint8_t brk[4096], keep[4096];

static const float sizes[WOLFTRACE_LEVELS] = WOLFTRACE_SIZES;

/* The polylines go here, three bytes a point */
static uint8_t blob[1 << 16];
static int at;

static void byte_out(int b) { if (at < (int)sizeof blob) blob[at++] = (uint8_t)b; }
static void short_out(int v) { byte_out(v & 0xff); byte_out(v >> 8 & 0xff); }
static void point(float x, float y, bool last)
{
    const int a = (int)lrintf(2.0f * (x - 1.0f)) + 2, b = (int)lrintf(2.0f * (y - 1.0f)) + 2;     /* half pixels, the margin off, not below 0 */

    byte_out(a & 0xff);
    byte_out(b & 0xff);
    byte_out(a >> 8 | b >> 8 << 2 | (last ? WOLFTRACE_LAST : 0));
}

static void load(int shape)
{
    const uint8_t *data = (const uint8_t *)PM_GetSprite(shape);
    const t_compshape *s = (const t_compshape *)data;

    memset(opaque, 0, sizeof opaque);
    memset(light, 0, sizeof light);
    for (int x = s->leftpix; x <= s->rightpix && x < 64; x++) {
        /* posts: twice the row after the last, where row 0 of its pixels would be, twice the first row; 0: the end */
        for (const uint16_t *p = (const uint16_t *)(data + s->dataofs[x - s->leftpix]); p[0]; p += 3) {
            for (int y = p[2] / 2; y < p[0] / 2 && y < 64; y++) {
                const uint8_t c = data[(uint16_t)(p[1] + y)];
                const SDL_Color *k = &gamepal[c];

                if (y >= SHADOW_ROW && c >= 26 && c <= 31) continue;
                opaque[y + 1][x + 1] = 1;
                light[y + 1][x + 1] = (uint8_t)((k->r * 77 + k->g * 150 + k->b * 29) >> 8);
            }
        }
    }
    /* what hangs from the ceiling has its light or its shadow on the floor, far below: no part of it either */
    int gap = 0, y = 1;
    bool row[SH] = { false };
    for (int j = 1; j < sh - 1; j++) for (int x = 1; x < sw - 1; x++) if (opaque[j][x]) row[j] = true;
    while (y < sh - 1 && !row[y]) y++;
    for (; y < 48; y++) {
        gap = row[y] ? 0 : gap + 1;
        if (gap == 5) { memset(opaque[y], 0, (size_t)(sh - y) * SW); break; }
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
    const float dx = rim_x[b] - rim_x[a], dy = rim_y[b] - rim_y[a], len = sqrtf(dx * dx + dy * dy);

    for (int i = a + 1; i < b; i++) {
        const float ex = rim_x[i] - rim_x[a], ey = rim_y[i] - rim_y[a], d = len < 0.01f ? sqrtf(ex * ex + ey * ey) : fabsf(ex * dy - ey * dx) / len;

        if (d > far) { far = d; at = i; }
    }
    if (at < 0) return;
    keep[at] = 1;
    thin(a, at, tol);
    thin(at, b, tol);
}

/* The borders of a mask as polylines: round each region along the pixels' edges, through their middles, thinned.
   A border inside (of) ends where it meets the outline */
static void outline(uint8_t m[SH][SW], boolean inside, float tol)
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
            rim_x[n] = (float)x + 0.5f * (float)dx[d];
            rim_y[n] = (float)y + 0.5f * (float)dy[d];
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

            for (int i = 0; i < n; i++) { tx[i] = rim_x[(i + start) % n]; ty[i] = rim_y[(i + start) % n]; tb[i] = brk[(i + start) % n]; }
            memcpy(rim_x, tx, sizeof rim_x); memcpy(rim_y, ty, sizeof rim_y); memcpy(brk, tb, sizeof brk);
        }
        rim_x[n] = rim_x[0]; rim_y[n] = rim_y[0]; brk[n] = brk[0]; keep[n] = 0;
        for (int a = 0; a < n;) {
            if (brk[a]) { a++; continue; }
            int b = a;
            while (b < n && !brk[b + 1]) b++;
            if (b - a >= 2) {
                keep[a] = keep[b] = 1;
                if (rim_x[a] == rim_x[b] && rim_y[a] == rim_y[b]) {         /* a ring: its farthest point splits it */
                    int far = a;
                    float most = 0.0f;

                    for (int i = a; i < b; i++) {
                        const float q = (rim_x[i] - rim_x[a]) * (rim_x[i] - rim_x[a]) + (rim_y[i] - rim_y[a]) * (rim_y[i] - rim_y[a]);
                        if (q > most) { most = q; far = i; }
                    }
                    keep[far] = 1;
                    thin(a, far, tol);
                    thin(far, b, tol);
                } else thin(a, b, tol);
                int last = b;
                while (!keep[last]) last--;
                for (int j = a; j <= b; j++) if (keep[j]) point(rim_x[j], rim_y[j], j == last);
            }
            a = b + 1;
        }
    }
}

/* What a sprite looks like at a size (a pixel, in picture units): its outline; the borders of its lighter parts; of the
   lightest. Each a set of polylines. */
static void sprite(int shape, float size)
{
    const float tol = fmaxf(0.75f, 0.010f / size);
    const int least = (int)(0.0016f / (size * size)) + 6;
    int cut = -1, set[2], high = 0;

    load(shape);
    for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) if (opaque[y][x]) { high++; break; }
    const int start = at;
    short_out(0); short_out(0);                                 /* where the second and the third set begin */
    despeckle(opaque, least / 2, false);
    outline(opaque, false, tol);
    for (int k = 0; k < 2; k++) {
        set[k] = at - start;
        if ((float)high * size * 1.25f < 0.16f) continue;         /* (1.25: the sizes in between) */
        cut = lighter(1, cut);
        despeckle(inner, least, true);
        outline(inner, true, tol * 1.3f);
    }
    for (int k = 0; k < 2; k++) { blob[start + 2 * k] = (uint8_t)set[k]; blob[start + 2 * k + 1] = (uint8_t)(set[k] >> 8); }
}

static const uint8_t *make(int shape)
{
    const bool own = shape >= SPR_KNIFEREADY && shape <= SPR_CHAINATK4;
    int where[WOLFTRACE_LEVELS + 1];

    at = 0;
    load(shape);
    for (int x = 1; x < sw - 1; x++) {                          /* what each column fills: from, to */
        int a = 1, b = sh - 2;

        while (a <= b && !opaque[a][x]) a++;
        while (b >= a && !opaque[b][x]) b--;
        byte_out(a > b ? 0 : a - 1);
        byte_out(a > b ? 0 : b);
    }
    for (int i = 0; i <= WOLFTRACE_LEVELS; i++) short_out(0);
    for (int i = 0; i < WOLFTRACE_LEVELS; i++) {
        where[i] = at;
        if (!own) sprite(shape, sizes[i]);                      /* (the weapons are drawn by hand: only their columns) */
    }
    where[WOLFTRACE_LEVELS] = at;
    for (int i = 0; i <= WOLFTRACE_LEVELS; i++) { blob[WOLFTRACE_HEAD + 2 * i] = (uint8_t)where[i]; blob[WOLFTRACE_HEAD + 1 + 2 * i] = (uint8_t)(where[i] >> 8); }
    uint8_t *p = (uint8_t *)malloc((size_t)at);
    memcpy(p, blob, (size_t)at);
    return p;
}

const uint8_t *wolftrace_sprite(int shape)
{
    static const uint8_t *have[1024];

    if (shape < 0 || shape >= 1024 || gamelayout->sprmap[shape] < 0) return NULL;
    if (!have[shape]) have[shape] = make(shape);
    return have[shape];
}
