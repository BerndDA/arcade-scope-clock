/*
 * Doom to play on the Mac, its view as strokes on the clock: a window with the game, the sound from the Mac.
 * DOOM_CLOCK: the clock's address (else it is found by broadcast). What has no strokes (the end of a level, the
 * help) comes as a picture; DOOM_PICTURE set: everything. GPL-2.0-or-later, as Doom.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include <SDL.h>

#include "doomgeneric.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "m_menu.h"
#include "r_local.h"

#include "clock.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static unsigned short keys[64];
static unsigned put, got;

static unsigned char doom_key(SDL_Keycode k)
{
    static const struct { SDL_Keycode sdl; unsigned char doom; } map[] = {
        { SDLK_RETURN, KEY_ENTER }, { SDLK_ESCAPE, KEY_ESCAPE }, { SDLK_TAB, KEY_TAB }, { SDLK_BACKSPACE, KEY_BACKSPACE },
        { SDLK_LEFT, KEY_LEFTARROW }, { SDLK_RIGHT, KEY_RIGHTARROW }, { SDLK_UP, KEY_UPARROW }, { SDLK_DOWN, KEY_DOWNARROW },
        { SDLK_LCTRL, KEY_FIRE }, { SDLK_RCTRL, KEY_FIRE }, { SDLK_SPACE, KEY_USE }, { SDLK_LSHIFT, KEY_RSHIFT }, { SDLK_RSHIFT, KEY_RSHIFT },
        { SDLK_LALT, KEY_LALT }, { SDLK_RALT, KEY_LALT }, { SDLK_COMMA, KEY_STRAFE_L }, { SDLK_PERIOD, KEY_STRAFE_R },
        { SDLK_PAUSE, KEY_PAUSE }, { SDLK_EQUALS, KEY_EQUALS }, { SDLK_MINUS, KEY_MINUS },
    };

    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) if (map[i].sdl == k) return map[i].doom;
    if (k >= SDLK_F1 && k <= SDLK_F10) return (unsigned char)(KEY_F1 + (k - SDLK_F1));
    return k < 128 ? (unsigned char)tolower((int)k) : 0;
}

static void key(int down, unsigned char k)
{
    if (k && put - got < 64) keys[put++ % 64] = (unsigned short)(down << 8 | k);
}

int DG_GetKey(int *pressed, unsigned char *k)
{
    if (got == put) return 0;
    *pressed = keys[got % 64] >> 8;
    *k = (unsigned char)keys[got++ % 64];
    return 1;
}

static void quit(void) { clock_stop(); SDL_Quit(); }

void DG_Init(void)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) < 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); exit(1); }
    window = SDL_CreateWindow("Doom", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 720, SDL_WINDOW_RESIZABLE);
    renderer = SDL_CreateRenderer(window, -1, 0);
    SDL_RenderSetLogicalSize(renderer, 960, 720);               /* 4:3, as on a monitor of 1993 */
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, DOOMGENERIC_RESX, DOOMGENERIC_RESY);
    if (clock_start(getenv("DOOM_CLOCK")) < 0) fprintf(stderr, "clock: no network, or a bad address in DOOM_CLOCK\n");
    atexit(quit);
}

static void to_clock(uint32_t ms)
{
    static uint32_t sent;
    static int tic = -1;

    if (!clock_poll(ms)) return;
    /* once a tic: Doom draws oftener while it waits, and as it melts from one screen to the next */
    if (ms - sent < (gametic == tic ? 28u : 10u)) return;
    sent = ms;
    tic = gametic;
    static doomlines_shape_t s[DOOMLINES_MAX];
    const int n = getenv("DOOM_PICTURE") ? -1 : doomlines_frame(s, DOOMLINES_MAX);

    if (n >= 0) {
        clock_shapes(ms, s, n);
    } else {
        static uint8_t grey[320 * 200];

        for (int y = 0; y < 200; y++) for (int x = 0; x < 320; x++) {
            const uint32_t c = DG_ScreenBuffer[(2 * y * DOOMGENERIC_RESX) + 2 * x];
            grey[y * 320 + x] = (uint8_t)(((c >> 16 & 255) * 77 + (c >> 8 & 255) * 150 + (c & 255) * 29) >> 8);
        }
        clock_picture(ms, grey);
    }
}

void DG_DrawFrame(void)
{
    SDL_Event e;

    to_clock(SDL_GetTicks());
    SDL_UpdateTexture(texture, NULL, DG_ScreenBuffer, DOOMGENERIC_RESX * 4);
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) exit(0);
        if ((e.type == SDL_KEYDOWN && !e.key.repeat) || e.type == SDL_KEYUP) key(e.type == SDL_KEYDOWN, doom_key(e.key.keysym.sym));
    }
}

void DG_SleepMs(uint32_t ms) { SDL_Delay(ms); }
uint32_t DG_GetTicksMs(void) { return SDL_GetTicks(); }
void DG_SetWindowTitle(const char *t) { if (window) SDL_SetWindowTitle(window, t); }

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    doomgeneric_Create(argc, argv);
    if (screenblocks < 10) {                                    /* a smaller view has no strokes at its sides */
        screenblocks = 10;
        R_SetViewSize(screenblocks, 0);
    }
    for (;;) doomgeneric_Tick();
}
