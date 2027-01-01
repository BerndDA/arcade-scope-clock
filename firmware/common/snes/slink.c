/* slink.h */
#include "slink.h"

#include <string.h>

enum { SELECT = 0x00, VALUE = 0x08, DATA = 0x10, WHERE = 0x18 };
#define LINE 32
#define COST (LINE + 2)
#define AGAIN 3         /* lines repeated in a frame: the whole RAM in 11 s */
#define QUICK 12        /* the same after slink_again: in 3 s */

/* ---- The clock's end */
static void put(struct slink_tx *x, uint32_t us, uint8_t what, uint32_t val)
{
	if ((int32_t)(us - x->last) < 0) us = x->last;      /* (a frame may run a little into the next) */
	x->last = us;
	x->out(us, (uint8_t)(what | x->seq), (uint8_t)val);
	x->seq = (x->seq + 1) & 7;
}
static void reg(struct slink_tx *x, uint32_t us, uint8_t adr, uint8_t val) { put(x, us, SELECT, adr); put(x, us, VALUE, val); }

void slink_command(struct slink_tx *x, uint32_t us, uint8_t command) { reg(x, us, command, (uint8_t)~command); }

/* The echo's part of the RAM: the chip has its own there */
static bool echo(const struct slink_tx *x, uint32_t line)
{
	const uint32_t from = x->reg[0x6D] * 256u / LINE, n = (x->reg[0x7D] & 15) * 2048u / LINE;
	return !(x->reg[0x6C] & 0x20) && ((line - from) & 2047) < (n ? n : 1);
}

static bool next_line(struct slink_tx *x)
{
	for (int k = 0; k <= 64; k++) {
		const uint32_t w = (x->line >> 5) & 63, bits = x->todo[w] >> (x->line & 31);
		if (bits) {
			x->line += (uint16_t)__builtin_ctz(bits);
			x->todo[w] &= ~(1u << (x->line & 31));
			return true;
		}
		x->line = (uint16_t)((w + 1) << 5 & 2047);
	}
	return false;
}

void slink_until(struct slink_tx *x, uint32_t us)
{
	while (x->left > 0 && (int32_t)(us - x->next) >= 0) {
		if (!x->busy) {
			if (!next_line(x)) { x->left = 0; break; }
			x->busy = true;
			x->at = 0;
		}
		if (x->at < 2) put(x, x->next, WHERE, x->at ? (x->line & 63) | 0x40 : x->line >> 6);
		else put(x, x->next, DATA, x->aram[x->line * LINE + x->at - 2u]);
		if (++x->at == COST) { x->busy = false; x->line = (x->line + 1) & 2047; }
		x->left--;
		x->part += x->gap;
		x->next += x->part >> 8;
		x->part &= 255;
	}
	if (x->strike && !x->left && !x->busy) {
		for (int k = 0; k < 64; k++) if (x->todo[k]) return;
		reg(x, us, 0x4C, x->strike);
		x->strike = 0;
	}
}

void slink_dsp(struct slink_tx *x, uint32_t us, uint8_t adr, uint8_t val)
{
	if (adr > 0x7F) return;
	/* the same value again: only a note's start (and what takes one back) is more than that */
	if (adr != 0x4C && x->reg[adr] == val && x->known[adr >> 5] >> (adr & 31) & 1) return;
	slink_until(x, us);
	if (adr == 0x4C || adr == 0x5C) x->strike &= (uint8_t)~val;
	x->reg[adr] = val;
	x->known[adr >> 5] |= 1u << (adr & 31);
	reg(x, us, adr, val);
}

void slink_frame(struct slink_tx *x, uint32_t us, uint32_t lasts, uint32_t dirty[64])
{
	uint32_t lines = 0;

	slink_until(x, us);
	for (int k = 0; k < 64; k++) {
		/* written in three frames in a row: the program's variables. They wait until they rest */
		const uint32_t now = dirty[k], vars = now & x->before[0][k] & x->before[1][k], all = now | x->held[k];
		x->todo[k] = (x->todo[k] | all) & ~vars;
		x->held[k] = all & vars;
		x->before[1][k] = x->before[0][k];
		x->before[0][k] = now;
		dirty[k] = 0;
	}
	x->todo[0] &= ~0xFFFFu;         /* the program's variables and its stack: no sound */
	for (int k = x->quick ? QUICK : AGAIN; k > 0; k--) {
		do x->again = (x->again + 1) & 2047; while (x->again < 16 || echo(x, x->again));
		x->todo[x->again >> 5] |= 1u << (x->again & 31);
	}
	if (x->quick) x->quick--;
	for (int k = 0; k < 64; k++) lines += (uint32_t)__builtin_popcount(x->todo[k]);
	uint32_t n = lines * COST + (x->busy ? (uint32_t)COST - x->at : 0u);
	uint32_t most = lasts * 3 / 4 / SLINK_WRITE_US;         /* room for the registers; the rest in the next frame */
	if (most > SLINK_MOST) most = SLINK_MOST;
	if (n > most) n = most;
	x->left = (int32_t)n;
	x->next = us;
	x->part = 0;
	x->gap = lasts * 256 / (n + 1);
	/* four registers again; not those that start or end something */
	for (int k = 0, tried = 0; k < 4 && tried < 128; tried++) {
		const uint8_t a = x->again_reg = (x->again_reg + 1) & 127;
		if (a == 0x4C || a == 0x7C || !(x->known[a >> 5] >> (a & 31) & 1)) continue;
		reg(x, us, a, x->reg[a]);
		k++;
	}
}

