/*
 * The programs beside the clock, by name (../../../common/boot/programs.h): the game that lies in the flash and those on
 * the server or the gamepad's card (roms.h). The menu's GAMES, @NAME and the way there (main.c) know them only from here,
 * so a new game is there with its file on the server.
 */
#pragma once

#include <stdbool.h>

void shelf_flash(const char *name, const char *title);  /* what lies in the flash, at the start; "": none */
bool shelf_here(const char *name);          /* in the flash: it starts at once */
bool shelf_there(const char *name);         /* in the flash, or on the server, if that answers */
bool shelf_coming(void);                    /* the server's list isn't here yet, but may come */
bool shelf_whole(const char *name);         /* too large to lie beside the clock: over it, by the boot loader */
const char *shelf_title(const char *name);  /* for people */
/* The next one that is there, round and round; from "": the first. "": none */
const char *shelf_next(const char *from, int dir);
