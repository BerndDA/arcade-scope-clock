/*
 * Jack in the Dark to play on the Mac, its view as strokes on the clock: a window with the game's own picture, its
 * sounds from the Mac (no music yet). Arrows, space, Enter for the things he carries, Esc for the menu. JACK_CLOCK: the
 * clock's address (else it is found by broadcast). GPL-2.0-or-later, as FITD.
 */
#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>

#include "jacklines.h"
#include "jackroom.h"
#include "jacksys.h"
extern "C" {
#include "clock.h"
}

extern char JoyD, Click, key;   /* the engine's */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_AudioDeviceID audio;

static void to_clock(uint32_t ms)
{
    static doomlines_shape_t s[DOOMLINES_MAX];
    static uint32_t sent;

    if (!clock_poll(ms) || ms - sent < 27) return;              /* 35 a second, as Doom */
    sent = ms;
    doomlines_wide = clock_wide();                              /* the clock on a scope: 10 x 8 cm */
    const int n = jacklines_shapes(s, DOOMLINES_MAX);
    (clock_wide() ? clock_shapes_wide : clock_shapes)(ms, s, n);
}

unsigned jack_frame(void)
{
    static uint8_t picture[JACK_W * JACK_H * 4];
    static Uint64 next;
    SDL_Event e;

    to_clock((uint32_t)SDL_GetTicks());
    jack_picture(picture);
    SDL_UpdateTexture(texture, NULL, picture, JACK_W * 4);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) exit(0);

    const bool *k = SDL_GetKeyboardState(NULL);
    JoyD = (char)((k[SDL_SCANCODE_UP] ? 1 : 0) | (k[SDL_SCANCODE_DOWN] ? 2 : 0) | (k[SDL_SCANCODE_LEFT] ? 4 : 0) | (k[SDL_SCANCODE_RIGHT] ? 8 : 0));
    Click = k[SDL_SCANCODE_SPACE] ? 1 : 0;
    key = k[SDL_SCANCODE_RETURN] ? 0x1c : k[SDL_SCANCODE_ESCAPE] ? 0x1b : 0;

    const Uint64 now = SDL_GetTicksNS(), tick = SDL_NS_PER_SECOND / 60;     /* the engine's ticks: 60 a second */
    if (next > now) SDL_DelayNS(next - now);
    next = SDL_max(next, now) + tick;
    return 1;
}

void jack_sound(const unsigned char *voc, int size)
{
    static SDL_AudioStream *old[8];
    static int at;

    if (!audio || size < 34 || voc[26] != 1) return;            /* a VOC's block of samples */
    const int n = SDL_min((voc[27] | voc[28] << 8 | voc[29] << 16) - 2, size - 32);
    const SDL_AudioSpec spec = { SDL_AUDIO_U8, 1, 1000000 / (256 - voc[30]) };
    SDL_DestroyAudioStream(old[at]);
    old[at] = SDL_CreateAudioStream(&spec, NULL);
    if (old[at] && SDL_BindAudioStream(audio, old[at])) { SDL_PutAudioStreamData(old[at], voc + 32, n); SDL_FlushAudioStream(old[at]); }
    at = (at + 1) % 8;
}

static void quit(void) { clock_stop(); SDL_Quit(); }

int main(int, char **)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    window = SDL_CreateWindow("Jack in the Dark", 960, 720, SDL_WINDOW_RESIZABLE);
    renderer = SDL_CreateRenderer(window, NULL);
    SDL_SetRenderLogicalPresentation(renderer, 960, 720, SDL_LOGICAL_PRESENTATION_LETTERBOX);    /* 4:3, as on a monitor of 1993 */
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, JACK_W, JACK_H);
    audio = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (clock_start(getenv("JACK_CLOCK")) < 0) fprintf(stderr, "clock: no network, or a bad address in JACK_CLOCK\n");
    atexit(quit);
    if (getenv("JACKLINES_ROOM")) jackroom_orbits = atoi(getenv("JACKLINES_ROOM"));
    jack_run();
    return 0;
}
