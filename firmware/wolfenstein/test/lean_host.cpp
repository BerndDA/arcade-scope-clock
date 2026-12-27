/*
 * The lean engine on the Mac: lean_host DATA OUT demo0 .. demo3: every frame of a demo as its strokes, in the form of
 * simulator/tools/wolfenstein/wolf_host.cpp ("all"), which compare.py sets beside the original's;
 * lean_host DATA OUT tour: the way from the title through the menus into a level, by keys, and what is shown.
 * The data is mapped read only, as the flash is. GPL-2.0, as Intenseflow.
 */
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "wl_def.h"
#undef abs
#undef exit
#undef free

#include "wolfscreen.h"
#include "lean_game.h"

extern boolean param_demotest;
static FILE *f;
static int demo = -1, n_frame, most;
static double now;
static bool tour;

extern "C" Uint32 SDL_GetTicks(void) { return (Uint32)(now += 0.01); }
static void keys(void);
extern "C" void SDL_Delay(Uint32 ms) { now += ms; keys(); }
extern "C" void lean_poll(void) { keys(); }

static void end(void)
{
    if (f) fclose(f);
    fprintf(stderr, "%d frames, most strokes %d; faces %d, things %d, covers %d\n", n_frame, most, wolflines_most[0], wolflines_most[1], wolflines_most[2]);
    _Exit(0);
}
extern "C" void lean_quit(void) { printf("quit\n"); end(); _Exit(0); }
extern "C" void lean_stop(const char *why) { printf("stopped: %s\n", why); _Exit(1); }

/* A key every half second, on this way */
static const char *way = "";
static void keys(void)
{
    static double next = 3000;
    static int held;

    if (!tour || now < next) return;
    next = now + 250;
    if (held) { lean_key(held, false); held = 0; return; }
    if (!*way) { printf("the way's end\n"); end(); }
    held = *way == 'n' ? sc_Control : *way == 'e' ? sc_Escape : *way == 'd' ? sc_DownArrow : *way == 'u' ? sc_UpArrow : *way == 'w' ? sc_Space : 0;
    way++;
    if (held) lean_key(held, true);
}

extern "C" void lean_shown(int what)
{
    static doomlines_shape_t s[DOOMLINES_MAX];
    static int last = -9;

    if (!tour && what != LEAN_LEVEL) return;
    const int n = what == LEAN_LEVEL ? wolflines_shapes(s, DOOMLINES_MAX) : wolfscreen_shapes(s, DOOMLINES_MAX);
    if (n > most) most = n;
    if (tour) {
        const int k = what == LEAN_LEVEL ? -5 : n;
        if (k != last) printf("%7.0f ms: %s %d strokes, level %d\n", now, what == LEAN_LEVEL ? "level" : "screen", n, lean_level());
        last = k;
        n_frame++;
        if (now > 200000) end();
        return;
    }
    n_frame++;
    const uint32_t h[4] = { (uint32_t)n_frame, (uint32_t)(n < 0 ? 0 : n), (uint32_t)doomlines_wanted(), 0 };
    fwrite(h, sizeof h, 1, f);
    fwrite(s, sizeof s[0], h[1], f);
}

/* In place of the round of demos (wl_game.cpp's PlayDemo is lean_PlayDemo in this build) */
void PlayDemo(int k);
void wolf_demo(int k) { if (demo >= 0) { PlayDemo(demo); end(); } PlayDemo(k); }

int main(int argc, char **argv)
{
    struct stat st;

    setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc < 4) return 2;
    const int d = open(argv[1], O_RDONLY);
    if (d < 0 || fstat(d, &st)) { perror(argv[1]); return 1; }
    const void *data = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, d, 0);
    if (!strncmp(argv[3], "demo", 4)) demo = atoi(argv[3] + 4);
    else { tour = true; if (argc > 4) way = argv[4]; }
    
    if (demo >= 0) { param_demotest = true; param_nowait = false; }
    if (!tour && !(f = fopen(argv[2], "wb"))) { perror(argv[2]); return 1; }
    doomlines_wide = getenv("WOLFLINES_WIDE") != NULL;
    lean_run(data);
}
