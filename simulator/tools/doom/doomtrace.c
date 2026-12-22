/*
 * Doom's sprites and switches as outlines, see doomtrace.h: traced from their pixels here on the Mac, at a few sizes.
 * GPL-2.0-or-later, as Doom.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "doomstat.h"
#include "i_swap.h"
#include "i_system.h"
#include "p_local.h"
#include "p_spec.h"
#include "r_data.h"
#include "r_local.h"
#include "v_patch.h"
#include "w_wad.h"
#include "z_zone.h"

#include "doomtrace.h"

#define SW 324                  /* a weapon can be wide; a pixel's margin */
#define SH 204
static uint8_t opaque[SH][SW], light[SH][SW], inner[SH][SW], seen[SH][SW];
static int sw, sh;
static float px[4096], py[4096];
static uint8_t brk[4096], keep[4096];

extern int switchlist[], numswitches, *texturewidthmask, numspritelumps, numtextures;

const float doomtrace_size[DOOMTRACE_LEVELS] = DOOMTRACE_SIZES;

/* The polylines go here, three bytes a point */
static uint8_t blob[1 << 20];
static int at;

static void byte_out(int b) { if (at < (int)sizeof blob) blob[at++] = (uint8_t)b; }
static void short_out(int v) { byte_out(v & 0xff); byte_out(v >> 8 & 0xff); }
static void point(float x, float y, boolean last)
{
    const int a = (int)lrintf(2.0f * (x - 1.0f)) + 2, b = (int)lrintf(2.0f * (y - 1.0f)) + 2;     /* half pixels, the margin off, not below 0 */

    byte_out(a & 0xff);
    byte_out(b & 0xff);
    byte_out(a >> 8 | b >> 8 << 2 | (last ? DOOMTRACE_LAST : 0));
}

static int grey(const byte *rgb) { return (rgb[0] * 77 + rgb[1] * 150 + rgb[2] * 29) >> 8; }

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
            for (int i = 0; i < c->length; i++) {
                const int y = c->topdelta + i;

                if (y >= sh - 2) break;
                opaque[y + 1][x + 1] = 1;
                light[y + 1][x + 1] = (uint8_t)grey(pal + 3 * ((const byte *)c + 3)[i]);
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
                int last = b;
                while (!keep[last]) last--;
                for (int j = a; j <= b; j++) if (keep[j]) point(px[j], py[j], j == last);
            }
            a = b + 1;
        }
    }
}

/* What a sprite looks like at a size (a pixel, in picture units): its outline; the borders of its lighter parts; of the
   lightest. Each a set of polylines. own: the weapon, near and still */
static void sprite(const patch_t *p, const byte *pal, float size, boolean own)
{
    const float tol = fmaxf(0.75f, (own ? 0.0075f : 0.010f) / size);
    const int least = (int)(0.0016f / (size * size)) + 6;
    int cut = -1, set[2];

    load(p, pal);
    const int start = at;
    short_out(0); short_out(0);                                 /* where the second and the third set begin */
    despeckle(opaque, least / 2, false);
    outline(opaque, false, tol);
    for (int k = 0; k < 2; k++) {
        set[k] = at - start;
        if ((float)(sh - 2) * size * 1.25f < 0.16f || (k && own)) continue;     /* (1.25: the sizes in between) */
        cut = lighter(size < 0.012f ? 1 : 2, cut);
        despeckle(inner, own ? least / 2 : least, true);
        outline(inner, true, tol * (own ? 1.0f : 1.3f));
    }
    for (int k = 0; k < 2; k++) { blob[start + 2 * k] = (uint8_t)set[k]; blob[start + 2 * k + 1] = (uint8_t)(set[k] >> 8); }
}

static const uint8_t *kept(int *size)
{
    uint8_t *p = malloc((size_t)at);

    memcpy(p, blob, (size_t)at);
    *size = at;
    return p;
}

