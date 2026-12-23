/*
 * A set of programs from the clock's server (controller/tools/serve.py) into the flash: BOOT_DOOM, or BOOT_CLOCK with
 * Kart. The server's list, games.txt, has them as firmware/DOOM, firmware/CLOCK, firmware/KART, each with its SHA-256.
 * First everything is looked for, for Doom the clock, too: without it there would be no way back. Until then nothing is
 * erased, and it returns why not. From then on it tries again until it is done, also after a power cut.
 * The LED: blinks slowly while it looks for the network and the server, fast while it loads and writes, two short
 * flashes and a pause when it has to try again.
 */
#pragma once

#include "boot.h"

enum boot_failed load(unsigned set, bool stay);   /* stay: there is nothing else to start: never give up */
