/*
 * Doom played to a script, for tools/film.js: film_host sounds.bin OUT STEP ...
 *   wait=TICS   kX a key down and up, dX down, uX up (E Esc, N Enter, U D L R arrows, T map, F fire, S use, X run)
 *   demo=N,FROM,TO   the game's own demo N, these tics of it   scan=N   what happens in it, a line a second, no film
 * OUT: for each tic u32 shapes, the shapes (20 bytes each), its 315 sound samples (u8, 11025 Hz).
 * GPL-2.0-or-later, as Doom.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doomgeneric.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "g_game.h"
#include "r_local.h"

#include "doomlines.h"
#include "lite.h"
#include "measure.h"

#define SAMPLES (LITE_SOUND_HZ / 35)

const uint8_t *lite_wad;
static uint32_t now;
uint32_t DG_GetTicksMs(void) { return ++now; }
void DG_SleepMs(uint32_t ms) { now += ms; }
void *lite_zone(int *size) { return malloc((size_t)(*size = 6 << 20)); }
void lite_fail(const char *m) { fprintf(stderr, "%s\n", m); exit(1); }
void lite_quit(void) {}
uint32_t measure_us(void) { return 0; }

static struct { unsigned char key; int down; } queue[64];
static unsigned put, got;
static void key(char c, int down)
{
    static const struct { char c; unsigned char key; } map[] = { { 'E', KEY_ESCAPE }, { 'N', KEY_ENTER }, { 'U', KEY_UPARROW }, { 'D', KEY_DOWNARROW },
        { 'L', KEY_LEFTARROW }, { 'R', KEY_RIGHTARROW }, { 'T', KEY_TAB }, { 'F', KEY_FIRE }, { 'S', KEY_USE }, { 'X', KEY_RSHIFT } };

    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) if (map[i].c == c) { queue[put % 64].key = map[i].key; queue[put++ % 64].down = down; }
}
int DG_GetKey(int *down, unsigned char *k)
{
    if (got == put) return 0;
    *down = queue[got % 64].down;
    *k = queue[got++ % 64].key;
    return 1;
}

static FILE *out;
static boolean on = true;
int measure_strokes(int *orbits)                /* once a frame (measure_frame) */
{
    static doomlines_shape_t s[DOOMLINES_MAX];
    uint8_t sound[SAMPLES];
    int16_t s16[SAMPLES];
    const int n = doomlines_frame(s, DOOMLINES_MAX);

    *orbits = 0;
    lite_sound_mix(s16, SAMPLES);
    for (int i = 0; i < SAMPLES; i++) sound[i] = (uint8_t)((s16[i] >> 8) + 128);
    if (!on) return n;
    const uint32_t shapes = n < 0 ? 0 : (uint32_t)n;
    fwrite(&shapes, 4, 1, out);
    fwrite(s, sizeof s[0], shapes, out);
    fwrite(sound, 1, sizeof sound, out);
    return n;
}

static void demo(int d, int from, int to, boolean scan)
{
    static char name[] = "demo1";
    int tics = 0, kills = 0, shots = 0, ammo = 0, hurt = 0, things = 0;

    name[4] = (char)('0' + d);
    menuactive = false;
    on = false;
    G_DeferedPlayDemo(name);
    measure_frame();
    for (; demoplayback && tics < to; tics++) {
        const player_t *p = &players[consoleplayer];

        on = !scan && tics >= from;
        measure_frame();
        const int a = p->ammo[0] + p->ammo[1] + p->ammo[3];
        if (a < ammo) shots++;
        ammo = a;
        if ((int)(vissprite_p - vissprites) > things) things = (int)(vissprite_p - vissprites);
        if (p->damagecount) hurt++;
        if (scan && tics % 70 == 69) {
            printf("demo %d tic %d: kills %d, shots %d, hurt %d, things %d, weapon %d\n", d, tics - 69, p->killcount - kills, shots, hurt, things, p->readyweapon);
            kills = p->killcount;
            shots = hurt = things = 0;
        }
    }
    on = true;
}

int main(int argc, char **argv)
{
    static uint8_t wad[4 << 20] __attribute__((aligned(4)));
    typedef struct { short status; char name[10]; void (*routine)(int); char key; } item_t;
    extern item_t MainMenu[], NewGameMenu[];
    FILE *f = argc > 3 ? fopen(argv[1], "rb") : NULL;

    if (!f || !fread(wad, 1, sizeof wad, f) || !(out = fopen(argv[2], "wb"))) lite_fail("usage: film_host sounds.bin OUT STEP ...");
    fclose(f);
    lite_wad = wad;
    doomlines_wide = getenv("DOOMLINES_WIDE") != NULL;
    on = false;
    measure_start();
    MainMenu[2].status = MainMenu[3].status = NewGameMenu[4].status = -1;       /* as on the Pico (src/main.c) */
    measure_frame();
    on = true;
    for (int i = 3; i < argc; i++) {
        const char *a = argv[i];
        int d, from, to;

        if (sscanf(a, "demo=%d,%d,%d", &d, &from, &to) == 3) demo(d, from, to, false);
        else if (sscanf(a, "scan=%d", &d) == 1) demo(d, 0, 1 << 30, true);
        else if (sscanf(a, "wait=%d", &d) == 1) while (d--) measure_frame();
        else if (*a == 'k') { key(a[1], 1); measure_frame(); key(a[1], 0); measure_frame(); }
        else if (*a == 'd' || *a == 'u') key(a[1], *a == 'd');
        else lite_fail(a);
    }
    return fclose(out) != 0;
}
