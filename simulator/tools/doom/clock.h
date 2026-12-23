/*
 * To the clock's VIDEO scene over Wi-Fi (its protocol: firmware/controller/src/scenes/video.h): Doom's view as
 * shapes, or its screen (menus, title, map) as a picture in lines. As ../../../dosbox/src/scopeclock does it for GTA.
 * GPL-2.0-or-later.
 */
#pragma once

#include <stdint.h>

#include "doomlines.h"

/* How long after it was made a frame is shown, 40 ms: as VICE, for games. Shorter: less lag, but a late packet's
   frame is lost. Set before clock_start */
extern int clock_delay;
/* The clock's own statistics once a second, as text (NULL: none) */
extern void (*clock_says)(const char *text);
/* address: the clock's, or NULL: found by broadcast */
int clock_start(const char *address);
/* Often: hears and asks the clock. 1: its scene is open, frames are wanted */
int clock_poll(uint32_t ms);
void clock_shapes(uint32_t ms, const doomlines_shape_t *s, int n);
/* What its firmware takes besides, by its answers: writes to its SID; samples with
   shapes; shapes for a scope's 10 x 8 cm (it is set to one) */
int clock_sid(void);
int clock_pcm(void);
int clock_wide(void);
void clock_shapes_wide(uint32_t ms, const doomlines_shape_t *s, int n);
/* A write to its SID (at 1 MHz), us after ms, a frame's time; in order. clock_sound: they go out, every frame, also
   without one (the clock is silent when none come). chip: 6581 or 8580 */
void clock_write(uint32_t ms, uint32_t us, uint8_t reg, uint8_t val);
void clock_sound(uint32_t ms, int chip);
/* Or samples, unsigned 8 bits, mono, at most 1400: first, the first one's number in the stream, shown at ms. A packet
   should bring the last one's again */
void clock_samples(uint32_t ms, uint32_t first, const uint8_t *s, int n, uint32_t hz);
/* 320 x 200 greys, shown 4:3 */
void clock_picture(uint32_t ms, const uint8_t *grey);
/* The clock goes back to its scene */
void clock_stop(void);
