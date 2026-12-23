/* sdsp.h; as LakeSnes' dsp.c does it, checked against it (test/sound.c) */
#include "sdsp.h"

#include <string.h>

enum { ATTACK, DECAY, SUSTAIN, RELEASE };

static const uint16_t every[32] = {
	0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80, 64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1
};
static const uint16_t offset[32] = {
	0, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0
};

/* The voice at its time t: the envelope takes a step, if it is time for one. Returns when the next can come */
static uint32_t step(struct sdsp_voice *v, const uint8_t *r)
{
	const int32_t g = v->gain;
	const uint8_t gain = r[7];
	const bool by_gain = !(r[5] & 0x80);
	int32_t n = g;
	uint32_t rate = 31;
	const uint8_t was = v->state;

	if (was == RELEASE) n -= 8;
	else if (!by_gain) {
		rate = was == ATTACK ? (r[5] & 15u) * 2 + 1 : was == DECAY ? (r[5] >> 4 & 7u) * 2 + 16 : r[6] & 31u;
		n = was == ATTACK ? n + (rate == 31 ? 1024 : 32) : n - (((n - 1) >> 8) + 1);
	} else if (gain & 0x80) {
		rate = gain & 31;
		switch (gain >> 5 & 3) {
		case 0: n -= 32; break;
		case 1: n -= ((n - 1) >> 8) + 1; break;
		case 2: n += 32; break;
		default: n += g < 0x600 ? 32 : 8;
		}
	} else n = (gain & 0x7F) * 16;
	if (was == DECAY && n >> 8 == (by_gain ? gain : r[6]) >> 5) v->state = SUSTAIN;
	if (n < 0 || n > 0x7FF) {
		n = n < 0 ? 0 : 0x7FF;
		if (v->state == ATTACK) v->state = DECAY;
	}
	const uint32_t e = every[rate];
	if (!e) return v->state != was ? v->t + 1 : UINT32_MAX;
	const uint32_t past = (v->t + 30720 - offset[rate]) % e;
	if (!past) v->gain = n;
	if (v->state != was || v->gain != g) return v->t + 1;
	/* the same again and again: nothing until a register changes */
	if (n == g) return UINT32_MAX;
	return v->t + e - past;
}

/* A sample's length: the header at which it ends, if it ends */
static void start(const struct sdsp *d, struct sdsp_voice *v, uint8_t n)
{
	const uint32_t dir = (d->reg[0x5D] << 8) + 4u * n;
	uint32_t a = d->aram[dir & 0xFFFF] | d->aram[(dir + 1) & 0xFFFF] << 8, blocks = 0;

	while (!(d->aram[a & 0xFFFF] & 1) && blocks < 7282) { a += 9; blocks++; }
	v->once = !(d->aram[a & 0xFFFF] & 2);
	v->need = blocks ? (4 * blocks - 3) * 0x4000 : 0;    /* three times four samples are read ahead */
	v->phase = 0;
	v->ended = 0;
}
/* In its last block, and past it */
static inline void end(struct sdsp_voice *v, uint32_t pitch)
{
	if (v->ended > 1 || v->phase < v->need + pitch) return;
	if (v->ended++) return;
	v->need += 0xC000;      /* the block's other three times four samples */
	if (v->once) { v->state = RELEASE; v->gain = 0; }
}

static void run(struct sdsp *d, int i, uint32_t to)
{
	struct sdsp_voice *const v = &d->v[i];
	const uint8_t *const r = d->reg + 16 * i;
	const uint32_t pitch = (r[2] | r[3] << 8) & 0x3FFF;
	const bool off = d->reg[0x5C] >> i & 1;

	while ((int32_t)(to - v->t) > 0) {
		if (d->reg[0x6C] & 0x80) {      /* the chip is held in reset */
			v->state = RELEASE;
			v->gain = 0;
			v->kon = 0;
			v->t = to;
			return;
		}
		if (v->delay || v->kon) {       /* sample by sample */
			bool starts = false;
			if (v->delay) {
				if (v->delay == 5) start(d, v, r[4]);
				v->gain = 0;
				starts = --v->delay == 0;
			} else end(v, pitch);
			const uint32_t moves = v->delay || starts ? 0 : pitch;
			if (!(v->t & 1)) {
				if (off) v->state = RELEASE;
				if (v->kon) { v->delay = 5; v->state = ATTACK; v->kon = 0; v->ended = 0; }
			}
			if (!v->delay) step(v, r);
			v->phase += moves;
			v->t++;
			continue;
		}
		if (off && v->state != RELEASE) {
			if (!(v->t & 1)) v->state = RELEASE;
		}
		end(v, pitch);
		if (v->state == RELEASE && !v->gain) {  /* silent, but it runs on to its end */
			while (v->ended < 2 && pitch) {
				const uint32_t left = (v->need + 2 * pitch - 1 - v->phase) / pitch, n = to - v->t;
				if (n < left) { v->phase += pitch * n; break; }
				if (!v->ended++) v->need += 0xC000;
			}
			v->t = to;
			return;
		}
		uint32_t next = step(v, r);
		if (off && v->state != RELEASE) next = v->t + 1;
		if (next - v->t > to - v->t) next = to;
		if (v->ended < 2) {
			if (pitch) {
				const uint32_t end = (v->need - v->phase + 2 * pitch - 1) / pitch;      /* (seen a sample later) */
				if (next - v->t > end) next = v->t + end;
			}
			v->phase += pitch * (next - v->t);
		}
		v->t = next;
	}
}

void sdsp_run(struct sdsp *d, uint32_t t) { for (int i = 0; i < 8; i++) run(d, i, t); }

uint8_t sdsp_endx(struct sdsp *d, uint32_t t)
{
	uint8_t e = 0;
	sdsp_run(d, t);
	for (int i = 0; i < 8; i++) e |= (uint8_t)((d->v[i].ended == 2) << i);
	return e;
}
uint8_t sdsp_envx(struct sdsp *d, uint32_t t, int voice) { run(d, voice, t); return (uint8_t)(d->v[voice].gain >> 4); }

void sdsp_write(struct sdsp *d, uint32_t t, uint8_t adr, uint8_t val)
{
	const int i = adr >> 4, k = adr & 15;

	if (adr > 0x7F) return;
	if (adr == 0x7C) {      /* ENDX asked away. A loop comes to its end again and again: it stays (true after one more round) */
		sdsp_run(d, t);
		for (int n = 0; n < 8; n++) if (d->v[n].ended == 2 && d->v[n].once) d->v[n].ended = 3;
		return;
	}
	if (adr == 0x6C || adr == 0x5C) sdsp_run(d, t);
	else if (adr == 0x4C) {
		sdsp_run(d, t);
		for (int n = 0; n < 8; n++) d->v[n].kon = val >> n & 1;
	} else if (k >= 2 && k <= 7) {
		if (d->reg[adr] == val) return;
		run(d, i, t);
	}
	d->reg[adr] = val;
}

void sdsp_reset(struct sdsp *d, const uint8_t *aram)
{
	memset(d, 0, sizeof *d);
	d->aram = aram;
	d->reg[0x6C] = 0xC0;
}
