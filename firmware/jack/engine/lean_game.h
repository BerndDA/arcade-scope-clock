/* The lean engine for the program around it (C, too). GPL-2.0-or-later, as FITD */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void lean_run(const void *data);                /* the game, until it is over */
bool lean_flight(void);                         /* the frame is one of a flight between two cameras */
int lean_shapes(int max);                       /* the frame as strokes, by picture_put(): how many */
void lean_keys(int joy, bool click, int key);   /* joy: 1 up, 2 down, 4 left, 8 right; key: 0x1c the inventory, 1 back, 0x1b the menu */
extern bool lean_running;                        /* a step forward is a run, without the double tap */
const int *lean_most(void);                     /* the fullest frame's faces and lines, their points, bodies; left out */
const char *lean_where(void);
/* The sampled sounds as one stream, LEAN_SOUND_HZ, 8 bits, 128 the middle; false: silence. May interrupt the rest */
#define LEAN_SOUND_HZ 14084
bool lean_sound(uint8_t *out, int n);

/* From the program: */
unsigned lean_frame(void);                      /* a frame is there; returns the ticks since the last, 60 a second, at least 1 */
void lean_quit(void);                           /* QUIT in the game's menu */
void lean_stop(const char *why);

#ifdef __cplusplus
}
#endif
