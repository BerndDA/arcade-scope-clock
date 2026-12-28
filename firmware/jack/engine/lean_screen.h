/* Between lean_files.cpp and lean_screen.cpp. GPL-2.0-or-later, as FITD */
#pragma once

#include <stdint.h>

/* A file of the game's data and its size; NULL: none */
const void *lean_data(const char *name, int index, uint32_t *size);
/* The number of a picture (320 x 200) among all, 0: the file is something else */
int lean_picture(const char *name, int index);
void jack_put(void *screen, int picture);
