/* src/measure.c on the Mac: its checksums are what the Pico's must be. GPL-2.0-or-later */
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "doomgeneric.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "g_game.h"

#include "doomlines.h"
#include "lite.h"
#include "measure.h"

const uint8_t *lite_wad;
static uint32_t now;
uint32_t DG_GetTicksMs(void) { return ++now; }
void DG_SleepMs(uint32_t ms) { now += ms; }
static const char *press = "";
int DG_GetKey(int *down, unsigned char *key)     /* a key down, then up */
{
    static int up;

    if (!*press) return 0;
    *key = *press == 'E' ? KEY_ESCAPE : *press == 'N' ? KEY_ENTER : *press == 'D' ? KEY_DOWNARROW : *press == 'U' ? KEY_UPARROW : KEY_TAB;
    *down = !up;
    press += up;
    up = !up;
    return 1;
}
void *lite_zone(int *size) { return malloc((size_t)(*size = 6 << 20)); }
void lite_fail(const char *m) { fprintf(stderr, "%s\n", m); exit(1); }
void lite_quit(void) {}
uint32_t measure_us(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000000 + t.tv_nsec / 1000);
}

int measure_strokes(int *orbits)
{
    static doomlines_shape_t s[DOOMLINES_MAX];

    (void)orbits;
    const int n = doomlines_frame(s, DOOMLINES_MAX);
    for (int i = 0; i < n && doomlines_wide; i++) {     /* (what leaves the round screen is cut off later) */
        const float *v = s[i].v, x = s[i].kind ? fabsf(v[0]) + v[2] : fmaxf(fabsf(v[0]), fabsf(v[2])), y = s[i].kind ? fabsf(v[1]) + v[3] : fmaxf(fabsf(v[1]), fabsf(v[3]));

        if (x > 1.31f || y > DOOMLINES_HIGH + 0.01f) { fprintf(stderr, "E%dM%d, state %d: %.3f, %.3f\n", gameepisode, gamemap, (int)gamestate, (double)x, (double)y); lite_fail("outside a scope's screen"); }
    }
    return n;
}

/* Every screen once, to see that none of the dropped drawing code is still used: each level with its map, its end, all
   menus, the episode's end */
extern gameaction_t gameaction;
static void screens(void)
{
    static const char *const keys[] = { "E", "NE", "EDNDDDDDDDE", "EUNEE", "EUUNE", "T", "TT", "E", "DDDDNE" };

    for (int m = 1; m <= 9; m++) {
        G_DeferedInitNew(sk_hard, 1, m);
        for (int i = 0; i < 40; i++) measure_frame();
        for (size_t k = 0; k < sizeof keys / sizeof keys[0]; k++) {
            for (press = keys[k]; *press;) { measure_frame(); }
            for (int i = 0; i < 5; i++) measure_frame();
        }
        menuactive = 0;
        if (m == 8) continue;
        G_ExitLevel();
        for (int i = 0; i < 100; i++) measure_frame();
        if (gamestate != GS_INTERMISSION) lite_fail("no intermission");
        if (measure_strokes(&(int){ 0 }) < 50) lite_fail("an empty intermission");
    }
    G_DeferedInitNew(sk_hard, 1, 8);
    for (int i = 0; i < 20; i++) measure_frame();
    gameaction = ga_victory;
    for (int i = 0; i < 60 * 35; i++) { measure_frame(); if (i == 100 && (gamestate != GS_FINALE || measure_strokes(&(int){ 0 }) < 20)) lite_fail("no finale"); }
    printf("screens: 9 levels, maps, menus, ends: all there%s\n", doomlines_wide ? ", on a scope too" : "");
}

int main(int argc, char **argv)
{
    static uint8_t wad[4 << 20] __attribute__((aligned(4)));
    FILE *f = argc >= 2 ? fopen(argv[1], "rb") : NULL;

    if (!f || !fread(wad, 1, sizeof wad, f)) lite_fail("usage: measure_host cut.bin");
    fclose(f);
    lite_wad = wad;
    doomlines_wide = getenv("DOOMLINES_WIDE") != NULL;
    measure_start();
    if (argc > 2) { screens(); return 0; }
    for (int d = 1; d <= 3; d++) measure_demo(d);
    for (int m = 1; m <= 9; m++) measure_level(m, 140);
    return 0;
}
