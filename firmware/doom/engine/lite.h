/* Our side of the engine: what the platform (the Pico, or the Mac for the test) gives it. GPL-2.0-or-later */
#pragma once

#include <stdint.h>

extern const uint8_t *lite_wad;                 /* tools/cutwad.py's file */
void *lite_zone(int *size);                     /* the memory for Doom's zone, once */
void lite_fail(const char *message) __attribute__((noreturn));      /* I_Error */
void lite_quit(void);                           /* I_Quit: the end of a demo asked for by -playdemo, or Quit in the menu */

#define LITE_SOUND_HZ 11025
/* The sounds' next n samples (lite_sound.c); false: silence. (0 or 1: doomtype.h's boolean isn't known here) */
unsigned int lite_sound_mix(uint8_t *out, int n);

/* A level as tools/cutwad.py lays it out in the flash, in the lump of its name (E1M1): what never changes, as the
   engine has it in memory. Its pointers into the walls, sides and sectors count on lite_pool's address */
typedef struct {
    uint32_t magic, pool;                       /* LITE_LEVEL, lite_pool */
    uint32_t vertexes, segs, subsectors, nodes, lines, sides, sectors;          /* how many */
    uint32_t at_vertexes, at_segs, at_subsectors, at_nodes, at_first, at_link, at_sectors;      /* from this struct's start */
} lite_level_t;
#define LITE_LEVEL 0x4c564c31                   /* "1LVL" */
/* of a sector: the lines round it, the middle and the blocks they span (P_GroupLines) */
typedef struct { const uint32_t *lines; int32_t n, x, y, box[4]; } lite_sector_t;
