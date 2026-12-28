/*
 * A set of programs from the clock's server (controller/tools/serve.py) into the flash: BOOT_DOOM, or BOOT_CLOCK with
 * Kart; or a game alone into Kart's place, BOOT_KART, BOOT_FZERO, BOOT_MWORLD, BOOT_WOLF or BOOT_JACK, the clock stays. The server's list, games.txt, has them as firmware/DOOM, firmware/CLOCK, firmware/KART, firmware/FZERO, firmware/MWORLD, firmware/WOLF, each with its SHA-256.
 * First everything is looked for, for Doom the clock, too: without it there would be no way back. Until then nothing is
 * erased, and it returns why not. From then on it tries again until it is done, also after a power cut.
 * A game's first sector is erased first and written last, after the check: until then there is none, and the clock
 * starts, after a power cut, too, or when it doesn't work for a minute and a half.
 * The LED: blinks slowly while it looks for the network and the server, fast while it loads and writes, two short
 * flashes and a pause when it has to try again.
 */
#pragma once

#include "boot.h"

enum boot_failed load(unsigned set, bool stay);   /* stay: there is nothing else to start: never give up */
