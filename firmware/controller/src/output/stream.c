/*
 * Display list to PIO streams, see stream.h.
 */
#include "stream.h"

#include <stdlib.h>
#include <string.h>

/* On the Pico the refill runs from RAM: from flash it waits on the XIP cache,
 * which Wi-Fi and Bluetooth on core 0 keep filling (slowest refill 600 us
 * instead of 140 us) */
#if PICO_ON_DEVICE
#include "pico.h"
#define RAM_FUNC(f) __not_in_flash_func(f)
#define RAM_DATA    __not_in_flash("stream")
#else
#define RAM_FUNC(f) f
#define RAM_DATA
#endif

/* The fixed signals of a step: the sine square wave, SYNC for the first 2 us,
 * LDAC low for the first 1 us. The cosine's comes with the orbit (cos_bits). */
static uint8_t base_pins(int s)
{
	uint8_t b = 0;

	if (s < STREAM_STEPS / 2) b |= PIN_SIN;
	if (s < 4) b |= PIN_SYNC;
	if (s >= 2) b |= PIN_LDAC;
	return b;
}

uint32_t RAM_FUNC(stream_spi_word)(bool wait, bool size_chip, int nbits, uint32_t data)
{
	return (wait ? SPI_WAIT : 0) | (size_chip ? SPI_SIZE : 0) | (uint32_t)(nbits - 1) << 25 |
	       (data & ((1u << nbits) - 1)) << (25 - nbits);
}

static const struct stream_orbit RAM_DATA dark = {0, 0, 2048, 2048, SCOPE_MUX_ZERO, 0};

/* The cosine square wave's high steps (bit n = step n) for each phase (SCOPE_MUX_PHASE): a quarter
 * orbit plus d steps ahead of the sine, so high where (n + 16 + d) mod 64 < 32. Phase 0: steps
 * 0..15 and 48..63, as always. */
static uint64_t cos_steps[SCOPE_PHASE_STEPS];   /* in RAM: filled by stream_init */

/* Bit 1 (COS_SQ) of each byte for a nibble of four steps */
static const uint32_t RAM_DATA cos_spread[16] = {
	0x00000000, 0x00000002, 0x00000200, 0x00000202, 0x00020000, 0x00020002, 0x00020200, 0x00020202,
	0x02000000, 0x02000002, 0x02000200, 0x02000202, 0x02020000, 0x02020002, 0x02020200, 0x02020202,
};

void stream_init(struct stream *s, const struct stream_cfg *cfg, stream_frame_fn frame, void *ctx)
{
	memset(s, 0, sizeof *s);
	s->cfg = *cfg;
	s->frame = frame;
	s->ctx = ctx;
	for (int w = 0; w < STREAM_PIN_WORDS; w++)
		for (int k = 0; k < 4; k++) s->base_w[w] |= (uint32_t)base_pins(w * 4 + k) << (8 * k);
	for (int d = 0; d < SCOPE_PHASE_STEPS; d++) {
		cos_steps[d] = 0;
		for (int n = 0; n < STREAM_STEPS; n++)
			if ((n + STREAM_STEPS / 4 + d) % STREAM_STEPS < STREAM_STEPS / 2) cos_steps[d] |= (uint64_t)1 << n;
	}
	s->cur = dark;
	s->shown = dark;
	s->last = dark;
}

bool stream_lit(const struct stream_cfg *cfg, uint8_t mux, uint8_t mask, int step)
{
	int j = ((step - cfg->blank_phase) % STREAM_STEPS + STREAM_STEPS) % STREAM_STEPS;

	if (mux != SCOPE_MUX_COS && mask >= 1 && mask <= SCOPE_WIN_MAX) return j >= 48 - mask && j < 48 + mask;
	return mask >> (j / (STREAM_STEPS / 8)) & 1;
}

