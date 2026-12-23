/* schip.h; after LakeSnes' dsp.c (MIT, LICENSE-lakesnes.txt), voice by voice in short blocks instead of sample by sample */
#include "schip.h"

#include <string.h>

#ifndef SCHIP_HOT           /* the Pico puts it into its RAM */
#define SCHIP_HOT(name) name
#define SCHIP_TABLE
#endif
#define BLOCK 32            /* (an echo written over samples is heard at most so late) */

enum { ATTACK, DECAY, SUSTAIN, RELEASE };
enum { VOLL, VOLR, PITCHL, PITCHH, SRCN, ADSR1, ADSR2, GAIN };
enum { MVOLL = 0x0C, MVOLR = 0x1C, EVOLL = 0x2C, EVOLR = 0x3C, KON = 0x4C, KOFF = 0x5C, FLG = 0x6C,
	EFB = 0x0D, PMON = 0x2D, NON = 0x3D, EON = 0x4D, DIR = 0x5D, ESA = 0x6D, EDL = 0x7D, FIR = 0x0F };

static const uint16_t SCHIP_TABLE every[32] = {
	0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80, 64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1
};
static const uint16_t SCHIP_TABLE offset[32] = {
	0, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0
};
static const int16_t SCHIP_TABLE gauss[512] = {
	0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000,
	0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x002, 0x002, 0x002, 0x002, 0x002,
	0x002, 0x002, 0x003, 0x003, 0x003, 0x003, 0x003, 0x004, 0x004, 0x004, 0x004, 0x004, 0x005, 0x005, 0x005, 0x005,
	0x006, 0x006, 0x006, 0x006, 0x007, 0x007, 0x007, 0x008, 0x008, 0x008, 0x009, 0x009, 0x009, 0x00a, 0x00a, 0x00a,
	0x00b, 0x00b, 0x00b, 0x00c, 0x00c, 0x00d, 0x00d, 0x00e, 0x00e, 0x00f, 0x00f, 0x00f, 0x010, 0x010, 0x011, 0x011,
	0x012, 0x013, 0x013, 0x014, 0x014, 0x015, 0x015, 0x016, 0x017, 0x017, 0x018, 0x018, 0x019, 0x01a, 0x01b, 0x01b,
	0x01c, 0x01d, 0x01d, 0x01e, 0x01f, 0x020, 0x020, 0x021, 0x022, 0x023, 0x024, 0x024, 0x025, 0x026, 0x027, 0x028,
	0x029, 0x02a, 0x02b, 0x02c, 0x02d, 0x02e, 0x02f, 0x030, 0x031, 0x032, 0x033, 0x034, 0x035, 0x036, 0x037, 0x038,
	0x03a, 0x03b, 0x03c, 0x03d, 0x03e, 0x040, 0x041, 0x042, 0x043, 0x045, 0x046, 0x047, 0x049, 0x04a, 0x04c, 0x04d,
	0x04e, 0x050, 0x051, 0x053, 0x054, 0x056, 0x057, 0x059, 0x05a, 0x05c, 0x05e, 0x05f, 0x061, 0x063, 0x064, 0x066,
	0x068, 0x06a, 0x06b, 0x06d, 0x06f, 0x071, 0x073, 0x075, 0x076, 0x078, 0x07a, 0x07c, 0x07e, 0x080, 0x082, 0x084,
	0x086, 0x089, 0x08b, 0x08d, 0x08f, 0x091, 0x093, 0x096, 0x098, 0x09a, 0x09c, 0x09f, 0x0a1, 0x0a3, 0x0a6, 0x0a8,
	0x0ab, 0x0ad, 0x0af, 0x0b2, 0x0b4, 0x0b7, 0x0ba, 0x0bc, 0x0bf, 0x0c1, 0x0c4, 0x0c7, 0x0c9, 0x0cc, 0x0cf, 0x0d2,
	0x0d4, 0x0d7, 0x0da, 0x0dd, 0x0e0, 0x0e3, 0x0e6, 0x0e9, 0x0ec, 0x0ef, 0x0f2, 0x0f5, 0x0f8, 0x0fb, 0x0fe, 0x101,
	0x104, 0x107, 0x10b, 0x10e, 0x111, 0x114, 0x118, 0x11b, 0x11e, 0x122, 0x125, 0x129, 0x12c, 0x130, 0x133, 0x137,
	0x13a, 0x13e, 0x141, 0x145, 0x148, 0x14c, 0x150, 0x153, 0x157, 0x15b, 0x15f, 0x162, 0x166, 0x16a, 0x16e, 0x172,
	0x176, 0x17a, 0x17d, 0x181, 0x185, 0x189, 0x18d, 0x191, 0x195, 0x19a, 0x19e, 0x1a2, 0x1a6, 0x1aa, 0x1ae, 0x1b2,
	0x1b7, 0x1bb, 0x1bf, 0x1c3, 0x1c8, 0x1cc, 0x1d0, 0x1d5, 0x1d9, 0x1dd, 0x1e2, 0x1e6, 0x1eb, 0x1ef, 0x1f3, 0x1f8,
	0x1fc, 0x201, 0x205, 0x20a, 0x20f, 0x213, 0x218, 0x21c, 0x221, 0x226, 0x22a, 0x22f, 0x233, 0x238, 0x23d, 0x241,
	0x246, 0x24b, 0x250, 0x254, 0x259, 0x25e, 0x263, 0x267, 0x26c, 0x271, 0x276, 0x27b, 0x280, 0x284, 0x289, 0x28e,
	0x293, 0x298, 0x29d, 0x2a2, 0x2a6, 0x2ab, 0x2b0, 0x2b5, 0x2ba, 0x2bf, 0x2c4, 0x2c9, 0x2ce, 0x2d3, 0x2d8, 0x2dc,
	0x2e1, 0x2e6, 0x2eb, 0x2f0, 0x2f5, 0x2fa, 0x2ff, 0x304, 0x309, 0x30e, 0x313, 0x318, 0x31d, 0x322, 0x326, 0x32b,
	0x330, 0x335, 0x33a, 0x33f, 0x344, 0x349, 0x34e, 0x353, 0x357, 0x35c, 0x361, 0x366, 0x36b, 0x370, 0x374, 0x379,
	0x37e, 0x383, 0x388, 0x38c, 0x391, 0x396, 0x39b, 0x39f, 0x3a4, 0x3a9, 0x3ad, 0x3b2, 0x3b7, 0x3bb, 0x3c0, 0x3c5,
	0x3c9, 0x3ce, 0x3d2, 0x3d7, 0x3dc, 0x3e0, 0x3e5, 0x3e9, 0x3ed, 0x3f2, 0x3f6, 0x3fb, 0x3ff, 0x403, 0x408, 0x40c,
	0x410, 0x415, 0x419, 0x41d, 0x421, 0x425, 0x42a, 0x42e, 0x432, 0x436, 0x43a, 0x43e, 0x442, 0x446, 0x44a, 0x44e,
	0x452, 0x455, 0x459, 0x45d, 0x461, 0x465, 0x468, 0x46c, 0x470, 0x473, 0x477, 0x47a, 0x47e, 0x481, 0x485, 0x488,
	0x48c, 0x48f, 0x492, 0x496, 0x499, 0x49c, 0x49f, 0x4a2, 0x4a6, 0x4a9, 0x4ac, 0x4af, 0x4b2, 0x4b5, 0x4b7, 0x4ba,
	0x4bd, 0x4c0, 0x4c3, 0x4c5, 0x4c8, 0x4cb, 0x4cd, 0x4d0, 0x4d2, 0x4d5, 0x4d7, 0x4d9, 0x4dc, 0x4de, 0x4e0, 0x4e3,
	0x4e5, 0x4e7, 0x4e9, 0x4eb, 0x4ed, 0x4ef, 0x4f1, 0x4f3, 0x4f5, 0x4f6, 0x4f8, 0x4fa, 0x4fb, 0x4fd, 0x4ff, 0x500,
	0x502, 0x503, 0x504, 0x506, 0x507, 0x508, 0x50a, 0x50b, 0x50c, 0x50d, 0x50e, 0x50f, 0x510, 0x511, 0x511, 0x512,
	0x513, 0x514, 0x514, 0x515, 0x516, 0x516, 0x517, 0x517, 0x517, 0x518, 0x518, 0x518, 0x518, 0x518, 0x519, 0x519
};

