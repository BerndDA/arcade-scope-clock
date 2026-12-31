/* The lean engine for the program around it (C, too). GPL-2.0-or-later, as FITD */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void lean_run(const void *data);                /* the game, until it is over */
void lean_demo_start(void);                     /* before lean_run(): the demo */
bool lean_demo_on(void);
bool lean_flight(void);                         /* the frame is one of a flight between two cameras */
void lean_follow(bool on);                      /* the camera behind the one played, or the game's own */
/* The menu's choices, from and to what is kept from one time to the next (its first 64 bytes) */
void lean_options_load(const uint8_t *kept);
void lean_options_keep(uint8_t *kept);
int lean_shapes(int max);                       /* the frame as strokes, by picture_put(): how many */
void lean_keys(int joy, bool click, int key);   /* joy: 1 up, 2 down, 4 left, 8 right; key: 0x1c the inventory, 1 back, 0x1b the menu */
/* For the engine (engine.txt): the menu's own rows, y: the first's; the next from one on; left, right on it */
void lean_option(int row, int y, int chosen);
int lean_next(int row, int by);
void lean_change(int row, int by);
bool lean_elsewhere(int acts);
struct sBody;
int lean_faces(const struct sBody *b);          /* its faces to jackseen.cpp, from renderPointList: how many */
extern bool lean_running;                        /* a step forward is a run, without the double tap */
const int *lean_most(void);                     /* the fullest frame's faces and lines, their points, bodies; left out */
const char *lean_where(void);
/* The sampled sounds as one stream, LEAN_SOUND_HZ, 8 bits, 128 the middle; false: silence. May interrupt the rest */
#define LEAN_SOUND_HZ 14084
bool lean_sound(uint8_t *out, int n);

/* From the program: */
unsigned lean_frame(void);                      /* a frame is there; returns the ticks since the last, 60 a second, at least 1 */
void lean_quit(void);                           /* QUIT in the game's menu */
void lean_demo(void);                           /* DEMO there: the game from its start, by itself (jackdemo.h) */
void lean_stop(const char *why);

#ifdef __cplusplus
}
#endif
