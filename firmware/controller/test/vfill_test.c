/*
 * Host test of vfill.c against stream.c: a video ring with an octant lit puts out the same pins
 * (eight steps for one) and DAC words as the display list's circle; half the steps the same
 * picture; the sweep out and back, the DAC words one orbit ahead; a line's place; a new frame
 * only at a sweep's start.
 */
#include <stdio.h>
#include <string.h>

#include "vfill.h"

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint8_t pin(const uint32_t *orbit, int step) { return (uint8_t)(orbit[step / 4] >> (8 * (step % 4))); }

static const struct vframe *now;
static int calls;
static const struct vframe *frame(void *ctx) { (void)ctx; calls++; return now; }

#define N 8
static uint8_t bits[2][VF_BYTES];
static uint32_t pins[4 * N * VF_PIN_WORDS], spi[4 * N * STREAM_SPI_WORDS];

int main(void)
{
	const struct stream_cfg cfg = {53, 0, 32768, 31949, 65536, 60402, 0};   /* as calibrated on the board */
	struct vfill v;

	/* Ring i: octant i lit */
	struct vframe f = {N, VF_STEPS, false, 0.9f, 1.0f, 1.0f, bits[0], 0.0f, 0.0f, VF_EDGE_NONE, 0.0f, 0.0f};
	for (int i = 0; i < N; i++) memset(bits[0] + i * VF_STEPS / 8 + i * 8, 0xFF, 8);
	/* The same in half the steps */
	struct vframe h = f;
	h.steps = VF_STEPS / 2;
	h.bits = bits[1];
	for (int i = 0; i < N; i++) memset(bits[1] + i * VF_STEPS / 16 + i * 4, 0xFF, 4);

	struct stream ref;
	stream_init(&ref, &cfg, NULL, NULL);
	for (int half = 0; half < 2; half++) {
		now = half ? &h : &f;
		calls = 0;
		vfill_init(&v, frame, NULL);
		vfill(&v, &cfg, pins, spi, 2 * N + 1);
		CHECK(calls == 2, "%d sweeps in %d orbits", calls, 2 * N + 1);
		for (int i = 0; i < VF_STEPS; i++) CHECK(!(pin(pins, i) & PIN_BLANK), "the first orbit is lit at %d", i);
		for (int o = 1; o <= 2 * N; o++) {
			int ring = o <= N ? o - 1 : 2 * N - o;
			float r = 0.9f * ((float)ring + 0.5f) / N;
			uint16_t code = (uint16_t)(r / SCOPE_SIZE_FULL * 65535.0f + 0.5f);
			struct stream_orbit c = {code, code, 2048, 2048, SCOPE_MUX_COS, (uint8_t)(1 << ring), 0};
			uint32_t wp[STREAM_PIN_WORDS], ws[STREAM_SPI_WORDS];
			stream_trim(&cfg, &c);
			stream_orbit_pins(&ref, &c, false, wp);
			stream_orbit_spi(&c, ws);
			int bad = 0;
			for (int s = 0; s < VF_STEPS; s++) bad += pin(pins + o * VF_PIN_WORDS, s) != pin(wp, s * STREAM_STEPS / VF_STEPS);
			CHECK(!bad, "orbit %d (ring %d, half %d): %d steps differ from the circle", o, ring, half, bad);
			CHECK(!memcmp(spi + (o - 1) * STREAM_SPI_WORDS, ws, sizeof ws), "orbit %d: DAC words", o - 1);
		}
	}

	/* Lines: the first at the top, each where the display list would put it */
	struct vframe l = {N, VF_STEPS, true, 0.9f, 0.8f, 0.01f, bits[0], 0.0f, 0.0f, VF_EDGE_NONE, 0.0f, 0.0f};
	now = &l;
	vfill_init(&v, frame, NULL);
	vfill(&v, &cfg, pins, spi, N);
	int before = 5000;
	for (int i = 0; i < N; i++) {
		int py = (int)(spi[i * STREAM_SPI_WORDS + 3] >> 9 & 0xFFF);
		float y = 0.8f * (1.0f - (2.0f * (float)i + 1.0f) / N);
		struct stream_orbit c = {0, 0, 2048, (uint16_t)((y + 1.0f) / 2.0f * 4095.0f + 0.5f), SCOPE_MUX_COS, 0, 0};
		stream_trim(&cfg, &c);
		CHECK(py == c.py, "line %d at %d, not %d", i, py, c.py);
		CHECK(i == 0 || py > before, "line %d isn't below the one before", i);   /* inverted: lower is larger */
		before = py;
	}

	/* A new frame waits for the sweep's end; none: dark */
	now = &f;
	vfill_init(&v, frame, NULL);
	vfill(&v, &cfg, pins, spi, 3);
	now = NULL;
	vfill(&v, &cfg, pins, spi, 2 * N);
	int lit = 0;
	for (int s = 0; s < VF_STEPS; s++) lit += !!(pin(pins + 8 * VF_PIN_WORDS, s) & PIN_BLANK);
	CHECK(lit == VF_STEPS / 8, "the old frame stopped early (%d steps lit)", lit);
	for (int s = 0; s < VF_STEPS; s++) CHECK(!(pin(pins + (2 * N - 1) * VF_PIN_WORDS, s) & PIN_BLANK), "lit without a frame at %d", s);

	/* The screen's edge after a sweep: dark and lit in turn, each dark orbit already with the next one's
	 * DAC words; the last one with those of the picture's first */
	for (int rect = 0; rect < 2; rect++) {
		const int parts = rect ? 6 : 1, extra = 2 * parts + 1;
		static const struct stream_cfg plain = {53, 0, 0, 0, 0, 0, 0};
		struct vframe e = l;
		e.edge = rect ? VF_EDGE_RECT : VF_EDGE_ROUND;
		e.ex = rect ? 0.995f : 0.88f;
		e.ey = rect ? 0.796f : 0.9f;
		now = &e;
		calls = 0;
		vfill_init(&v, frame, NULL);
		vfill(&v, &plain, pins, spi, 2 * N + extra + 1);   /* (an orbit's pins come one later) */
		CHECK(calls == 2, "edge %d: %d sweeps", rect, calls);
		for (int k = 0; k < extra; k++) {
			int n = 0, o = 2 * N + k;
			for (int s = 0; s < VF_STEPS; s++) n += !!(pin(pins + (o + 1) * VF_PIN_WORDS, s) & PIN_BLANK);
			CHECK(n == (k & 1 ? VF_STEPS : 0), "edge %d: orbit %d has %d steps lit", rect, k, n);
			if (!(k & 1)) CHECK(!memcmp(spi + o * STREAM_SPI_WORDS, spi + (k == extra - 1 ? 0 : o + 1) * STREAM_SPI_WORDS, STREAM_SPI_WORDS * 4),
			                    "edge %d: dark orbit %d isn't where the next one is", rect, k);
		}
	}

	printf(fails ? "vfill: %d FAILED\n" : "vfill: ok\n", fails);
	return fails != 0;
}
