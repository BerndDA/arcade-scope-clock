/*
 * SID TUNES: .sid files from the server (@server, make serve) played by the shared C64
 * emulator (firmware/common/c64), drawn by the clock's Sound scene
 * (firmware/common/scope/sound.c). Left/right pick the tune, fire the next
 * song in it. Without the SID board nothing sounds yet: the picture comes
 * from the register writes and an envelope model.
 */
#pragma once

#include <stdint.h>

#include "game.h"
#include "menu.h"
#include "scope.h"

void tunes_enter(void);    /* the scene starts: the current tune from its start */
void tunes_leave(void);    /* silent, the emulator stopped */
/* Every frame: the input, then the play calls that are due by now */
void tunes_update(struct scope_input in);
void tunes_draw(struct scope_dl *dl, float dt);
extern const struct menu_app tunes_menu;    /* its own menu: which tunes */
/* Only server/tunes' own, or HVSC's, too (the start); kept in the notes (notes.h) */
bool tunes_classics(void);
void tunes_choose(bool classics);
/* Percent of core 0 in the emulator since the last call (for the statistics) */
int tunes_load(void);
