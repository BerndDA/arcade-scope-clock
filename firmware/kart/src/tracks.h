/* The game's tracks, traced on the Mac (tools/tracks.c), in the flash; by the number the game has at $7E0124 */
#pragma once
#ifndef SMK_VERTS
#error "build it with -DSMK_LINES=300 -DSMK_VERTS=1800, as every file here: the tracks take no more"
#endif
#include "smklines.h"
#define KART_TRACKS 20
extern const struct smk_track kart_tracks[KART_TRACKS];