/* Bit 4 (BLANK) of each byte for a nibble of four steps */
static const uint32_t RAM_DATA spread[16] = {
	0x00000000, 0x00000010, 0x00001000, 0x00001010, 0x00100000, 0x00100010, 0x00101000, 0x00101010,
	0x10000000, 0x10000010, 0x10001000, 0x10001010, 0x10100000, 0x10100010, 0x10101000, 0x10101010,
};

/* The lit steps of an octant mask, or of a line's window (scope.h, SCOPE_WIN_MAX): bit n = step n */
static uint64_t RAM_FUNC(lit_steps)(const struct stream_cfg *cfg, uint8_t mux, uint8_t mask)
{
	uint64_t oct = 0;
	int r = (cfg->blank_phase % STREAM_STEPS + STREAM_STEPS) % STREAM_STEPS;

	if (mux != SCOPE_MUX_COS && mask >= 1 && mask <= SCOPE_WIN_MAX) {
		/* w steps each side of the middle on the way back: phase 270 degrees, step 48 */
		oct = (((uint64_t)1 << (2 * mask)) - 1) << (48 - mask);
	} else {
		for (int o = 0; o < 8; o++)
			if (mask >> o & 1) oct |= (uint64_t)0xFF << (8 * o);
	}
	return r ? oct << r | oct >> (STREAM_STEPS - r) : oct;
}

void RAM_FUNC(stream_orbit_pins)(const struct stream *s, const struct stream_orbit *o, bool changed, uint32_t *pins)
{
	uint32_t mux = (uint32_t)((o->mux & 1 ? PIN_MUX0 : 0) | (o->mux & 2 ? PIN_MUX1 : 0)) * 0x01010101u;
	uint64_t lit = lit_steps(&s->cfg, SCOPE_MUX_SEL(o->mux), o->mask);
	uint64_t cos = cos_steps[SCOPE_MUX_PHASE(o->mux)];   /* its phase: tilted ellipses */

	if (changed && s->cfg.settle > 0) lit &= ~(((uint64_t)1 << s->cfg.settle) - 1);
	for (int w = 0; w < STREAM_PIN_WORDS; w++)
		pins[w] = s->base_w[w] | mux | spread[lit >> (4 * w) & 15] | cos_spread[cos >> (4 * w) & 15];
}

void RAM_FUNC(stream_orbit_spi)(const struct stream_orbit *o, uint32_t *spi)
{
	/* DAC8812: A1 A0 = 01 DAC A (X), 10 DAC B (Y), then 16 bits */
	spi[0] = stream_spi_word(true, true, 18, 1u << 16 | o->sx);
	spi[1] = stream_spi_word(false, true, 18, 2u << 16 | o->sy);
	/* MCP4922: A/B, BUF 0 (the reference drives VREF directly), GA 1 (1x), SHDN 1 (on), 12 bits */
	spi[2] = stream_spi_word(false, false, 16, 0u << 15 | 1u << 13 | 1u << 12 | (o->px & 0xFFF));
	spi[3] = stream_spi_word(false, false, 16, 1u << 15 | 1u << 13 | 1u << 12 | (o->py & 0xFFF));
}

void RAM_FUNC(stream_trim)(const struct stream_cfg *cfg, struct stream_orbit *o)
{
	o->px = (uint16_t)(4095 - (o->px & 0xFFF));
	o->py = (uint16_t)(4095 - (o->py & 0xFFF));
	if (cfg->size) {
		o->sx = (uint16_t)((uint32_t)o->sx * cfg->size >> 16);
		o->sy = (uint16_t)((uint32_t)o->sy * cfg->size >> 16);
	}
	if (cfg->pos) {   /* around the middle, 2047.5: in half codes */
		int32_t dx = 2 * o->px - 4095, dy = 2 * o->py - 4095;
		o->px = (uint16_t)(((int32_t)((int64_t)dx * cfg->pos >> 16) + 4095 + 1) / 2);
		o->py = (uint16_t)(((int32_t)((int64_t)dy * cfg->pos >> 16) + 4095 + 1) / 2);
	}
	if (SCOPE_MUX_SEL(o->mux) != SCOPE_MUX_COS) return;   /* lines: sine on both axes, nothing to match */
	if (cfg->cos_x) o->sx = (uint16_t)((uint32_t)o->sx * cfg->cos_x >> 15);
	if (cfg->cos_y) o->sy = (uint16_t)((uint32_t)o->sy * cfg->cos_y >> 15);
}