static inline int32_t clamp16(int32_t x) { return x < -0x8000 ? -0x8000 : x > 0x7FFF ? 0x7FFF : x; }
static inline bool fires(uint32_t counter, uint32_t rate) { return rate && (counter + offset[rate]) % every[rate] == 0; }

/* The envelope's step for one sample */
static inline void envelope(struct schip_voice *v, const uint8_t *r, uint32_t counter)
{
	const bool by_gain = !(r[ADSR1] & 0x80);
	int32_t n = v->gain;
	uint32_t rate = 31;

	if (v->state == RELEASE) n -= 8;
	else if (!by_gain) {
		if (v->state == ATTACK) {
			rate = (r[ADSR1] & 15u) * 2 + 1;
			n += rate == 31 ? 1024 : 32;
		} else {
			rate = v->state == DECAY ? (r[ADSR1] >> 4 & 7u) * 2 + 16 : r[ADSR2] & 31u;
			n -= ((n - 1) >> 8) + 1;
		}
	} else if (r[GAIN] & 0x80) {
		rate = r[GAIN] & 31u;
		switch (r[GAIN] >> 5 & 3) {
		case 0: n -= 32; break;
		case 1: n -= ((n - 1) >> 8) + 1; break;
		case 2: n += 32; break;
		default: n += v->pre < 0x600 ? 32 : 8;
		}
	} else n = (r[GAIN] & 0x7F) * 16;
	if (v->state == DECAY && n >> 8 == (by_gain ? r[GAIN] : r[ADSR2]) >> 5) v->state = SUSTAIN;
	v->pre = n & 0xFFFF;
	if (n < 0 || n > 0x7FF) {
		n = n < 0 ? 0 : 0x7FF;
		if (v->state == ATTACK) v->state = DECAY;
	}
	if (n != v->gain && fires(counter, rate)) v->gain = n;
}

