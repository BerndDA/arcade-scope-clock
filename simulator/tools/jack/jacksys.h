/*
 * Jack in the Dark's screen without a graphics card: what the engine (FITD, unchanged) wants from the machine. It
 * keeps the frame's polygons for jacklines.cpp, and which of them is seen at each point; that also makes the game's
 * own picture, for the stills and the window. No SDL here: jack_host.cpp or jack_play.cpp bring time and keys.
 * GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stdint.h>

#include <vector>

/* The buffer: the game's 320 x 200, this many times finer */
#define JACK_FINE 2
#define JACK_W (320 * JACK_FINE)
#define JACK_H (200 * JACK_FINE)

enum { JACK_LINE, JACK_POLY, JACK_BALL };
struct jack_point { float x, y, z; };           /* the game's pixels; z: from the eye, larger is farther */
struct jack_prim {
    uint8_t kind, color, material;
    uint8_t body;                               /* which figure or thing it belongs to, in the order drawn */
    uint16_t n;
    uint32_t first;                             /* its points in jack_points */
    float size;                                 /* a ball's radius */
};

/* The frame so far: a primitive's number + 1 at each point of jack_ids, 0: the background, or what hides behind it */
extern std::vector<jack_prim> jack_prims;
extern std::vector<jack_point> jack_points;
extern uint16_t jack_ids[JACK_H][JACK_W];
extern int jack_bodies;
/* The picture behind them, as indices, the text over them (0: none) and the palette shown */
extern unsigned char physicalScreen[320 * 200];
extern uint8_t jack_palette[256][3];
/* What in the room can hide something, one bit a mask (the game's: a figure in front of it is drawn over it) */
extern uint32_t jack_masks[320 * 200];

/* The game's own picture of this frame, B G R 0, JACK_W x JACK_H */
void jack_picture(uint8_t *out);

/* For the program around it: a frame is there (keys go into JoyD, Click, key now); returns the ticks that passed, 1 or
   more (60 a second) */
unsigned jack_frame(void);
/* A sound of the game: a VOC file's data */
void jack_sound(const unsigned char *voc, int size);
/* Runs the game, from the folder with its files */
void jack_run(void);