void slink_start(struct slink_tx *x, const uint8_t *aram, void (*out)(uint32_t us, uint8_t adr, uint8_t val), uint32_t us)
{
	const uint8_t seq = x->seq & 7;

	memset(x, 0, sizeof *x);
	x->seq = seq;           /* counts on: else each song would look like a loss */
	x->aram = aram;
	x->out = out;
	x->last = us;
	x->reg[0x6C] = 0xE0;
	slink_command(x, us, SLINK_RESET);
	slink_command(x, us, SLINK_RESET);      /* the first may only tell it where the count is */
}

void slink_again(struct slink_tx *x) { x->quick = 2048 / QUICK + 1; }

void slink_all(struct slink_tx *x, uint32_t us, const uint8_t dsp[128], uint8_t held)
{
	static const uint8_t none[LINE];

	for (uint32_t k = 16; k < 2048; k++) if (memcmp(x->aram + k * LINE, none, LINE)) x->todo[k >> 5] |= 1u << (k & 31);
	/* FLG, which lets the echo write, after the echo's place; not those that start or end something */
	for (uint32_t k = 1; dsp && k <= 128; k++) {
		const uint8_t a = (0x6C + k) & 127;
		if (a == 0x4C || a == 0x7C) continue;
		x->reg[a] = dsp[a];
		x->known[a >> 5] |= 1u << (a & 31);
		reg(x, us + 2 * SLINK_WRITE_US * k, a, dsp[a]);
	}
	x->strike = held;
}

/* ---- The SIDKick's end */
#define NOWHERE 0x10000u

void slink_listen(struct slink_rx *r, struct schip *chip)
{
	memset(r, 0, sizeof *r);
	r->chip = chip;
	r->at = NOWHERE;
	r->volume = SLINK_LOUDEST;
}

enum slink_event slink_heard(struct slink_rx *r, uint8_t adr, uint8_t val)
{
	const uint8_t was_adr = r->last_adr, was_val = r->last_val, seq = adr & 7;

	adr &= 31;
	r->writes++;
	if (adr == 0x1F && val >= SLINK_LOUD && val <= SLINK_LOUD + SLINK_LOUDEST) { r->volume = val - SLINK_LOUD; return SLINK_NONE; }
	r->last_adr = adr;
	r->last_val = val;
	if (adr == 0x1F && val == 0xF9 && was_adr == 0x1F && was_val == 0xFC) return SLINK_TO_SID;
	if (r->begun && adr == was_adr && val == was_val) { r->doubled++; return SLINK_NONE; }
	if (r->begun && seq != r->seq) {
		r->gaps++;
		r->has_sel = r->has_page = false;
		r->at = NOWHERE;
	}
	r->begun = true;
	r->seq = (seq + 1) & 7;
	switch (adr & 0x18) {
	case SELECT:
		r->sel = val;
		r->has_sel = true;
		break;
	case VALUE:
		if (!r->has_sel) break;
		r->has_sel = false;
		if (r->sel < 0x80) { schip_write(r->chip, r->sel, val); break; }
		if (val != (uint8_t)~r->sel) break;
		if (r->sel == SLINK_BOOT) return SLINK_TO_BOOT;
		if (r->sel != SLINK_RESET) break;
		memset(r->chip->ram, 0, 0x10000);
		schip_reset(r->chip, r->chip->ram);
		return SLINK_IS_RESET;
	case DATA:
		if (r->at < NOWHERE) r->chip->ram[r->at++] = val;
		break;
	default:
		if (val < 0x40) { r->page = val; r->has_page = val < 32; r->at = NOWHERE; }
		else {
			r->at = r->has_page && val < 0x80 ? (r->page * 64u + (val & 63)) * LINE : NOWHERE;
			r->has_page = false;
		}
	}
	return SLINK_NONE;
}
