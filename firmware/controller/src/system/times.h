/*
 * What the games' cartridges keep with a battery, 2 KB each: Super Mario Kart's best times, F-Zero's records, Super Mario World's three games. On the
 * server and on the gamepad's card (/state/kart, /state/fzero, /state/mworld, these bytes and how new they are), as the games themselves have no Wi-Fi: this gets them, hands
 * them over (../../../common/boot/carry.h) and sends on what comes back. Not in the flash. Without both they stay
 * in the RAM, until a power cut.
 */
#pragma once

#include <stdbool.h>

#include "carry.h"

void times_take(void);      /* at the very start: what the games left */
void times_poll(void);      /* from the main loop, beside the other fetches */
bool times_ready(int game); /* CARRY_KART, CARRY_FZERO, CARRY_MWORLD: its own are here, or can't be had now */
void times_hand(void);      /* right before the restart into a game: all, else the others' would be lost */
