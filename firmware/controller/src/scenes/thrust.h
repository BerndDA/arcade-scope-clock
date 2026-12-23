/*
 * THRUST: the C64 game on the shared C64 emulator (firmware/common/thrust), its sound on the SID board. Its picture
 * is the C64's screen as it is, as lines (firmware/common/c64/c64pic.h), not drawn as strokes. The game isn't here:
 * make thrust makes the state of a C64 at its title for the server (make serve), from your own disk image.
 */
#pragma once

#include <stdbool.h>

#include "mode.h"

bool thrust_there(void);
bool thrust_playing(void);             /* its picture is on, and has the display lists' memory: no lists now */
/* The title, which plays by itself. As a demo it is silent until a button */
extern const struct mode thrust_mode;
