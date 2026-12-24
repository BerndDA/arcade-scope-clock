/* The game's sound for the clock's SID: what it writes to its sound chip in our console, by smksid.c
 * (simulator/tools/mario-kart) as register writes, each with its time. No platform code */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"

/* A write due at us; the times never go back */
typedef void (*sound_out)(uint32_t us, uint8_t reg, uint8_t val);

void sound_start(struct console *c, sound_out out);   /* after each con_reset */
/* Before each con_frame: the time at which this frame's sound begins. play false: silent */
void sound_frame(struct console *c, uint32_t us, bool play);
/* After it: the ticks up to its end */
void sound_end(struct console *c);
/* SOUND=SNES: the viewer's page listens in from now on, and needs all of the sound RAM */
void sound_again(void);
