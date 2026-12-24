/* The way back (sback.h): packets whole, begun in the middle, with bytes lost, wrong or strange ones between */
#include <stdio.h>

#include "../sback.h"

static uint32_t seed = 7;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

static int run(int fault, int n, int *right, int *wrong)
{
	struct sback_rx rx = { .n = 0 };
	struct sback got;
	int faults = 0;

	*right = *wrong = 0;
	for (int k = 0; k < n; k++) {
		uint8_t b[SBACK_SIZE];
		/* each packet tells its number four times */
		const uint32_t v = rnd();
		const struct sback s = { v & 1, (uint8_t)(v % 101), v, (uint16_t)(v * 3), (uint16_t)(v * 5), (uint16_t)(v * 7) };
		sback_pack(b, &s);
		const bool hit = fault && rnd() % 4 == 0;
		const uint32_t at = rnd() % SBACK_SIZE;
		faults += hit;
		for (uint32_t i = 0; i < SBACK_SIZE; i++) {
			if (!k && fault == 4 && i < 9) continue;        /* listening begins in the middle */
			if (hit && i == at && fault == 1) continue;
			if (hit && i == at && fault == 3) for (uint32_t z = rnd() % 40; z; z--) if (sback_heard(&rx, rnd() & 1 ? SBACK_HEAD : (uint8_t)rnd(), &got)) ++*wrong;
			if (!sback_heard(&rx, hit && i == at && fault == 2 ? b[i] ^ (uint8_t)(1u << rnd() % 8) : b[i], &got)) continue;
			if (got.on == s.on && got.busy == s.busy && got.up_ms == s.up_ms && got.gaps == s.gaps && got.lost == s.lost && got.late == s.late) ++*right;
			else ++*wrong;
		}
	}
	return faults;
}

int main(void)
{
	static const char *const what[5] = { "as sent", "bytes lost", "bits wrong", "strange bytes between", "begun in the middle" };
	int fail = 0;

	for (int f = 0; f < 5; f++) {
		const int n = 100000;
		int right, wrong;
		const int faults = run(f == 4 ? 4 : f, n, &right, &wrong);
		printf("the way back, %s: %d of %d packets, %d wrong\n", what[f], right, n, wrong);
		if (f == 0 && (right != n || wrong)) fail = 1;
		if (f == 4 && right < n * 3 / 5) fail = 1;
		/* a byte's sum lets one of 256 broken ones through, at most */
		if (wrong * 200 > faults || right < n / 2) fail = 1;
	}
	return fail;
}
