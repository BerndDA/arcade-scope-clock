/* The AY on a SID, see ay2sid.h */
#include "ay2sid.h"

#include <string.h>

enum { M_OFF, M_LEVEL, M_ONCE, M_REPEAT, M_WAVE };

#define WAVE_MAX 30000u            /* a repeating envelope faster than 20 ms a period: a waveform */
#define PULSE 0x40
#define NOISE 0x80
#define SAW 0x20
#define TRI 0x10

/* The AY's levels (logarithmic, as vectrex.c's psg_vol) as the SID's sustain levels (linear) */
static const uint8_t level_of[16] = { 0, 1, 1, 1, 1, 1, 1, 2, 2, 3, 4, 5, 7, 9, 12, 15 };

/* The SID's attack and decay times (ms, the datasheet's; decay 3 times the attack) */
static const float attack_ms[16] = { 2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000 };

/* The rate whose time is nearest to cycles (by ratio); decay: 3 times as long */
static unsigned rate_for (uint32_t cycles, bool decay)
{
	const float ms = (float) cycles * (1000.0f / (float) AY2SID_AY_HZ) / (decay ? 3.0f : 1.0f);
	unsigned best = 0;
	float best_e = 0.0f;
	for (unsigned i = 0; i < 16; i++) {
		const float e = ms > attack_ms[i] ? ms / attack_ms[i] : attack_ms[i] / ms;
		if (i == 0 || e < best_e) { best = i; best_e = e; }
	}
	return best;
}

/* A pitch in Hz as the SID's frequency register; above its range an octave down until it fits */
static uint16_t fn_of (const struct ay2sid *t, float hz)
{
	float fn = hz * (16777216.0f / (float) t->sid_hz);
	while (fn > 65535.0f) fn *= 0.5f;
	return (uint16_t) (fn + 0.5f);
}

static void put (struct ay2sid *t, uint32_t at, unsigned reg, uint8_t val, bool force)
{
	if (!force && t->sid[reg] == val) return;
	t->sid[reg] = val;
	t->writes++;
	t->emit (t->ctx, at, (uint8_t) reg, val);
}

/* The voice's control register: its wave, gated or not (sent even if the same: a new gate) */
static void ctrl (struct ay2sid *t, int c, uint32_t at, uint8_t wave, bool gate)
{
	put (t, at, 7u * (unsigned) c + 4u, (uint8_t) (wave | (gate ? 1 : 0)), true);
}

/* Channel c as the AY's registers say now. restart: its envelope starts anew (register 13 written) */
static void voice (struct ay2sid *t, int c, uint32_t at, bool restart)
{
	const uint8_t *r = t->ay;
	struct ay2sid_voice *v = &t->v[c];
	const unsigned vol = r[8 + c], base = 7u * (unsigned) c;
	const bool tone = !((r[7] >> c) & 1), noise = !((r[7] >> (c + 3)) & 1);
	uint8_t wave = 0, ad = 0x00, s = 0;
	uint16_t fn = 0;
	unsigned mode = M_OFF;
	uint32_t period = 0;

	if (noise) {                        /* the AY's noise: its shift register steps at clock / 16 / NP */
		unsigned np = r[6] & 31;
		if (!np) np = 1;
		float fnf = (float) AY2SID_AY_HZ / 16.0f / (float) np * (1048576.0f / (float) t->sid_hz);   /* the SID's: at bit 19 */
		fn = (uint16_t) (fnf > 65535.0f ? 65535.0f : fnf + 0.5f);
		wave = NOISE;
	} else if (tone) {
		unsigned tp = r[2 * c] | (unsigned) (r[2 * c + 1] & 15) << 8;
		if (!tp) tp = 1;
		fn = fn_of (t, (float) AY2SID_AY_HZ / 16.0f / (float) tp);
		wave = PULSE;
	}

	if (!(vol & 0x10)) {
		s = level_of[vol & 15];
		if (wave && s) mode = M_LEVEL;
	} else {
		unsigned ep = r[11] | (unsigned) r[12] << 8;
		if (!ep) ep = 1;
		const uint32_t ramp = 256u * ep;  /* one fall or rise: 16 steps at clock / 256 / EP */
		const unsigned sh = r[13] & 15;   /* CONT ATT ALT HOLD */
		const bool rep = (sh & 8) && !(sh & 1), tri = rep && (sh & 2);
		if (rep) period = tri ? 2 * ramp : ramp;
		if (rep && period < WAVE_MAX) {   /* at a note's pitch */
			if (!wave) {
				wave = tri ? TRI : SAW;
				fn = fn_of (t, (float) AY2SID_AY_HZ / (float) period);
				s = 15;
			} else
				s = 8;                    /* a tone or noise under it: half, on average */
			mode = M_WAVE;
		} else if (wave) {
			const bool up = (sh & 4) != 0;
			mode = rep ? M_REPEAT : M_ONCE;
			if (tri) ad = (uint8_t) (rate_for (ramp, false) << 4 | rate_for (ramp, true));
			else if (up) ad = (uint8_t) (rate_for (ramp, false) << 4);
			else ad = (uint8_t) rate_for (ramp, true);
			s = sh == 13 ? 15 : 0;        /* /~~~ stays up; the rest end at 0 (\~~~ too: near enough) */
		}
	}

	if (mode == M_OFF) {
		if (v->gate) ctrl (t, c, at, t->sid[base + 4] & 0xfe, false);
		v->gate = false;
		v->mode = M_OFF;
		return;
	}
	put (t, at, base + 0, (uint8_t) fn, false);
	put (t, at, base + 1, (uint8_t) (fn >> 8), false);
	bool regate;
	switch (mode) {
	case M_LEVEL: regate = !v->gate || v->mode != M_LEVEL || s > v->level; break;
	case M_WAVE: regate = !v->gate || v->mode != M_WAVE || s > v->level; break;
	default: regate = restart || !v->gate || v->mode != mode; break;
	}
	put (t, at, base + 5, ad, false);
	put (t, at, base + 6, (uint8_t) (s << 4), false);
	if (regate) {
		if (v->gate) ctrl (t, c, at, wave, false);
		ctrl (t, c, at, wave, true);
		if (mode == M_REPEAT) v->next = at + period;
	} else if ((t->sid[base + 4] & 0xfe) != wave)
		ctrl (t, c, at, wave, true);
	v->gate = true;
	v->level = s;
	v->mode = (uint8_t) mode;
	v->period = period;
}

