/*
 * The clock's files in the flash (../common/store): tunes, ROMs, games, comics, in one area below the settings.
 * They come from the Mac over USB while the clock runs (tools/store.py: make put, ls, rm, tunes, giana, ...).
 * The kinds, before the slash in a name: "tunes/", "gameboy/", "vectrex/" (cartridges), "bios/vectrex",
 * "games/giana", "games/bubble", "games/frogger", "games/boulder" and "games/thrust" (a C64's state), "comics/comics" (a pack),
 * "spc/" (the SNES' songs of one game, an album: ../common/snes/salbum.h).
 */
#pragma once

#include "store.h"

/* From here up to the settings' sector: 2.67 MB. The firmware must end below it (make build checks, with the
 * same number). Moved, the files have to be loaded again */
#define STORE_OFFSET (0x150000u)
#define STORE_SIZE (0x2AC000u)

void files_init(void);     /* first at the start, before anything looks for a file. Uses the modes' shared RAM */
void files_list(void);     /* @files */
void files_upload(void);   /* @upload, from tools/store.py: returns when it is over. The scene waits meanwhile */
