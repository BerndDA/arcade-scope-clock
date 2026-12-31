/* src/pulse.c: no jumps, not too bright, the colours, at most three flashes a second, also from one state to the next at any time */
#include <stdio.h>
#include <stdlib.h>

#include "pulse.h"

#define MUST(x) do { if (!(x)) { printf("pulse: %s (state %d, step %d: %06x)\n", #x, p, i, (unsigned)c); return 1; } } while (0)

int main(void)
{
	struct pulse_led l = { 0 };
	uint32_t was = 0, c = 0;
	int p = 0, i = 0;

	for (; p < 4; p++) {
		int most = 0, least = 255, up = 0, flashes = 0;
		for (i = 0; i < 60 * PULSE_HZ; i++) {
			c = pulse_next(&l, (enum pulse)p);
			int sum = 0;
			for (int k = 0; k < 24; k += 8) {
				const int v = c >> k & 255, step = v - (int)(was >> k & 255);
				MUST(v <= PULSE_MOST);
				MUST(abs(step) <= PULSE_MOST / 4 + 1);
				if (v > sum) sum = v;
			}
			was = c;
			if (i < PULSE_HZ / 2) continue;
			if (sum > most) most = sum;
			if (sum < least) least = sum;
			if (sum > 15 && !up) { up = 1; flashes++; }
			if (sum < 8) up = 0;
		}
		MUST(most >= PULSE_MOST * 3 / 4);       /* (the fading takes a little off a short beat) */
		MUST(flashes <= 3 * 60);
		if (p == PULSE_WAITS) MUST(flashes >= 19 && flashes <= 21 && least > 0 && (c & 255) >= c >> 16);
		if (p == PULSE_WRITES) MUST(flashes >= 59 && flashes <= 121 && least > 0 && c >> 16 > (c & 255));
		if (p == PULSE_DONE) MUST(least == most && (c >> 8 & 255) == (uint32_t)most);
		if (p == PULSE_FAILED) MUST(flashes >= 118 && !(c & 0xFFFF));
	}
	srand(27);
	for (i = 0; i < 1000000; i++) {
		if (!(rand() % 20)) p = rand() % 4;
		else if (p > 3) p = 0;
		c = pulse_next(&l, (enum pulse)p);
		for (int k = 0; k < 24; k += 8) MUST(abs((int)(c >> k & 255) - (int)(was >> k & 255)) <= PULSE_MOST / 4 + 1 && (c >> k & 255) <= PULSE_MOST);
		was = c;
	}
	printf("pulse: waits, writes, done, failed: right\n");
	return 0;
}