void ay2sid_tick (struct ay2sid *t, uint32_t at)
{
	for (;;) {                          /* the restarts up to at, in the order of time */
		int c = -1;
		for (int i = 0; i < 3; i++)
			if (t->v[i].mode == M_REPEAT && (int32_t) (at - t->v[i].next) >= 0 &&
			    (c < 0 || (int32_t) (t->v[c].next - t->v[i].next) > 0)) c = i;
		if (c < 0) return;
		struct ay2sid_voice *v = &t->v[c];
		const uint8_t wave = t->sid[7 * c + 4] & 0xfe;
		ctrl (t, c, v->next, wave, false);
		ctrl (t, c, v->next, wave, true);
		v->next += v->period;
	}
}

void ay2sid_write (struct ay2sid *t, int reg, int val, uint32_t at)
{
	reg &= 15;
	if (reg >= 14) return;              /* the I/O port: the buttons */
	ay2sid_tick (t, at);
	t->ay[reg] = (uint8_t) val;
	if (reg <= 5) voice (t, reg >> 1, at, false);
	else if (reg >= 8 && reg <= 10) voice (t, reg - 8, at, false);
	else for (int c = 0; c < 3; c++) {  /* the noise, the mixer, the envelope: every channel that has it */
		if (reg == 6 && ((t->ay[7] >> (c + 3)) & 1)) continue;
		if (reg >= 11 && !(t->ay[8 + c] & 0x10)) continue;
		voice (t, c, at, reg == 13);
	}
}

void ay2sid_resend (struct ay2sid *t, uint32_t at)
{
	for (unsigned reg = 0x15; reg <= 0x18; reg++) put (t, at, reg, t->sid[reg], true);
	for (int c = 0; c < 3; c++) {
		for (unsigned k = 0; k < 7; k++) if (k != 4) put (t, at, 7u * (unsigned) c + k, t->sid[7 * c + k], true);
		put (t, at, 7u * (unsigned) c + 4, t->sid[7 * c + 4], true);   /* the gate last */
	}
}

void ay2sid_init (struct ay2sid *t, uint32_t sid_hz, ay2sid_emit emit, void *ctx, uint32_t at)
{
	memset (t, 0, sizeof *t);
	t->sid_hz = sid_hz;
	t->emit = emit;
	t->ctx = ctx;
	t->ay[7] = 0xff;                    /* all off */
	for (int c = 0; c < 3; c++) t->sid[7 * c + 3] = 0x08;   /* pulse width 50 % */
	t->sid[0x18] = 0x0f;                /* full volume, no filter */
	ay2sid_resend (t, at);
}
