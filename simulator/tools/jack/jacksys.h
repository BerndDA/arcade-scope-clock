/*
 * Jack in the Dark's screen without a graphics card: what the engine (FITD, unchanged) wants from the machine. It
 * gives the frame's polygons to jackseen.cpp, and makes the game's own picture of them, for the stills and the window. No SDL here: jack_host.cpp or jack_play.cpp bring time and keys.
 * GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stdint.h>

#include "jackseen.h"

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
extern void (*jack_record)(void);               /* after each: the keys for the next of the engine's frames are there */
/* A sound of the game: a VOC file's data */
void jack_sound(const unsigned char *voc, int size);
/* Runs the game, from the folder with its files */
void jack_run(void);
