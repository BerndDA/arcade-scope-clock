/*
 * The game's sprites as polylines, for wolflines.cpp: traced from their pixels when first seen; for a Pico it would be
 * done beforehand, as Doom's are. GPL-2.0, as Intenseflow.
 *
 * As ../doom/doomtrace.h has them, for 64 x 64 pixels: for each column the rows it fills, u8 from and to (0 0: nothing);
 * u16 where each size begins and the end; a size: u16 where its second and its third set begin (from its start), the
 * sets: outline, borders of the lighter parts, of the lightest. A point: three bytes, x and y in half pixels, plus 2;
 * the third has their upper bits and WOLFTRACE_LAST.
 */
#pragma once

#include <stdint.h>

/* The sizes: a pixel in picture units; wolflines.cpp takes the nearest */
#define WOLFTRACE_LEVELS 8
#define WOLFTRACE_SIZES { 0.0500f, 0.0333f, 0.0222f, 0.0148f, 0.0099f, 0.0066f, 0.0044f, 0.0029f }
#define WOLFTRACE_LAST 0x10     /* a polyline's last point */
#define WOLFTRACE_HEAD 128      /* the columns' bytes */

const uint8_t *wolftrace_sprite(int shape);     /* SPR_...; NULL: this version of the game doesn't have it */
