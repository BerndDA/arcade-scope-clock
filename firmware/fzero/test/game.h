/* The run the measurement on the Pico and the Mac's share: into the first race of a Grand Prix, driving */
#pragma once
#include <stdint.h>

static inline uint16_t keys(int n)
{
	uint16_t k = 0;
	if (n >= 600 && n < 608) k |= 0x1000;                                  /* START */
	if ((n >= 720 && n < 1028 && (n - 720) % 100 < 8) || n >= 1100) k |= 0x8000;   /* B */
	if (n > 1900 && n % 60 < 22) k |= 0x0100;                             /* right */
	return k;
}
