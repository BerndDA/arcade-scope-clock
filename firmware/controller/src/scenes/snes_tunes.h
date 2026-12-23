/* SNES TUNES: songs of the SNES (.spc, from the server, @server, or make snes-tunes) by its own sound program on this Pico (../../../common/snes/
 * stune.c), the sound from the SIDKick, which is the SNES' sound chip meanwhile (../../../sidkick; sid_bus_snes).
 * Left/right the song, A the next game. Each plays as long as its file says, fades out, and the next one follows */
#pragma once

#include "mode.h"

extern const struct mode snes_tunes_mode;
/* In the flash: */
int snes_tunes_count(void);
/* A song's title and its game's name as in the files (up to 32 characters each, not ended); false: no such song */
bool snes_tunes_name(int i, const char **title, const char **game);
void snes_tunes_choose(int i);           /* the one to begin with; the server's, too */
