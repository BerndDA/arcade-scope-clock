/*
 * From one of the game's cameras to the next in a flight instead of a cut: the room's drawings in space (made beforehand
 * by jackfly_make.cpp), figures and things by the engine itself, seen by a camera of our own; the game waits meanwhile.
 * Also the Pico's (firmware/jack). Float only. GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stdint.h>

/* All in the game's units, the three rooms in one space: x to the shop's back is less, y down is more */
#define FLY_CAMERAS 8
#define FLY_MAGIC 0x31594c46                    /* "FLY1" */
struct fly_camera { int16_t at[3], angle[3], focal[3]; };
/* What hides: a box. away: the sides of its room it is on (1 x less, 2 x more, 4 z less, 8 z more, 16 the shop's front):
   it is not there for an eye beyond */
struct fly_box { int16_t a[3], b[3]; uint8_t room, away; };
enum { FLY_LINE, FLY_ROUND, FLY_EDGE };
/* A line from a to b; round: an ellipse round a, b its radii at the picture's x and y; an edge: of a box, only if one of its two
   faces is seen (side: 1 and 2: their directions, 4 always, from 8 on the axis along it). too: a bit for each camera whose
   drawing shows it, too. A round one with a side lies on a wall across that axis */
#define FLY_WHOLE 2048                          /* strokes of the rooms as one, at most */
#define FLY_BRIGHT 128                          /* in side: brighter than the room */
struct fly_stroke { int16_t a[3], b[3]; uint8_t kind, too, box, side; };
struct fly_data {
    uint32_t magic;
    uint16_t boxes, from[FLY_CAMERAS + 3];      /* the strokes of each camera's drawing, the boxes' edges, the rooms' floors */
    uint16_t whole[3];                          /* the rooms as one: from which on in the numbers; 0 the shop, 1 the store room */
    uint16_t none[3];
    fly_camera cameras[FLY_CAMERAS];
    int16_t rooms[4][4];                        /* a room's inside: x from, to, z from, to */
    /* fly_box[boxes], fly_stroke[from's last], uint16_t[whole's last]: numbers of strokes */
};
#define FLY_FRONT (-1450)                       /* x: the shop's front from inside is less */

/* From the program around it: the data (NULL: no flights); which camera's picture is shown, -1: another picture */
const fly_data *jackfly_data(void);
int jackroom_camera(void);

/* A frame of the game is there: if it is another camera's than the last, the flight to it, each of its pictures by
   frame(), which returns the ticks it took; ticks: those of the frame before. The ticks for the game if one was made: the frame itself isn't there any more; else 0 */
unsigned jackfly(unsigned (*frame)(void), unsigned ticks);
bool jackfly_on(void);                          /* frame() is one of a flight */
/* In the shop and the store room our own camera instead, which follows the one played (the game's switch on unseen) */
extern bool jackfly_follow;
bool jackfly_follows(void);                     /* it does, for the frame that is being drawn */
/* For jacklines.cpp: the room's strokes in a flight; false: there is none */
bool jackfly_room(void);

/* On the Mac: the data, and its size */
const fly_data *jackfly_make(uint32_t *size);
