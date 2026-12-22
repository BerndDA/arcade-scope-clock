/* Our side of the engine: what the platform (the Pico, or the Mac for the test) gives it. GPL-2.0-or-later */
#pragma once

#include <stdint.h>

extern const uint8_t *lite_wad;                 /* tools/cutwad.py's file */
void *lite_zone(int *size);                     /* the memory for Doom's zone, once */
void lite_fail(const char *message) __attribute__((noreturn));      /* I_Error */
void lite_quit(void);                           /* I_Quit: the end of a demo asked for by -playdemo, or Quit in the menu */
