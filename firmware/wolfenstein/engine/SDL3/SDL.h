/*
 * What Wolfenstein's game files use of SDL, without it: a clock, a wait, the names of keys, a surface nobody draws on.
 * The rest of the engine's layers (files, keys, sound, screen) is lean_*.cpp. GPL-2.0, as Intenseflow.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef int16_t Sint16;
typedef uint32_t Uint32;
typedef uint64_t Uint64;
typedef struct { Uint8 r, g, b, a; } SDL_Color;
typedef struct { int w, h, pitch; void *pixels; } SDL_Surface;
typedef struct SDL_Window SDL_Window;
typedef struct { int x, y, w, h; } SDL_Rect;

extern "C" Uint32 SDL_GetTicks(void);           /* ms; Uint32: a 64 bit division each time would cost more */
extern "C" void SDL_Delay(Uint32 ms);           /* also shows the picture, reads the pad */
static inline bool SDL_BlitSurface(SDL_Surface *, const SDL_Rect *, SDL_Surface *, const SDL_Rect *) { return true; }
static inline bool SDL_FillSurfaceRect(SDL_Surface *, const SDL_Rect *, Uint32) { return true; }
static inline void *SDL_GetJoysticks(int *n) { *n = 0; return NULL; }
static inline void SDL_free(void *) {}
static inline bool SDL_Init(int) { return true; }
static inline void SDL_Quit(void) {}
static inline const char *SDL_GetError(void) { return ""; }
bool lean_message(const char *s);
static inline bool SDL_ShowSimpleMessageBox(int, const char *, const char *s, SDL_Window *) { return lean_message(s); }
enum { SDL_INIT_VIDEO, SDL_INIT_AUDIO, SDL_INIT_JOYSTICK, SDL_MESSAGEBOX_ERROR };
#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON_MASK(x) (1u << ((x) - 1))

#include "SDL_keys.h"
