/*
 * To the clock's VIDEO scene over Wi-Fi (its protocol: firmware/controller/src/scenes/video.h): Doom's view as
 * shapes, or its screen (menus, title, map) as a picture in lines. As ../../../dosbox/src/scopeclock does it for GTA.
 * GPL-2.0-or-later.
 */
#pragma once

#include <stdint.h>

#include "doomlines.h"

/* address: the clock's, or NULL: found by broadcast */
int clock_start(const char *address);
/* Often: hears and asks the clock. 1: its scene is open, frames are wanted */
int clock_poll(uint32_t ms);
void clock_shapes(uint32_t ms, const doomlines_shape_t *s, int n);
/* 320 x 200 greys, shown 4:3 */
void clock_picture(uint32_t ms, const uint8_t *grey);
/* The clock goes back to its scene */
void clock_stop(void);
