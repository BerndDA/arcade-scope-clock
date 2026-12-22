/*
 * Doom's sprites and the switches' panels as polylines, for doomlines.c. Tracing pixels takes time and 700 KB, so it is
 * done before: on the Mac when a sprite is first seen, for the Pico by firmware/doom's tools, into its flash.
 * GPL-2.0-or-later, as Doom.
 *
 * A sprite (little-endian): i16 width, height, left and top offset, as Doom's patch_t; u16 where each size begins and
 * the end; for each column the rows it fills, u8 from and to (0 0: nothing); then a size: u16 where its second and its
 * third set begin (from its start), the sets: outline, borders of the lighter parts, of the lightest. The weapons have
 * one size, for all. A panel: i16 x, y, width, height in its texture, u16 bytes, then one set.
 * A point: three bytes, x and y in half pixels, plus 2; the third has their upper bits and DOOMTRACE_LAST.
 */
#pragma once

#include <stdint.h>

/* The sizes: a pixel in picture units; doomlines.c takes the nearest */
#define DOOMTRACE_LEVELS 10
#define DOOMTRACE_SIZES { 0.05f, 0.0333f, 0.0222f, 0.0148f, 0.0099f, 0.0066f, 0.0044f, 0.0029f, 0.0020f, 0.0013f }
#define DOOMTRACE_LAST 0x10     /* a polyline's last point */

const uint8_t *doomtrace_sprite(int k);     /* k: from firstspritelump */
const uint8_t *doomtrace_panel(int tex);    /* NULL: no switch */
/* The tracer itself (doomtrace.c): malloc'd */
const uint8_t *doomtrace_make_sprite(int k, int *size);
const uint8_t *doomtrace_make_panel(int tex, int *size);
/* The lines that meet at vertex i of the level: link[first[i]] to link[first[i + 1] - 1] */
void doomlines_links(const uint16_t **first, const uint16_t **link);
