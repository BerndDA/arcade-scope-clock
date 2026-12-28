/*
 * Wolfenstein 3D without a window, for still.js: wolf_host OUT WHAT [x,y,degrees ...] -- <Intenseflow's own arguments>
 * WHAT: frames of a level or a demo, N[,N...] or "all" (without the pictures); "demo2:..." of the game's own demo 0 to 3;
 * "sheet": the walls' pictures and the sprites' traces as text, a line each: name, page in VSWAP, then x1 y1 x2 y2 ...
 * "screens": title, menus and a level's end, one after the other (SCREENS); "pictures": the menus' pictures as pixels.
 * With places: the player is put at each in turn, after frame N (tiles; 0 east, 90 north). Writes at each: u32 frame,
 * u32 shapes, u32 shapes wanted, u32 microseconds, the shapes (20 bytes each) and the game's own picture (640 x 400,
 * 4 bytes a pixel: B G R 0). The clock is ours, so it runs as fast as it can. GPL-2.0, as Intenseflow.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "wl_def.h"
#undef abs

#include "wolfscreen.h"
#include "wolfart.h"
#include "wolftrace.h"

void engine_ThreeDRefresh(void);
int wolf_main(int argc, char **argv);
void NewViewSize(int width);

/* The engine is built with these in place of SDL's */
static double now;
extern "C" Uint64 wolf_ticks(void) { return (Uint64)(now += 0.01); }
extern "C" void wolf_delay(Uint32 ms) { now += ms; }
static void shown(void);
extern "C" bool wolf_present(SDL_Renderer *r) { (void)r; shown(); return true; }  /* (else it waits as for a screen) */
void wolf_ack(void) {}          /* "Press a key": nobody there */

static FILE *f;
static char *frames;
static bool all, screens;
static long next_frame;
static int n_frame, demo, n_places, at_place;
static char **places;

