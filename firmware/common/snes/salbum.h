/* Songs of one game (.spc, stune.h) in one file: they have the same program and mostly the same samples, so each block of
 * 256 bytes is in there once: the 29 of Donkey Kong Country take 0.33 instead of 1.9 MB. Made by
 * ../../controller/tools/spc_album.py. No platform code
 *
 *   "SNESALB1", songs (u16), blocks (u16), where the blocks begin (u32); then for each song 960 bytes:
 *   the .spc's first 256 bytes, the chip's 128 registers, the 64 bytes under the boot ROM, 256 blocks' numbers (u16) */
#pragma once
#include "stune.h"

int salbum_songs(const uint8_t *album, size_t size);                    /* 0: not such a file */
const uint8_t *salbum_head(const uint8_t *album, int song);              /* the .spc's first 256 bytes; one of its songs only */
bool salbum_load(struct stune *s, const uint8_t *album, size_t size, int song, uint8_t *ram);   /* as stune_load */
