/*
 * What Doom's engine costs, a line for each demo and level: the time a tic of the game, a view and its strokes take,
 * the zone's memory, and a checksum of all that was visible. The same code on the Pico and on the Mac (test/measure_host.c), so
 * the checksums say whether the Pico plays the same game. GPL-2.0-or-later, as Doom.
 */
#include <stdio.h>
#include <string.h>

#include "d_loop.h"
#include "d_main.h"
#include "doomstat.h"
#include "g_game.h"
#include "m_argv.h"
#include "m_random.h"
#include "p_local.h"
#include "r_local.h"
#include "s_sound.h"
#include "z_zone.h"

#include "measure.h"

extern boolean singletics, advancedemo;
extern int screenblocks, prndindex;
void D_DoomMain(void);
void D_Display(void);
void TryRunTics(void);

#define SLOTS 400               /* of 100 us: 40 ms */
typedef struct { uint16_t n[SLOTS]; uint32_t all, most; uint64_t sum; } times_t;
static times_t tic, view, lines_, both;
static uint32_t strokes, orbits_most;

static void add(times_t *t, uint32_t us)
{
    t->n[us / 100 < SLOTS ? us / 100 : SLOTS - 1]++;
    t->all++;
    t->sum += us;
    if (us > t->most) t->most = us;
}

static void print(const char *name, const times_t *t)
{
    uint32_t n = 0;
    int i = 0;

    while (i < SLOTS - 1 && (n += t->n[i]) < t->all - t->all / 20) i++;
    printf(" | %s %.1f %.1f %.1f", name, t->all ? (double)t->sum / t->all / 1000.0 : 0.0, (i + 1) * 0.1, t->most / 1000.0);
}

static uint32_t sum;
static void hash(int32_t v) { sum = (sum ^ (uint32_t)v) * 16777619u; sum ^= sum >> 15; }

static int zone_most, walls_most, things_most;

void measure_frame(void)
{
    const uint32_t a = measure_us();
    TryRunTics();
    S_UpdateSounds(players[consoleplayer].mo);
    const uint32_t b = measure_us();
    D_Display();
    const uint32_t c = measure_us();
    int orbits = 0;
    const int n_strokes = measure_strokes(&orbits);
    const uint32_t e = measure_us();
    if (gamestate != GS_LEVEL || !players[consoleplayer].mo) return;

    const int used = (int)Z_ZoneSize() - Z_FreeMemory(), things = (int)(vissprite_p - vissprites), n = (int)(ds_p - drawsegs);
    if (used > zone_most) zone_most = used;
    if (n > walls_most) walls_most = n;
    if (things > things_most) things_most = things;
    if (leveltime > 1) { add(&tic, b - a); add(&view, c - b); add(&lines_, e - c); add(&both, e - a); }       /* (the first has the level's loading) */
    strokes += (uint32_t)n_strokes;
    if ((uint32_t)orbits > orbits_most) orbits_most = (uint32_t)orbits;
    hash(players[consoleplayer].mo->x);
    hash(players[consoleplayer].mo->y);
    hash(prndindex);
    for (const drawseg_t *d = drawsegs; d < ds_p; d++) { hash((int32_t)(d->curline - segs)); hash(d->x1); hash(d->x2); hash(d->scale1); hash(d->scale2); hash(d->silhouette); }
    for (const vissprite_t *s = vissprites; s < vissprite_p; s++) { hash(s->patch); hash(s->x1); hash(s->x2); hash(s->scale); }
}

static void begin(void)
{
    memset(&tic, 0, sizeof tic);
    memset(&view, 0, sizeof view);
    memset(&lines_, 0, sizeof lines_);
    memset(&both, 0, sizeof both);
    strokes = orbits_most = 0;
    sum = 2166136261u;
    zone_most = walls_most = things_most = 0;
}

static void end(const char *what, int n, uint32_t load)
{
    printf("%s %d (E1M%d) | %u frames", what, n, gamemap, (unsigned)both.all);
    print("tic", &tic);
    print("view", &view);
    print("strokes", &lines_);
    print("all", &both);
    printf(" | load %u ms | zone %d of %d | walls %d things %d | orbits %u | %u strokes | sum %08x\n", (unsigned)(load / 1000), zone_most, (int)Z_ZoneSize(), walls_most, things_most, (unsigned)orbits_most, (unsigned)strokes, (unsigned)sum);
}

void measure_start(void)
{
    static char *args[] = { "doom", "-iwad", "doom1.wad", NULL };

    myargc = 3;
    myargv = args;
    singletics = true;
    D_DoomMain();
    screenblocks = 11;          /* the whole screen, no status bar */
    R_SetViewSize(screenblocks, 0);
    printf("started: zone %d of %d in use\n", (int)Z_ZoneSize() - Z_FreeMemory(), (int)Z_ZoneSize());
}

void measure_demo(int d)
{
    static char name[] = "demo1";

    name[4] = (char)('0' + d);
    if (advancedemo) measure_frame();                   /* the title sequence's own next step first: it would put in its demo */
    begin();
    G_DeferedPlayDemo(name);
    const uint32_t a = measure_us();
    measure_frame();
    const uint32_t load = measure_us() - a;
    while (demoplayback) measure_frame();
    end("demo", d, load);
}

void measure_level(int m, int tics)
{
    if (advancedemo) measure_frame();
    begin();
    G_DeferedInitNew(sk_hard, 1, m);
    const uint32_t a = measure_us();
    measure_frame();
    const uint32_t load = measure_us() - a;
    while (tics--) measure_frame();
    end("level", m, load);
}
