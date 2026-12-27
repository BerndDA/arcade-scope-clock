/*
 * The game's files as the Pico reads them, in place from the flash: made on the Mac by ../tools/pack.cpp from the
 * original engine's memory, unpacked, without the pictures' pixels (only the fonts' widths, the sprites as traces).
 * Everything by offsets from the start, 4-aligned; 0: not there. GPL-2.0, as Intenseflow.
 */
#pragma once

#include <stdint.h>

#define DATA_MAGIC 0x314C4657u          /* "WFL1" */
#define DATA_DIGIS 64
#define DATA_MAPS  60

typedef struct { uint32_t at, size; } part_t;
typedef struct {
    uint32_t magic, size, layout, digis;
    uint32_t pictable;                  /* NUMPICS */
    uint32_t gr[NUMCHUNKS];             /* fonts, texts, demos */
    part_t audio[NUMSNDCHUNKS];         /* AdLib's sounds and songs, as id_ca.cpp has them in memory */
    part_t digi[DATA_DIGIS];            /* 8 bits, unsigned, 7042 a second */
    uint32_t trace[NUMSPRITES_LOGICAL]; /* wolftrace.h */
    uint32_t map[DATA_MAPS][MAPPLANES]; /* 64 x 64 words: runs, u16 count, u16 value */
} data_t;
