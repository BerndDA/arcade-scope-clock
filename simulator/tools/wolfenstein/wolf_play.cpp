/*
 * Wolfenstein 3D to play on the Mac, its view as strokes on the clock: Intenseflow in its window, with its sound. What
 * has no strokes (the story at an episode's end) comes to the clock as a picture in lines. WOLF_CLOCK: the clock's
 * address (else it is found by broadcast); WOLF_PICTURE set: everything as a picture. GPL-2.0, as Intenseflow.
 */
#include <stdio.h>
#include <stdlib.h>

#include "wl_def.h"
#undef abs

#include "wolfscreen.h"
extern "C" {
#include "clock.h"
}

void engine_ThreeDRefresh(void);
int wolf_main(int argc, char **argv);

static bool level;              /* the engine is drawing a level's frame */

void ThreeDRefresh(void)
{
    wolfscreen_level();
    level = true;
    engine_ThreeDRefresh();
    level = false;
}

/* every: ms between two frames at least */
static void to_clock(uint32_t ms, uint32_t every)
{
    static doomlines_shape_t other[DOOMLINES_MAX];
    static uint32_t sent;

    if (!clock_poll(ms) || ms - sent < every) return;
    sent = ms;
    if (!getenv("WOLF_PICTURE")) {
        static doomlines_shape_t s[DOOMLINES_MAX];
        static int n;
        const auto send = clock_wide() ? clock_shapes_wide : clock_shapes;

        doomlines_wide = clock_wide();                          /* the clock on a scope: 10 x 8 cm */
        const int now = level ? wolflines_shapes(s, DOOMLINES_MAX) : wolfscreen_shapes(other, DOOMLINES_MAX);

        if (level) n = now;
        if (level || now == -2) { send(ms, s, n); return; }     /* (dying: the level's last frame stays) */
        if (now >= 0) { if (now) send(ms, other, now); return; }    /* (faded out: the picture before stays) */
    }
    static uint8_t grey[320 * 200];
    const SDL_PixelFormatDetails *f = SDL_GetPixelFormatDetails(screen->format);
    const SDL_Palette *pal = SDL_GetSurfacePalette(screen);

    for (int y = 0; f && y < 200; y++) for (int x = 0; x < 320; x++) {
        const uint8_t *p = (const uint8_t *)screen->pixels + (y * screen->h / 200) * screen->pitch + (x * screen->w / 320) * f->bytes_per_pixel;
        Uint32 v = 0;
        Uint8 r, g, b;

        memcpy(&v, p, f->bytes_per_pixel);
        SDL_GetRGB(v, f, pal, &r, &g, &b);
        grey[y * 320 + x] = (uint8_t)((r * 77 + g * 150 + b * 29) >> 8);
    }
    clock_picture(ms, grey);
}

/* The engine's window gets its frame here (id_vl.cpp is built with this in place of SDL's) */
extern "C" bool wolf_present(SDL_Renderer *r)
{
    to_clock((uint32_t)SDL_GetTicks(), 27);                     /* 35 a second, as Doom: more would be cut short */
    return SDL_RenderPresent(r);
}

/* And these in place of SDL's: while the engine waits it shows nothing new, but the clock wants its picture again */
extern "C" bool wolf_wait(SDL_Event *e)
{
    while (!SDL_WaitEventTimeout(e, 50)) to_clock((uint32_t)SDL_GetTicks(), 100);
    return true;
}

extern "C" void wolf_delay(Uint32 ms)
{
    const Uint64 end = SDL_GetTicks() + ms;

    if (SDL_IsMainThread()) {
        to_clock((uint32_t)SDL_GetTicks(), 100);
        while (SDL_GetTicks() + 50 < end) { SDL_Delay(50); to_clock((uint32_t)SDL_GetTicks(), 100); }
    }
    if (SDL_GetTicks() < end) SDL_Delay((Uint32)(end - SDL_GetTicks()));
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (clock_start(getenv("WOLF_CLOCK")) < 0) fprintf(stderr, "clock: no network, or a bad address in WOLF_CLOCK\n");
    atexit(clock_stop);
    if (getenv("WOLFLINES_STONES")) wolflines_stones = atoi(getenv("WOLFLINES_STONES"));
    if (getenv("WOLFLINES_DETAIL")) wolflines_detail = atoi(getenv("WOLFLINES_DETAIL")) % WOLFLINES_DETAILS;
    return wolf_main(argc, argv);
}