/*
 * The position DAC (MCP4922) slews at 0.55 V/us: about 450 codes in a step
 * (0.5 us). A jump longer than the settle time covers would take the start
 * of the next shape with it (a circle drawn once came out open at the top,
 * after the jump from the text at the bottom), so the beam gets a dark
 * orbit at the new place first.
 */
#define SLEW_CODES 450

static bool RAM_FUNC(long_jump)(const struct stream *s, const struct stream_orbit *o)
{
	int dx = abs((int)o->px - (int)s->last.px), dy = abs((int)o->py - (int)s->last.py);
	int settle = s->cfg.settle > 0 ? s->cfg.settle : 0;

	return (dx > dy ? dx : dy) > (settle + 1) * SLEW_CODES;
}

/* The cosine square's step for an orbit whose phase is p (scope_orbit_phase, in sixteenths of a
 * step): first-order sigma-delta, the remainder carried to the next orbit, so the steps average p
 * and the filter (about six orbits long) follows the average */
static void RAM_FUNC(dither)(struct stream *s, struct stream_orbit *o, unsigned p)
{
	unsigned v = p + s->phase_rem;

	o->mux = (uint8_t)(SCOPE_MUX_SEL(o->mux) | (v / SCOPE_PHASE_SUB % SCOPE_PHASE_STEPS) << 2);
	s->phase_rem = v % SCOPE_PHASE_SUB;
}

/* The orbit after the current one, from the list */
static struct stream_orbit RAM_FUNC(next_orbit)(struct stream *s)
{
	for (int tries = 0; tries < 2; tries++) {
		/* A shape lit on one pass in every: left out on the others, staggered
		 * by its place in the list, so they don't all go dark on the same pass */
		while (s->dl && s->item < s->dl->n && s->rep == 0 && s->dl->items[s->item].every > 1 &&
		       (s->frames + (uint32_t)s->item) % s->dl->items[s->item].every != 0)
			s->item++;
		if (s->dl && s->item < s->dl->n) {
			const struct scope_orbit *it = &s->dl->items[s->item];
			struct stream_orbit o = {it->sx, it->sy, it->px, it->py, it->mux, it->mask};

			stream_trim(&s->cfg, &o);   /* py without the phase bits */
			dither(s, &o, scope_orbit_phase(it));
			if (!s->moved && long_jump(s, &o)) {   /* dark, there; the shape on the next */
				s->moved = true;
				o.mask = 0;
				s->last = o;
				return o;
			}
			s->moved = false;
			s->last = o;

			if (++s->rep >= (it->orbits ? it->orbits : 1)) {
				s->rep = 0;
				s->item++;
			}
			return o;
		}
		/* End of the list (or none yet): the next one */
		s->dl = s->frame ? s->frame(s->ctx) : 0;
		s->item = 0;
		s->rep = 0;
		s->frames++;
	}
	s->last = dark;
	return dark;   /* still nothing to show */
}

static bool RAM_FUNC(same_dacs)(const struct stream_orbit *a, const struct stream_orbit *b)
{
	return a->sx == b->sx && a->sy == b->sy && a->px == b->px && a->py == b->py && SCOPE_MUX_SEL(a->mux) == SCOPE_MUX_SEL(b->mux);
}

void RAM_FUNC(stream_fill)(struct stream *s, uint32_t *pins, uint32_t *spi, int n)
{
	for (int i = 0; i < n; i++) {
		struct stream_orbit next = next_orbit(s);

		stream_orbit_pins(s, &s->cur, !same_dacs(&s->cur, &s->shown), pins + i * STREAM_PIN_WORDS);
		stream_orbit_spi(&next, spi + i * STREAM_SPI_WORDS);
		s->shown = s->cur;
		s->cur = next;
	}
}
