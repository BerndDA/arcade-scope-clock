/*
 * The sound of a program of its own that mixes samples (../../../doom, wolfenstein, jack): an interrupt every 5 ms, below all
 * others, asks it for them 15 ms ahead, so a slow frame or a level's loading leaves no hole. They go to our firmware on the
 * SIDKick in 11 bits (SFILE_DAC in ../../../common/snes/sfile.h), which also makes them as loud as the clock was; with an older one, or without its
 * wire back, to its own DAC mode: 8 bits, quieter ones made here. The clock itself has digi_play.h.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* n samples to out; 0: all is silent, then nothing is sent. May interrupt the rest of the program */
typedef int (*samples_mix)(int16_t *out, int n);

void samples_init(void);                        /* instead of sid_bus_init: the SIDKick needs a moment, silent */
void samples_start(uint32_t hz, samples_mix mix);       /* hz: 8000 or more */
void samples_mute(bool on);                     /* instead of sid_bus_mute: the line out, too */
void samples_stats(void);                       /* a line on the console, and from the start again */
