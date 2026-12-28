/*
 * The lines of the picture behind the figures: by hand (jackart.cpp), or traced (jacktrace.cpp). GPL-2.0-or-later.
 */
#pragma once

#include <stdint.h>

struct jack_mark { int round; float a, b, c, d; };      /* a line from a, b to c, d; or an ellipse round a, b, its radii c, d */

/* Those of the picture now shown: how many. (On the Pico: firmware/jack/engine/lean_screen.cpp) */
int jackroom(const jack_mark **m);
/* Those of any picture: 320 x 200 indices, its palette, masks as jacktrace() takes them. They stay */
int jackroom_marks(const uint8_t *picture, const uint8_t *pal, const uint32_t *masks, const jack_mark **m);
/* The orbits for a traced picture's lines, at most */
extern int jackroom_orbits;