/* The next four samples of the block */
static inline void decode(struct schip_voice *v, const uint8_t *ram, uint8_t head)
{
	const int shift = head >> 4;
	const uint32_t a = v->at + v->block;
	const uint32_t two = (uint32_t)ram[a & 0xFFFF] << 8 | ram[(a + 1) & 0xFFFF];
	int32_t old = v->buf[11] >> 1, older = v->buf[10] >> 1;

	memmove(v->buf, v->buf + 4, 8 * sizeof v->buf[0]);
	v->turn = v->turn == 2 ? 0 : v->turn + 1;
	for (int i = 0; i < 4; i++) {
		int32_t s = (int32_t)(two << (16 + 4 * i)) >> 28;
		s = shift <= 12 ? (s * (1 << shift)) >> 1 : (s >> 3) * 4096;
		switch (head >> 2 & 3) {
		case 1: s += old + (-old >> 4); break;
		case 2: s += 2 * old + ((-3 * old) >> 5) - older + (older >> 4); break;
		case 3: s += 2 * old + ((-13 * old) >> 6) - older + ((3 * older) >> 4); break;
		}
		v->buf[8 + i] = (int16_t)(clamp16(s) * 2);    /* bit 15 is lost */
		older = old;
		old = v->buf[8 + i] >> 1;
	}
}

static inline uint16_t entry(const struct schip *c, uint8_t srcn, uint32_t at)
{
	const uint32_t a = (c->reg[DIR] << 8) + 4u * srcn + at;
	return (uint16_t)(c->ram[a & 0xFFFF] | c->ram[(a + 1) & 0xFFFF] << 8);
}

