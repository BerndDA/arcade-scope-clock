/*
 * What the games keep, 2 KB each: Super Mario Kart's best times, F-Zero's records, Super Mario World's three games, and
 * whatever another hands over (../../../common/boot/saves.h). On the USB stick (keep.h), the server and the gamepad's card as /state/<name>,
 * these bytes and how new they are, as the games themselves have no Wi-Fi: this gets them, hands them over
 * (../../../common/boot/carry.h) and sends on what comes back. By the program's name, nobody has a list. Not in the
 * flash. Without any of them they stay in the RAM, until a power cut.
 */
#pragma once

#include <stdbool.h>

#include "carry.h"

void times_take(void);      /* at the very start: what the games left */
void times_poll(void);      /* from the main loop, beside the other fetches */
/* This program is about to start: its own is fetched. There is room for three; one that is stored already makes room */
void times_want(const char *program);
void times_likely(const char *program); /* it may be the next: the same, but only if nothing is lost for it */
bool times_ready(const char *program);  /* its own is here, or there is none, or it can't be had now */
bool times_want_stick(void);            /* there is something to do on the USB stick */
void times_hand(void);      /* right before the restart into a game: all, else what isn't stored yet would be lost */