const uint8_t *doomtrace_make_sprite(int k, int *size)
{
    static const char *const weapons[] = { "PUNG", "PISG", "PISF", "SHTG", "SHTF", "CHGG", "CHGF", "MISG", "MISF", "SAWG", "PLSG", "PLSF", "BFGG", "BFGF", "SHT2" };
    const patch_t *p = W_CacheLumpNum(firstspritelump + k, PU_STATIC);
    const byte *pal = W_CacheLumpName("PLAYPAL", PU_STATIC);
    boolean own = false;
    int where[DOOMTRACE_LEVELS + 1];

    for (size_t i = 0; i < sizeof weapons / sizeof weapons[0]; i++) own |= !strncasecmp(lumpinfo[firstspritelump + k].name, weapons[i], 4);
    at = 0;
    short_out(SHORT(p->width)); short_out(SHORT(p->height)); short_out(SHORT(p->leftoffset)); short_out(SHORT(p->topoffset));
    for (int i = 0; i <= DOOMTRACE_LEVELS; i++) short_out(0);
    load(p, pal);
    for (int x = 1; x < sw - 1; x++) {                          /* what each column fills: from, to */
        int a = 1, b = sh - 2;

        while (a <= b && !opaque[a][x]) a++;
        while (b >= a && !opaque[b][x]) b--;
        byte_out(a > b ? 0 : a - 1);
        byte_out(a > b ? 0 : b);
    }
    for (int i = 0; i <= DOOMTRACE_LEVELS; i++) {
        where[i] = at;
        sprite(p, pal, own ? 1.3f / 160.0f : doomtrace_size[i < DOOMTRACE_LEVELS ? i : 0], own);
        if (own) { for (int j = 0; j <= DOOMTRACE_LEVELS; j++) where[j] = where[0]; break; }
        if (i == DOOMTRACE_LEVELS - 1) { where[i + 1] = at; break; }
    }
    for (int i = 0; i <= DOOMTRACE_LEVELS; i++) { blob[8 + 2 * i] = (uint8_t)where[i]; blob[9 + 2 * i] = (uint8_t)(where[i] >> 8); }
    if (at > 0xffff) I_Error("doomtrace: sprite %d is too large", k);
    return kept(size);
}

/* A switch's panel in its texture: round what differs between its two pictures; then what is on it, its two lights or
   its lever, traced as a sprite is */
const uint8_t *doomtrace_make_panel(int tex, int *size)
{
    const byte *pal = W_CacheLumpName("PLAYPAL", PU_STATIC);
    int k = 0;

    while (k < 2 * numswitches && switchlist[k] != tex) k++;
    if (!tex || k == 2 * numswitches) return NULL;
    const int one = switchlist[k & ~1], two = switchlist[k | 1], w = texturewidthmask[one] + 1, h = textureheight[one] >> FRACBITS;
    int x1 = w, y1 = h, x2 = -1, y2 = -1;

    for (int x = 0; x < w; x++) {
        byte c[256];

        memcpy(c, R_GetColumn(one, x), (size_t)h);              /* (the next call may free it) */
        const byte *d = R_GetColumn(two, x);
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
    const int pw = x2 - x1 + 1, ph = y2 - y1 + 1;

    at = 0;
    short_out(x1); short_out(y1); short_out(pw); short_out(ph); short_out(0);
    sw = pw + 2;
    sh = ph + 2;
    memset(opaque, 0, sizeof opaque);
    memset(light, 0, sizeof light);
    for (int x = 2; x < pw - 2; x++) {
        const byte *c = R_GetColumn(tex, x1 + x);

        for (int y = 2; y < ph - 2; y++) {
            opaque[y + 1][x + 1] = 1;
            light[y + 1][x + 1] = (uint8_t)grey(pal + 3 * c[y1 + y]);
        }
    }
    lighter(0, -1);
    for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) inner[y][x] = opaque[y][x] && !inner[y][x];     /* what is dark on the grey plate */
    despeckle(inner, 6, true);
    outline(inner, true, 1.0f);
    blob[8] = (uint8_t)(at - 10);
    blob[9] = (uint8_t)((at - 10) >> 8);
    return kept(size);
}

/* For doomlines.c on the Mac: traced when first seen (the Pico has them in its flash: firmware/doom) */
const uint8_t *doomtrace_sprite(int k)
{
    static const uint8_t **have;
    int size;

    if (!have) have = calloc((size_t)numspritelumps, sizeof *have);
    if (!have[k]) have[k] = doomtrace_make_sprite(k, &size);
    return have[k];
}

const uint8_t *doomtrace_panel(int tex)
{
    static const uint8_t **have;
    static boolean *asked;
    int size;

    if (!have) { have = calloc((size_t)numtextures, sizeof *have); asked = calloc((size_t)numtextures, sizeof *asked); }
    if (!asked[tex]) { asked[tex] = true; have[tex] = doomtrace_make_panel(tex, &size); }
    return have[tex];
}

/* The lines that meet at a vertex, from the map: also there already on the Pico */
void doomlines_links(const uint16_t **first, const uint16_t **link)
{
    static uint16_t *f, *l;
    static int known = -1, known_lines;

    if (gameepisode * 100 + gamemap != known || numlines != known_lines) {
        known = gameepisode * 100 + gamemap;
        known_lines = numlines;
        free(f);
        free(l);
        f = calloc((size_t)numvertexes + 1, sizeof *f);
        l = calloc((size_t)numlines * 2, sizeof *l);
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < numlines; i++) {
                const int e[2] = { (int)(lines[i].v1 - vertexes), (int)(lines[i].v2 - vertexes) };

                for (int k = 0; k < 2; k++) {
                    if (pass) l[--f[e[k]]] = (uint16_t)i;
                    else f[e[k]]++;
                }
            }
            if (!pass) for (int i = 1; i <= numvertexes; i++) f[i] = (uint16_t)(f[i] + f[i - 1]);
        }
    }
    *first = f;
    *link = l;
}