/* A note begins: the ring of decoded samples starts at its first place again, whatever is in it (the first block's
 * filter hears it) */
static void begin(struct schip *c, struct schip_voice *v, uint8_t srcn)
{
	int16_t was[12];
	memcpy(was, v->buf, sizeof was);
	for (int i = 0; i < 12; i++) v->buf[(i + 4 * v->turn) % 12] = was[i];
	v->turn = 0;
	v->at = entry(c, srcn, 0);
	v->block = 1;
}

/* One voice, n samples added to the mix; mod: the voice before's, replaced by its own */
static void SCHIP_HOT(voice)(struct schip *c, int i, int n, const int16_t *noise, int16_t *mod, int32_t *dry, int32_t *wet)
{
	struct schip_voice *const v = &c->v[i];
	const uint8_t *const r = c->reg + 16 * i, *const ram = c->ram, bit = (uint8_t)(1u << i);
	const int32_t voll = (int8_t)r[VOLL], volr = (int8_t)r[VOLR], tune = (r[PITCHL] | r[PITCHH] << 8) & 0x3FFF;
	const bool pmod = i && c->reg[PMON] & bit, hiss = c->reg[NON] & bit, echo = c->reg[EON] & bit;
	const bool off = c->reg[KOFF] & bit, reset = c->reg[FLG] & 0x80;
	uint32_t counter = c->counter;
	bool odd = c->odd;

	for (int k = 0; k < n; k++, odd = !odd) {
		int32_t pitch = tune, s;
		uint8_t head = ram[v->at];

		if (pmod) pitch += ((mod[k] >> 5) * pitch) >> 10;
		const bool starts = v->delay;      /* (at the start it ends where the directory says it begins) */
		if (starts) {
			if (v->delay == 5) { begin(c, v, r[SRCN]); head = 0; }
			v->gain = 0;
			v->delay--;
			v->pos = v->delay && v->delay < 4 ? 0x4000 : 0;
			pitch = 0;
		}
		if (!v->gain) s = 0;
		else {
			if (hiss) s = noise[k];
			else {
				const int16_t *const b = v->buf + (v->pos >> 12);
				const int f = v->pos >> 4 & 0xFF;
				s = (gauss[0xFF - f] * b[0]) >> 11;
				s += (gauss[0x1FF - f] * b[1]) >> 11;
				s += (gauss[0x100 + f] * b[2]) >> 11;
				s = clamp16((int16_t)s + ((gauss[f] * b[3]) >> 11)) & ~1;
			}
			s = ((s * v->gain) >> 11) & ~1;
		}
		if (reset || (head & 3) == 1) { v->state = RELEASE; v->gain = 0; }
		if (!odd) {
			if (off) v->state = RELEASE;
			if (v->kon) { v->delay = 5; v->state = ATTACK; v->kon = false; }
		}
		if (!v->delay) envelope(v, r, counter);
		if (v->pos >= 0x4000) {
			decode(v, ram, head);
			if (v->block < 7) v->block += 2;
			else {
				v->at = head & 1 ? entry(c, r[SRCN], starts ? 0 : 2) : (uint16_t)(v->at + 9);
				v->block = 1;
			}
		}
		v->pos = (v->pos & 0x3FFF) + pitch;
		if (v->pos > 0x7FFF) v->pos = 0x7FFF;
		mod[k] = (int16_t)s;
		if (s) {
			const int32_t l = (s * voll) >> 7, q = (s * volr) >> 7;
			dry[2 * k] = clamp16(dry[2 * k] + l);
			dry[2 * k + 1] = clamp16(dry[2 * k + 1] + q);
			if (echo) {
				wet[2 * k] = clamp16(wet[2 * k] + l);
				wet[2 * k + 1] = clamp16(wet[2 * k + 1] + q);
			}
		}
		counter = counter ? counter - 1 : 30719;
	}
}

