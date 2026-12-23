/* The game's own memory behind the battery (2 KB: best times, cups won). It comes from the clock and goes back there,
 * for the server: ../../common/boot/carry.h, ../../controller/src/system/times.h */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SAVE_BYTES 2048

void saves_begin(void);                        /* once at the start, before the game: is there what the clock left? */
void saves_load(uint8_t sram[SAVE_BYTES]);     /* that, else zeros */
void saves_frame(const uint8_t sram[SAVE_BYTES]);   /* each frame: a second after its last change it is kept for the clock */
bool saves_done(void);                         /* nothing waits for that */
void saves_stats(void);
