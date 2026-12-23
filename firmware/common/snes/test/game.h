/* The run the tests and the Pico's measurement share: through the menus into the first race, driving */
#pragma once
#include <stdint.h>

static inline uint16_t keys(int n)
{
	uint16_t k = 0;
	if ((n >= 420 && n < 1560 && (n - 420) % 90 < 8) || n >= 1960) k |= 0x8000;   /* B */
	if (n >= 485 && n < 490) k |= 0x0800;                                        /* up */
	if (n > 2300 && n % 50 < 12) k |= 0x0200;                                    /* left */
	return k;
}
