/*
 * A SNES game from the server into the flash, beside the running clock, where the last one was: the clock has the Wi-Fi
 * already, the boot loader would have to join it again (6 to 10 s). Doom, which lies over the clock, stays the loader's,
 * and so does a game that didn't work out here.
 * Its first 4 KB are written last, after all else is there and right: until then there is no game, and the clock starts.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define INSTALL_BLOCK 0x10000u                       /* erased and written at once: 0.3 s without interrupts at most */
#define INSTALL_RAM (2 * INSTALL_BLOCK + 0x1000u)    /* what it needs meanwhile */

/* The whole file, size bytes with this crc32; ram: INSTALL_RAM bytes. step(done, of): before each block, and with
 * done = of before the last look. The beam goes on (beam_hold), core 0 has no time for anything else. False: it didn't
 * work, and if it had begun to write, there is no game now */
bool install_game(const char *url, uint32_t size, uint32_t crc, uint8_t *ram, void (*step)(uint32_t done, uint32_t of));
