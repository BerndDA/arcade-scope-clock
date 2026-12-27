/* SNES TUNES: songs of the SNES (.spc, from the server, @server) by its own sound program on this Pico (../../../common/snes/
 * stune.c), the sound from the SIDKick, which is the SNES' sound chip meanwhile (../../../sidkick; sid_bus_snes).
 * Left/right the song, A the next game. Each plays as long as its file says, fades out, and the next one follows */
#pragma once

#include "mode.h"

extern const struct mode snes_tunes_mode;
/* The songs in the list's order, or at random (the start). Chosen in the scene's menu, kept in the notes (notes.h) */
bool snes_tunes_in_order(void);
void snes_tunes_order(bool in_order);
void snes_tunes_choose(int i);           /* the one to begin with */
