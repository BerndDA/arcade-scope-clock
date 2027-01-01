/*
 * What is seen while the loader fetches a program: its name, a turning coin, a bar and what it is doing. The clock's beam
 * and its loading picture (../../controller/src/output, src/scenes/loading.c), the shapes and letters drawn on the Mac (../tools/pictures.c).
 */
#pragma once

#include <stdint.h>

enum show { SHOW_WIFI, SHOW_LOADS, SHOW_SERVER, SHOW_STICK };

void show_start(const char *name);          /* core 1 and the beam, by the settings: after settings_load() */
void show_name(const char *name);           /* another; seen with the next show() */
void show(enum show what);
/* done of `of` bytes are in the flash, the next mark is at `next`, expected in us */
void show_mark(uint32_t done, uint32_t next, uint32_t of, uint32_t us);
void show_end(void);                        /* the beam dark, for the restart */
