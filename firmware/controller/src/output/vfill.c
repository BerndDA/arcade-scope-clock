/*
 * Video frame to PIO streams, see vfill.h.
 */
#include "vfill.h"

#include <stdint.h>
#include <string.h>

/* From RAM on the Pico, as stream.c */
#if PICO_ON_DEVICE
#include "pico.h"
#define RAM_FUNC(f) __not_in_flash_func(f)
#define RAM_DATA    __not_in_flash("vfill_tables")
#else
#define RAM_FUNC(f) f
#define RAM_DATA
#endif

#define SUB (VF_STEPS / STREAM_STEPS)   /* steps in one of the display list's */

/* Bit 4 (BLANK) of each byte for a nibble of four steps */
static const uint32_t RAM_DATA spread[16] = {
	0x00000000, 0x00000010, 0x00001000, 0x00001010, 0x00100000, 0x00100010, 0x00101000, 0x00101010,
	0x10000000, 0x10000010, 0x10001000, 0x10001010, 0x10100000, 0x10100010, 0x10101000, 0x10101010,
};
static const uint8_t RAM_DATA twice[4] = {0, 3, 12, 15};
static const struct stream_orbit RAM_DATA dark = {0, 0, 2048, 2048, SCOPE_MUX_COS, 0xFF, 0};

void vfill_init(struct vfill *v, vfill_frame_fn frame, void *ctx)
{
	memset(v, 0, sizeof *v);
	v->frame = frame;
	v->ctx = ctx;
	/* The fixed signals as stream.c's base_pins: the square waves (cosine leads), SYNC for the
	 * first 2 us, LDAC low for the first 1 us; mux COS is 0 */
	for (int s = 0; s < VF_STEPS; s++) {
		uint8_t p = 0;
		if (s < VF_STEPS / 2) p |= PIN_SIN;
		if (s < VF_STEPS / 4 || s >= VF_STEPS * 3 / 4) p |= PIN_COS;
		if (s < 4 * SUB) p |= PIN_SYNC;
		if (s >= 2 * SUB) p |= PIN_LDAC;
		v->base_w[s / 4] |= (uint32_t)p << (8 * (s % 4));
	}
}

static uint16_t RAM_FUNC(size_code)(float a)
{
	float c = a / SCOPE_SIZE_FULL * 65535.0f + 0.5f;

	return (uint16_t)(c < 0.0f ? 0.0f : c > 65535.0f ? 65535.0f : c);
}

static uint16_t RAM_FUNC(centre_code)(float v)   /* as the display list's positions */
{
	float c = (v + 1.0f) * 2047.5f + 0.5f;

	return (uint16_t)(c < 0.0f ? 0.0f : c > 4095.0f ? 4095.0f : c);
}

/* The edge's parts: the middle and the size, X in halves of ex. The circle, then the rectangle's */
static const int8_t RAM_DATA parts[7][4] = {
	{0, 0, 2, 1}, {1, 1, 1, 0}, {-1, 1, 1, 0}, {-2, 0, 0, 1}, {-1, -1, 1, 0}, {1, -1, 1, 0}, {2, 0, 0, 1},
};
static inline int edge_orbits(const struct vframe *f) { return f->edge == VF_EDGE_ROUND ? 3 : f->edge == VF_EDGE_RECT ? 13 : 0; }

static void RAM_FUNC(orbit_spi)(const struct stream_cfg *cfg, const struct vframe *f, int i, uint32_t *spi)
{
	struct stream_orbit o = dark;

	const int e = -1 - i;             /* the edge's orbits: 0 dark, 1 its first part, 2 dark, ... */
	if (f && i < 0 && e == edge_orbits(f) - 1) i = 0;   /* the last: back at the picture's first */
	if (f && i < 0) {
		const int8_t *p = parts[f->edge == VF_EDGE_RECT ? 1 + e / 2 : 0];
		o.px = centre_code(f->ex * 0.5f * (float)p[0]);
		o.py = centre_code(f->ey * (float)p[1]);
		o.sx = size_code(f->ex * 0.5f * (float)p[2]);
		o.sy = size_code(f->ey * (float)p[3]);
	} else if (f && f->lines) {
		float y = f->b * (1.0f - (2.0f * (float)i + 1.0f) / (float)f->n);
		o.sx = size_code(f->a);
		o.sy = size_code(f->c);
		o.px = centre_code(f->ox);
		o.py = centre_code(f->oy + y);
	} else if (f) {
		float r = f->a * ((float)i + 0.5f) / (float)f->n;
		o.sx = size_code(r * f->b);
		o.sy = size_code(r * f->c);
		o.px = centre_code(f->ox);
		o.py = centre_code(f->oy);
	}
	stream_trim(cfg, &o);   /* @cal's SIZE and Y/X, the positions inverted */
	stream_orbit_spi(&o, spi);
}

static inline uint32_t four(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

static void RAM_FUNC(orbit_pins)(const struct vfill *v, const struct stream_cfg *cfg, uint32_t *pins)
{
	const struct vframe *f = v->cur_f;

	if (!f || (v->cur < 0 && (v->cur & 1))) {   /* (not memcpy: that is in the flash, which core 0 may be reading for ms at the switch to video) */
		for (int w = 0; w < VF_PIN_WORDS; w++) pins[w] = v->base_w[w] & ~0x10101010u;   /* BLANK off, as it is: else the compiler makes it memcpy */
		return;
	}
	if (v->cur < 0) {   /* a part of the edge: lit all round */
		for (int w = 0; w < VF_PIN_WORDS; w++) pins[w] = v->base_w[w] | 0x10101010u;
		return;
	}
	/* Bit k goes out at step k + SUB blank_phase: word w holds steps 4w .. 4w + 3 */
	int phase = cfg->blank_phase * (SUB / 4);
	const uint8_t *b = f->bits + v->cur * (f->steps / 8);
	if (f->steps == VF_STEPS) {
		/* Nibble n of the orbit for word w, eight from one load: core 1 has half a block's time beside the sound */
		unsigned n = (unsigned)-phase & (VF_PIN_WORDS - 1);
		const uint32_t *base = v->base_w, *const end = pins + VF_PIN_WORDS;
		uint32_t x = four(b + (n >> 3) * 4) >> (n & 7) * 4;
		while (pins < end) {
			*pins++ = *base++ | spread[x & 15];
			x >>= 4;
			if (!(++n & 7)) x = four(b + ((n & (VF_PIN_WORDS - 1)) >> 3) * 4);
		}
	} else {   /* each bit for two steps */
		for (int w = 0; w < VF_PIN_WORDS; w++) {
			int n = (w - phase) & (VF_PIN_WORDS - 1);
			pins[w] = v->base_w[w] | spread[twice[b[n >> 2] >> ((n & 3) * 2) & 3]];
		}
	}
}

void RAM_FUNC(vfill)(struct vfill *v, const struct stream_cfg *cfg, uint32_t *pins, uint32_t *spi, int n)
{
	for (int i = 0; i < n; i++) {
		if (v->pos == 0) v->f = v->frame(v->ctx);
		int rings = v->f ? v->f->n : 1;
		int extra = v->f ? edge_orbits(v->f) : 0;
		int next = v->pos < rings ? v->pos : v->pos < 2 * rings ? 2 * rings - 1 - v->pos : -1 - (v->pos - 2 * rings);
		if (++v->pos >= 2 * rings + extra) v->pos = 0;

		orbit_pins(v, cfg, pins + i * VF_PIN_WORDS);
		orbit_spi(cfg, v->f, next, spi + i * STREAM_SPI_WORDS);
		v->cur_f = v->f;
		v->cur = next;
	}
}
