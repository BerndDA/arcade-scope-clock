/* A gamepad for smk_play: the clock's (firmware/odroid-go-gamepad), or any that SDL knows the buttons of */
#pragma once

#include <stdbool.h>
#include <SDL.h>

/* After SDL_Init with SDL_INIT_GAMECONTROLLER */
void pad_event(const SDL_Event *e);
/* The SNES pad's buttons, a bit each: B Y Select Start up down left right A X L R. race: the clock's pad has too few,
 * so while driving they mean something else than in the menus; item: there is one to use */
unsigned pad_buttons(bool race, bool item);