static inline int32_t fir(const int16_t *x, const uint8_t *reg)
{
	int32_t s = 0;
	for (int i = 0; i < 7; i++) s += (x[i] * (int8_t)reg[16 * i + FIR]) >> 6;
	return clamp16((int16_t)s + ((x[7] * (int8_t)reg[0x70 + FIR]) >> 6)) & ~1;
}
static inline int16_t word(const uint8_t *ram, uint32_t a) { return (int16_t)(ram[a & 0xFFFF] | ram[(a + 1) & 0xFFFF] << 8); }
static inline void put(uint8_t *ram, uint32_t a, int32_t x) { ram[a & 0xFFFF] = (uint8_t)x; ram[(a + 1) & 0xFFFF] = (uint8_t)(x >> 8); }

/* The echo, and all of it at its volume */
static void SCHIP_HOT(mix)(struct schip *c, int n, const int32_t *dry, const int32_t *wet, int16_t *out)
{
	const uint8_t *const r = c->reg;
	const int32_t ml = (int8_t)r[MVOLL], mr = (int8_t)r[MVOLR], el = (int8_t)r[EVOLL], er = (int8_t)r[EVOLR], fb = (int8_t)r[EFB];
	const bool mute = r[FLG] & 0x40, keep = r[FLG] & 0x20;

	for (int k = 0; k < n; k++, dry += 2, wet += 2, out += 2) {
		const uint32_t a = (r[ESA] << 8) + c->echo;

		c->firl[c->fir] = c->firl[c->fir + 8] = word(c->ram, a) >> 1;
		c->firr[c->fir] = c->firr[c->fir + 8] = word(c->ram, a + 2) >> 1;
		c->fir = (c->fir + 1) & 7;
		const int32_t l = fir(c->firl + c->fir, r), q = fir(c->firr + c->fir, r);
		out[0] = mute ? 0 : (int16_t)clamp16(((dry[0] * ml) >> 7) + ((l * el) >> 7));
		out[1] = mute ? 0 : (int16_t)clamp16(((dry[1] * mr) >> 7) + ((q * er) >> 7));
		if (!keep) {
			put(c->ram, a, clamp16(wet[0] + (int16_t)((l * fb) >> 7)) & ~1);
			put(c->ram, a + 2, clamp16(wet[1] + (int16_t)((q * fb) >> 7)) & ~1);
		}
		if (!c->echo) c->echo_len = (uint16_t)((r[EDL] & 15) * 2048);
		c->echo += 4;
		if (c->echo >= c->echo_len) c->echo = 0;
	}
}

void SCHIP_HOT(schip_run)(struct schip *c, int16_t *out, int n)
{
	int32_t dry[2 * BLOCK], wet[2 * BLOCK];
	int16_t noise[BLOCK], mod[BLOCK];

	for (int m; n > 0; n -= m, out += 2 * m) {
		m = n < BLOCK ? n : BLOCK;
		uint32_t counter = c->counter;
		for (int k = 0; k < m; k++) {
			noise[k] = (int16_t)(c->noise * 2);
			counter = counter ? counter - 1 : 30719;
			if (fires(counter, c->reg[FLG] & 31)) c->noise = c->noise >> 1 | ((c->noise ^ c->noise >> 1) & 1) << 14;
		}
		memset(dry, 0, sizeof dry);
		memset(wet, 0, sizeof wet);
		for (int i = 0; i < 8; i++) voice(c, i, m, noise, mod, dry, wet);
		mix(c, m, dry, wet, out);
		c->counter = (uint16_t)counter;
		if (m & 1) c->odd = !c->odd;
	}
}

void schip_write(struct schip *c, uint8_t adr, uint8_t val)
{
	if (adr > 0x7F) return;
	c->reg[adr] = val;
	if (adr == KON) for (int i = 0; i < 8; i++) c->v[i].kon = val >> i & 1;
}

void schip_reset(struct schip *c, uint8_t *ram)
{
	memset(c, 0, sizeof *c);
	c->ram = ram;
	c->reg[FLG] = 0xE0;       /* held in reset, silent, no echo written */
	c->noise = 0x4000;
}
