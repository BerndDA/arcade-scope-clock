/* The game's own memory behind the battery (2 KB: best times, cups won), kept in the flash */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SAVE_BYTES 2048

void saves_begin(void);                        /* once at the start, before the game: finds the newest, erases the older ones */
void saves_load(uint8_t sram[SAVE_BYTES]);     /* the newest, else zeros */
void saves_frame(const uint8_t sram[SAVE_BYTES]);   /* each frame: a second after its last change it is written */
bool saves_done(void);                         /* nothing waits to be written */
void saves_stats(void);