static void done(void);
static void write_out(void)
{
    static doomlines_shape_t s[DOOMLINES_MAX];
    struct timespec a, b;
    uint32_t h[4] = { (uint32_t)n_frame };

    clock_gettime(CLOCK_MONOTONIC, &a);
    const int n = screens ? wolfscreen_shapes(s, DOOMLINES_MAX) : wolflines_shapes(s, DOOMLINES_MAX);
    h[1] = n < 0 ? 0 : (uint32_t)n;
    clock_gettime(CLOCK_MONOTONIC, &b);
    h[2] = (uint32_t)doomlines_wanted();
    h[3] = (uint32_t)((b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000);
    fwrite(h, sizeof h, 1, f);
    fwrite(s, sizeof s[0], h[1], f);
    if (all) return;
    for (int y = 0; y < 400; y++) for (int x = 0; x < 640; x++) {
        const SDL_Color c = gamepal[((const uint8_t *)screenBuffer->pixels)[y * screenBuffer->pitch + x]];
        const uint8_t p[4] = { c.b, c.g, c.r, 0 };
        fwrite(p, 4, 1, f);
    }
}

static void done(void) { fclose(f); fprintf(stderr, "faces %d, things %d, covers %d\n", wolflines_most[0], wolflines_most[1], wolflines_most[2]); _Exit(0); }

/* In place of the engine's round of demos: the one asked for, then the end */
void PlayDemo(int k);
void wolf_demo(int k) { (void)k; PlayDemo(demo); done(); }

static void sheet(void)
{
    for (int tile = 1; tile <= 101; tile++) for (int across = 0; across < 2; across++) {
        const int8_t (*l)[4];
        const int n = wolflines_art(tile, across, &l);

        if (n) fprintf(f, "wall %d", tile == 100 ? PMSpriteStart - 8 + across : tile == 101 ? PMSpriteStart - 4 + across : 2 * (tile - 1) + across);
        for (int i = 0; i < n; i++) fprintf(f, " %d %d %d %d", l[i][0], l[i][1], l[i][2], l[i][3]);
        if (n) fprintf(f, "\n");
    }
    for (int k = 0; k < NUMSPRITES_LOGICAL; k++) {
        const uint8_t *t = wolftrace_sprite(k);

        if (!t) continue;
        const uint8_t *h = t + WOLFTRACE_HEAD + 2, *from = t + (h[0] | h[1] << 8), *end = t + (h[2] | h[3] << 8);
        fprintf(f, "%s %d", k >= SPR_KNIFEREADY ? "weapon" : "sprite", PMSpriteStart + gamelayout->sprmap[k]);
        if (k >= SPR_KNIFEREADY) {
            int8_t l[80][4];
            const int n = wolflines_weapon((k - SPR_KNIFEREADY) / 5, (k - SPR_KNIFEREADY) % 5, l, 80);

            for (int i = 0; i < n; i++) fprintf(f, " %d %d %d %d", l[i][0], l[i][1], l[i][2], l[i][3]);
            fprintf(f, "\n");
            continue;
        }
        if (wolfart_thing(k, 0)) {
            float l[4];

            for (int j = 0; j < 2; j++) for (int i = 0; wolfart_line(wolfart_thing(k, j), &i, l);) fprintf(f, " %g %g %g %g", (double)l[0], (double)l[1], (double)l[2], (double)l[3]);
            fprintf(f, "\n");
            continue;
        }
        for (const uint8_t *p = from + 4; p < end;) for (bool last = false, first = true; !last; p += 3, first = false) {
            const float x = (float)((p[0] | (p[2] & 3) << 8) - 2) / 2.0f, y = (float)((p[1] | (p[2] & 12) << 6) - 2) / 2.0f;

            last = p[2] & WOLFTRACE_LAST;
            if (first) fprintf(f, " %g %g", (double)x, (double)y);
            else if (last) fprintf(f, " %g %g", (double)x, (double)y);
            else fprintf(f, " %g %g %g %g", (double)x, (double)y, (double)x, (double)y);
        }
        fprintf(f, "\n");
    }
}

/* The screens, in the order of still.js */
void DrawMainMenu(void); void DrawNewEpisode(void); void DrawNewGame(void); void DrawSoundMenu(void); void DrawCtlScreen(void); void DrawLoadSaveScreen(int save);
extern CP_iteminfo MainItems, NewItems;
static double until;            /* a level's end runs by itself: written at these times */
static int ends;

static void shown(void)
{
    static time_t since;

    if (!until || now < until || (ends && time(NULL) < since + 3)) return;     /* (its sounds take their real time) */
    since = time(NULL);
    write_out();
    if (++ends == 2) done();
    until = now + 2000;
    for (const bool down : { true, false }) {                   /* a key: the numbers at once */
        SDL_Event e = {};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = SDL_SCANCODE_SPACE; e.key.key = SDLK_SPACE; e.key.down = down;
        SDL_PushEvent(&e);
    }
}

static void all_screens(void)
{
    const auto snap = [] { VL_SetPalette(gamepal, false); write_out(); n_frame++; };

    screens = true;
    n_frame = 0;
    wolfscreen_level();
    CA_CacheScreen(TITLEPIC); snap();
    CA_CacheScreen(CREDITSPIC); snap();
    VWB_Bar(0, 0, 320, 200, 0x82); CA_CacheGrChunk(PG13PIC); VWB_DrawPic(216, 110, PG13PIC); snap();
    DrawHighScores(); snap();
    SetupControlPanel();
    DrawMainMenu(); DrawMenuGun(&MainItems); snap();
    DrawNewEpisode(); snap();
    DrawNewGame(); DrawMenuGun(&NewItems); snap();
    DrawSoundMenu(); snap();
    DrawCtlScreen(); snap();
    DrawLoadSaveScreen(0); snap();
    DrawMainMenu(); Message("Are you sure you want\nto quit this great game?"); snap();
    CleanupControlPanel();
    VWB_Bar(0, 0, 320, 200, 0); LatchDrawPic(16, 64, PAUSEDPIC); snap();
    VWB_Bar(0, 0, 320, 160, 0x7f); LatchDrawPicScaledCoord((screenWidth - scaleFactor * 224) / 16, (screenHeight - scaleFactor * (STATUSLINES + 48)) / 2, GETPSYCHEDPIC); snap();
    gamestate.TimeCount = 63 * 70;
    gamestate.killtotal = 20; gamestate.killcount = 17; gamestate.secrettotal = 4; gamestate.secretcount = 1; gamestate.treasuretotal = gamestate.treasurecount = 9;
    until = now + 1500;
    LevelCompleted();
}

/* The menus' pictures, for the strokes drawn after them: u32 number, width, height, then B G R 0 */
static void pictures(void)
{
    for (int k = STARTPICS; k < TILE8; k++) {
        const pictabletype p = pictable[k - STARTPICS];
        const uint32_t h[3] = { (uint32_t)k, (uint32_t)p.width, (uint32_t)p.height };

        if (p.width < 8 || p.height < 8 || p.width > 320 || p.height > 200) continue;
        CA_CacheGrChunk(k);
        if (!grsegs[k]) continue;
        fwrite(h, sizeof h, 1, f);
        for (int y = 0; y < p.height; y++) for (int x = 0; x < p.width; x++) {
            const SDL_Color c = gamepal[grsegs[k][(y + (x & 3) * p.height) * (p.width >> 2) + (x >> 2)]];
            const uint8_t b[4] = { c.b, c.g, c.r, 0 };
            fwrite(b, 4, 1, f);
        }
    }
}

void ThreeDRefresh(void)
{
    if (!strcmp(frames, "pictures")) { pictures(); done(); }
    if (!strcmp(frames, "screens")) { all_screens(); done(); }
    wolfscreen_level();
    if (!strcmp(frames, "sheet")) { sheet(); done(); }
    if (viewsize != 21) NewViewSize(21);
    n_frame++;
    if (!all && n_frame < next_frame) { engine_ThreeDRefresh(); return; }
    if (n_places) {
        float x, y, d;

        if (at_place == n_places) done();
        if (sscanf(places[at_place++], "%f,%f,%f", &x, &y, &d) == 3) {
            player->x = (fixed)(x * 65536.0f); player->y = (fixed)(y * 65536.0f);
            player->tilex = (word)x; player->tiley = (word)y;
            player->angle = (short)d;
        }
    }
    engine_ThreeDRefresh();
    write_out();
    if (all || n_places) return;
    frames = strchr(frames, ',');
    if (!frames) done();
    next_frame = strtol(++frames, NULL, 10);
}

int main(int argc, char **argv)
{
    int own = 1;

    while (own < argc && strcmp(argv[own], "--")) own++;
    if (own < 3 || own == argc || !(f = fopen(argv[1], "wb"))) { fprintf(stderr, "usage: wolf_host OUT WHAT [x,y,degrees ...] -- ...\n"); return 2; }
    frames = argv[2];
    if (!strncmp(frames, "demo", 4)) { demo = atoi(frames + 4); frames = strchr(frames, ':') + 1; }
    all = !strcmp(frames, "all");
    next_frame = strtol(frames, NULL, 10);
    places = argv + 3;
    n_places = own - 3;
    doomlines_wide = getenv("WOLFLINES_WIDE") != NULL;
    if (getenv("WOLFLINES_STONES")) wolflines_stones = atoi(getenv("WOLFLINES_STONES"));
    if (getenv("WOLFLINES_DETAIL")) wolflines_detail = atoi(getenv("WOLFLINES_DETAIL")) % WOLFLINES_DETAILS;
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    setenv("SDL_RENDER_DRIVER", "software", 1);
    argv[own] = argv[0];
    return wolf_main(argc - own, argv + own);
}
