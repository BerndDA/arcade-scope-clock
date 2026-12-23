/*
 * Super Mario Kart's best times: the 2 KB its cartridge keeps with a battery. On the server (/state/kart, just these
 * bytes), as Kart itself has no Wi-Fi: this gets them, hands them over (../../../common/boot/carry.h) and sends on what
 * comes back. Not in the flash. Without the server they stay in the RAM, until a power cut.
 */
#pragma once

#include <stdbool.h>

void times_take(void);      /* at the very start: what Kart left */
void times_poll(void);      /* from the main loop, beside the other fetches */
bool times_ready(void);     /* they are here, or can't be had now */
void times_hand(void);      /* right before the restart into Kart */
