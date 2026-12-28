/*
 * What a program keeps from one time to the next, 2 KB: it comes from the clock and goes back there, for the server and
 * the gamepad's card (carry.h, ../../controller/src/system/times.h), as /state/<name>, by the target's name in CMake
 * without "scope_". A program builds saves.c, calls these and is done: neither the clock nor the server has to know it.
 * The SNES games give their cartridge's battery memory, another its own struct, padded to SAVE_BYTES; zeros: nothing yet.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SAVE_BYTES 2048

void saves_begin(void);                        /* once at the start, before the game: is there what the clock left? */
void saves_load(uint8_t sram[SAVE_BYTES]);     /* that, else zeros */
void saves_frame(const uint8_t sram[SAVE_BYTES]);   /* each frame: a second after its last change it is kept for the clock */
bool saves_done(void);                         /* nothing waits for that */
void saves_stats(void);
