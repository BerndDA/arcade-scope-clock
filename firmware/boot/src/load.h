/*
 * A program from the USB stick on the SIDKick, else from the clock's server (controller/tools/serve.py) into the flash, by its name: the clock, a game into its
 * place, and then the clock stays, or what is too large for that over both. The server's list, games.txt, has each as
 * firmware/NAME with its SHA-256 and its title.
 * First everything is looked for, for a large one the clock, too: without it there would be no way back. Until then
 * nothing is erased, and it returns why not. From then on it tries again until it is done, also after a power cut.
 * A game's first sector is erased first and written last, after the check: until then there is none, and the clock
 * starts, after a power cut, too, or when it doesn't work for a minute and a half.
 * The LED: blinks slowly while it looks for the network and the server, fast while it loads and writes, two short
 * flashes and a pause when it has to try again.
 */
#pragma once

#include "boot.h"

enum boot_failed load(const char *name, bool stay);   /* stay: there is nothing else to start: never give up */
