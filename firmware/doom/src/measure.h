/* What Doom's engine costs: measure.c. GPL-2.0-or-later */
#pragma once

#include <stdint.h>

void measure_start(void);       /* Doom itself, to its title */
/* The game's demo d, or episode 1's level m with nobody at the keys, a frame a tic; prints a line */
void measure_demo(int d);
void measure_level(int m, int tics);
void measure_frame(void);       /* one: a tic, its view, its strokes */
/* The platform's: its clock, in microseconds; the frame's strokes: how many, and their orbits */
uint32_t measure_us(void);
int measure_strokes(int *orbits);
