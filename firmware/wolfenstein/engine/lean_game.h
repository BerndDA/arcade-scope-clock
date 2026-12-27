/* Wolfenstein's lean engine and what it wants from its platform (../src/main.c; ../test on the Mac). GPL-2.0, as Intenseflow */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void lean_run(const void *data);                /* the game; it ends in lean_quit() or lean_stop() */
void lean_key(int key, bool down);              /* an SDLK_ (SDL3/SDL.h) */
int lean_sound(uint8_t *out, int n);            /* the next samples, LEAN_SOUND_HZ, 128 the middle; 0: all is silent. May interrupt the rest */
int lean_level(void);                           /* 1 to 10; 0: no game */
#define LEAN_SOUND_HZ 14084                     /* twice that of the game's own sounds */

/* The platform's */
void lean_shown(int what);                      /* the engine has something new to show: a level's frame, or another screen (enum) */
void lean_poll(void);                           /* it asks for the keys: lean_key() */
void lean_quit(void) __attribute__((noreturn));
void lean_stop(const char *why) __attribute__((noreturn));
enum { LEAN_LEVEL, LEAN_SCREEN };

#ifdef __cplusplus
}
#endif
