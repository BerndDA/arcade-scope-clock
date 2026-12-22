/*
 * What the Pico's flash gets instead of pixels and level data: the traced sprites and switches (doomtrace.h), and of
 * each level what never changes, as the engine has it after loading. Runs the lean engine on the Mac:
 *   pack cut.bin out
 * A record: char kind ('S' sprite, 'P' panel, 'L' level), 3 bytes 0, u32 number, u32 bytes, the data. A level: i32
 * counts (vertexes, segs, subsectors, nodes, lines, sides, sectors), then i32 throughout, indices instead of pointers.
 * GPL-2.0-or-later, as Doom.
 */
#include <stdio.h>
#include <stdlib.h>

#include "doomgeneric.h"
#include "doomstat.h"
#include "g_game.h"
#include "r_local.h"

#include "doomtrace.h"
#include "lite.h"
#include "measure.h"

const uint8_t *lite_wad;
static uint32_t now;
uint32_t DG_GetTicksMs(void) { return ++now; }
void DG_SleepMs(uint32_t ms) { now += ms; }
int DG_GetKey(int *down, unsigned char *key) { (void)down; (void)key; return 0; }
void *lite_zone(int *size) { return malloc((size_t)(*size = 6 << 20)); }
void lite_fail(const char *m) { fprintf(stderr, "%s\n", m); exit(1); }
void lite_quit(void) {}
uint32_t measure_us(void) { return 0; }
int measure_strokes(int *orbits) { (void)orbits; return 0; }

extern int numspritelumps, numtextures, numvertexes, numsegs, numsubsectors, numnodes;

static FILE *out;
static void word(int v) { fwrite(&v, 4, 1, out); }
static void record(int kind, int number, int size) { word(kind); word(number); word(size); }

static int index_of(const void *p, const void *base, size_t each, int n)
{
    const long d = (long)((const char *)p - (const char *)base);

    if (!p) return -1;
    if (d < 0 || d % (long)each || d / (long)each >= n) lite_fail("pack: a pointer to nowhere");
    return (int)(d / (long)each);
}
#define INDEX(p, a) index_of(p, a, sizeof *(a), num##a)

static void level(int m)
{
    const uint16_t *first, *link;

    G_DeferedInitNew(sk_hard, 1, m);
    measure_frame();
    if (gamemap != m || gamestate != GS_LEVEL) lite_fail("pack: no level");
    record('L', m, 0);
    const long start = ftell(out);
    const int counts[7] = { numvertexes, numsegs, numsubsectors, numnodes, numlines, numsides, numsectors };
    for (int i = 0; i < 7; i++) word(counts[i]);
    for (int i = 0; i < numvertexes; i++) { word(vertexes[i].x); word(vertexes[i].y); }
    for (int i = 0; i < numsegs; i++) {
        const seg_t *s = &segs[i];

        word(INDEX(s->v1, vertexes)); word(INDEX(s->v2, vertexes)); word(s->offset); word((int)s->angle);
        word(INDEX(s->sidedef, sides)); word(INDEX(s->linedef, lines)); word(INDEX(s->frontsector, sectors)); word(INDEX(s->backsector, sectors));
    }
    for (int i = 0; i < numsubsectors; i++) { word(INDEX(subsectors[i].sector, sectors)); word(subsectors[i].numlines); word(subsectors[i].firstline); }
    for (int i = 0; i < numnodes; i++) {
        const node_t *n = &nodes[i];

        word(n->x); word(n->y); word(n->dx); word(n->dy);
        for (int k = 0; k < 8; k++) word(n->bbox[k / 4][k % 4]);
        word(n->children[0]); word(n->children[1]);
    }
    doomlines_links(&first, &link);
    for (int i = 0; i <= numvertexes; i++) word(first[i]);
    for (int i = 0; i < 2 * numlines; i++) word(link[i]);
    for (int i = 0; i < numsectors; i++) {
        const sector_t *s = &sectors[i];

        word(s->soundorg.x); word(s->soundorg.y);
        for (int k = 0; k < 4; k++) word(s->blockbox[k]);
        word(s->linecount);
        for (int k = 0; k < s->linecount; k++) word(INDEX(s->lines[k], lines));
    }
    const long end = ftell(out);
    fseek(out, start - 4, SEEK_SET);
    word((int)(end - start));
    fseek(out, end, SEEK_SET);
}

int main(int argc, char **argv)
{
    static uint8_t wad[4 << 20] __attribute__((aligned(4)));
    FILE *f = argc == 3 ? fopen(argv[1], "rb") : NULL;
    int size;

    if (!f || !fread(wad, 1, sizeof wad, f) || !(out = fopen(argv[2], "wb"))) lite_fail("usage: pack cut.bin out");
    fclose(f);
    lite_wad = wad;
    measure_start();
    for (int i = 0; i < numspritelumps; i++) {
        const uint8_t *b = doomtrace_make_sprite(i, &size);

        record('S', firstspritelump + i, size);
        fwrite(b, 1, (size_t)size, out);
    }
    for (int i = 1; i < numtextures; i++) {
        const uint8_t *b = doomtrace_make_panel(i, &size);

        if (!b) continue;
        record('P', i, size);
        fwrite(b, 1, (size_t)size, out);
    }
    for (int m = 1; m <= 9; m++) level(m);
    if (fclose(out)) lite_fail("pack: can't write");
    return 0;
}
