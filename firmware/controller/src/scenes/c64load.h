/* A C64 game's state from the server (roms.h) into the shared RAM behind its scene's parts, for GIANA SISTERS,
 * BUBBLE BOBBLE, FROGGER, BOULDER DASH and THRUST. It stays there: every new game starts from it */
#pragma once

#include "c64.h"
#include "scope.h"

void c64_load_game(const char *name, unsigned parts);   /* parts: the mode's (mode.h) */
/* Every frame until it is here: then the state, else NULL. extra: bytes behind its RAM (the C64's ROMs) */
const struct c64_state *c64_load_poll(uint32_t extra);
void c64_load_draw(struct scope_dl *dl, const char *title);
