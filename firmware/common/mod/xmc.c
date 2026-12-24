/* FastTracker 2's songs, see xmc.h. Periods are FastTracker's: linear, 64 a semitone, or the Amiga's times 4 */
#include "xmc.h"

#include <math.h>
#include <string.h>

#ifndef XMC_RAM
#define XMC_RAM                 /* on the clock what runs most lies in the RAM */
#endif

#define GLIDE 160               /* a change of volume takes so many samples: 3.6 ms */
#define HEAD 50
#define INSTRUMENT 112          /* 96 the map, 16 more: see set() */
#define ENVELOPE 48
#define SAMPLE 21

#define DIES 0.97f              /* what is cut off, from sample to sample */

static uint32_t u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }

/* ---- samples in 4 bits: IMA's ADPCM in blocks (xm.py) */

#define BLOCK 256
#define BLOCK_BYTES (3 + BLOCK / 2)
#define ELSEWHERE 0x80000000u   /* a window's place: none yet */

static const int16_t steps[89] = {
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173,
	190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
	2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
	18500, 20350, 22385, 24623, 27086, 29794, 32767 };

static const int8_t next_step[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static inline int within(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
static inline int8_t top(int v) { return (int8_t)(v >= 32640 ? 127 : (v + 128) >> 8); }
static inline int decode_one(const uint8_t *block, uint32_t i, int v, int *k)   /* i: from 1 */
{
	const int h = block[3 + (i - 1) / 2] >> (((i - 1) & 1) * 4), d = (steps[*k] * (2 * (h & 7) + 1)) >> 3, n = *k + next_step[h & 7];

	*k = n < 0 ? 0 : n > 88 ? 88 : n;
	return within(h & 8 ? v - d : v + d);
}

/* n more values from the i-th of the block on, into out unless it is NULL */
XMC_RAM static void decode(struct xmc_channel *c, const uint8_t *block, uint32_t i, uint32_t n, int8_t *out)
{
	const uint32_t end = i + n;
	int v = c->value, k = c->index;

	if (!i) {
		v = (int16_t)u16(block);
		k = block[2] > 88 ? 88 : block[2];
		if (out) *out++ = top(v);
		i++;
	}
	if (out) for (; i < end; i++) { v = decode_one(block, i, v, &k); *out++ = top(v); }
	else for (; i < end; i++) v = decode_one(block, i, v, &k);
	c->value = (int16_t)v;
	c->index = (uint8_t)k;
}

/* The window where pos is: cheap for the next one, else from the kept place before it. Behind its last value the one after it */
XMC_RAM static void window(struct xmc_channel *c)
{
	const uint32_t base = c->pos & ~(uint32_t)(XMC_WINDOW - 1), in = base % BLOCK;
	const uint8_t *const block = (const uint8_t *)c->data + base / BLOCK * BLOCK_BYTES;
	const uint32_t n = c->len - base < XMC_WINDOW ? c->len - base : XMC_WINDOW;

	if (base != c->from + XMC_WINDOW && in) {
		if (c->block != (uint16_t)(base / BLOCK)) {
			c->block = (uint16_t)(base / BLOCK);
			c->keeps = 0;
		}
		uint32_t k = in / 64 < c->keeps ? in / 64 : c->keeps;
		if (k) {
			c->value = c->kept[k - 1];
			c->index = c->kept_index[k - 1];
		}
		for (; k < in / 64; k++) {
			decode(c, block, k * 64, 64, NULL);
			c->kept[k] = c->value;
			c->kept_index[k] = c->index;
			c->keeps = (uint8_t)(k + 1);
		}
		decode(c, block, k * 64, in - k * 64, NULL);
	}
	decode(c, block, in, n, c->win);
	c->from = base;
	if (base + n >= c->len) return;
	if ((base + n) % BLOCK == 0) c->win[n] = top((int16_t)u16(block + BLOCK_BYTES));
	else {
		int k = c->index;
		c->win[n] = top(decode_one(block, in + n, c->value, &k));
	}
}
static inline void at_hand(struct xmc_channel *c) { if (c->four && c->pos - c->from >= XMC_WINDOW) window(c); }

static const uint8_t *track_of(const struct xmc *m, int pattern, int c)
{
	return m->samples_at + SAMPLE * m->samples + u16(m->tracks_at + 2 * u16(m->numbers_at + 2 * (pattern * m->channels + c)));
}

static void enter(struct xmc *m, int order, int row);

bool xmc_is(const uint8_t *file, size_t size) { return size > HEAD && !memcmp(file, "XMC2", 4); }

bool xmc_load(struct xmc *m, const uint8_t *f, size_t size, uint32_t rate)
{
	memset(m, 0, sizeof *m);
	if (!xmc_is(f, size)) return false;
	m->file = f;
	m->size = size;
	m->rate = rate;
	m->channels = (int)u16(f + 4);
	m->orders = (int)u16(f + 6);
	m->restart = (int)u16(f + 8);
	const uint32_t tracks = u16(f + 10);
	m->instruments = (int)u16(f + 12);
	m->samples = (int)u16(f + 14);
	m->linear = f[16] & 1;
	m->speed = (int)u16(f + 18);
	m->tempo = (int)u16(f + 20);
	m->length = (uint32_t)((uint64_t)u32(f + 26) * rate / 1000);
	if (m->channels < 1 || m->channels > XMC_CHANNELS || !m->orders || m->restart >= m->orders || !m->speed || m->tempo < 32) return false;
	m->order_at = f + HEAD;
	size_t at = HEAD + (size_t)m->orders;
	if (at + 2 > size) return false;
	m->patterns = (int)u16(f + at);
	m->rows_at = f + at + 2;
	m->numbers_at = m->rows_at + 2 * m->patterns;
	m->tracks_at = m->numbers_at + 2 * m->patterns * m->channels;
	const int sounding = (int)u16(f + 22);
	m->envelopes = (int)u16(f + 24);
	m->which_at = m->tracks_at + 2 * tracks;
	m->instruments_at = m->which_at + m->instruments;
	m->envelopes_at = m->instruments_at + INSTRUMENT * sounding;
	m->samples_at = m->envelopes_at + ENVELOPE * m->envelopes;
	if ((size_t)(m->samples_at - f) + (size_t)(SAMPLE * m->samples) > size) return false;
	for (int i = 0; i < m->orders; i++) if (m->order_at[i] >= m->patterns) return false;
	for (int i = 0; i < m->patterns; i++) if (!u16(m->rows_at + 2 * i) || u16(m->rows_at + 2 * i) > 256) return false;
	for (int i = 0; i < m->patterns * m->channels; i++) if (u16(m->numbers_at + 2 * i) >= tracks) return false;
	for (int i = 0; i < m->instruments; i++) if (m->which_at[i] != 255 && m->which_at[i] >= sounding) return false;
	for (int i = 0; i < m->samples; i++) {
		const uint8_t *const s = m->samples_at + SAMPLE * i;
		const uint32_t from = u32(s), len = u32(s + 4), loop = u32(s + 8), loop_len = u32(s + 12);
		const uint32_t left = len % BLOCK, bytes = s[18] & 4 ? len / BLOCK * BLOCK_BYTES + (left ? 3 + left / 2 : 0) : len;
		if (len > 0x7FFFFFFF || from > size || bytes > size - from || loop > len || loop_len > len - loop) return false;
	}
	for (int i = 0; i < 20; i++) m->title[i] = f[30 + i] >= 32 && f[30 + i] < 127 ? (char)f[30 + i] : ' ';
	for (int i = 19; i >= 0 && m->title[i] == ' '; i--) m->title[i] = 0;
	m->volume = 64;
	for (int i = 0; i < m->channels; i++) m->ch[i].held = true;
	enter(m, 0, 0);
	return true;
}

/* ---- the patterns */

struct track { const uint8_t *p; uint8_t empty, again; struct xmc_cell cell; };

static struct xmc_cell next_cell(const struct xmc *m, struct track *t)
{
	if (t->empty) { t->empty--; return (struct xmc_cell){0}; }
	if (t->again) { t->again--; return t->cell; }
	const uint8_t *p = t->p;
	if (p + 6 > m->file + m->size) return (struct xmc_cell){0};
	const uint8_t w = *p++;
	if (w < 0x80) {
		t->empty = w ? (uint8_t)(w - 1) : 0;
		t->p = p;
		return (struct xmc_cell){0};
	}
	t->cell.note = w & 1 ? *p++ : 0;
	t->cell.ins = w & 2 ? *p++ : 0;
	t->cell.vol = w & 4 ? *p++ : 0;
	t->cell.effect = w & 8 ? *p++ : 0;
	t->cell.param = w & 16 ? *p++ : 0;
	t->again = w >> 5 & 3;
	t->p = p;
	return t->cell;
}

static void enter(struct xmc *m, int order, int row)
{
	const int p = m->order_at[order];

	m->rows = (int)u16(m->rows_at + 2 * p);
	if (row >= m->rows) row = 0;
	m->next_order = order;
	m->next_row = row;
	for (int i = 0; i < m->channels; i++) {
		struct track t = { .p = track_of(m, p, i) };
		for (int r = 0; r < row; r++) next_cell(m, &t);
		m->ch[i].track = t.p;
		m->ch[i].empty = t.empty;
		m->ch[i].again = t.again;
		m->ch[i].cell = t.cell;
	}
}

void xmc_rows(const struct xmc *m, int c, int first, int n, struct xmc_cell *out)
{
	const int p = m->order_at[m->order], rows = (int)u16(m->rows_at + 2 * p);
	struct track t = { .p = track_of(m, p, c) };

	for (int r = first < 0 ? first : 0; r < first + n; r++) {
		const struct xmc_cell e = r >= 0 && r < rows ? next_cell(m, &t) : (struct xmc_cell){0};
		if (r >= first) out[r - first] = e;
	}
}

int xmc_rows_now(const struct xmc *m) { return (int)u16(m->rows_at + 2 * m->order_at[m->order]); }

/* ---- the notes */

static const uint8_t *instrument(const struct xmc *m, int ins)
{
	const int k = ins >= 1 && ins <= m->instruments ? m->which_at[ins - 1] : 255;
	return k != 255 ? m->instruments_at + INSTRUMENT * k : NULL;
}

static float period_of(const struct xmc *m, float note, int fine)      /* note 48: C-4 */
{
	if (m->linear) return 7680.0f - note * 64.0f - (float)fine * 0.5f;
	return 1712.0f * exp2f((48.0f - note - (float)fine * (1.0f / 128.0f)) * (1.0f / 12.0f));
}
static float limit(float p) { return p < 40.0f ? 40.0f : p > 31999.0f ? 31999.0f : p; }

/* Silent at once, without a click */
static void cut(struct xmc *m, struct xmc_channel *c)
{
	m->tail += c->last;
	c->last = 0.0f;
	c->data = NULL;
}

/* A note of the instrument that is set, its sample from its beginning or further on */
static bool begin(struct xmc *m, struct xmc_channel *c, int note, uint32_t from)
{
	const uint8_t *const i = instrument(m, c->ins);
	const int k = i && note >= 1 && note <= 96 ? i[note - 1] : 255;

	c->plays = c->ins;
	c->note = (uint8_t)note;
	cut(m, c);
	if (k >= m->samples) return false;
	const uint8_t *const s = m->samples_at + SAMPLE * k;
	const uint32_t len = u32(s + 4);
	c->kind = s[18] & 3 ? s[18] & 2 ? 2 : 1 : 0;
	c->loop = u32(s + 8);
	c->len = c->kind ? c->loop + u32(s + 12) : len;
	if (c->kind && c->len <= c->loop) { c->kind = 0; c->len = len; }
	c->base = s[16] > 64 ? 64 : s[16];
	c->fine = (int8_t)s[17];
	c->rel = (int8_t)s[20];
	c->frac = 0;
	c->back = false;
	c->pos = from;
	c->four = s[18] & 4;
	c->from = c->four ? ELSEWHERE : 0;
	c->keeps = 0;                   /* (another sample) */
	c->first = 0;
	if (from < c->len) {
		c->data = (const int8_t *)m->file + u32(s);
		if (c->kind == 1) {                     /* (what comes after its last value) */
			c->pos = c->loop;
			at_hand(c);
			c->first = (c->four ? c->win : c->data)[c->loop - c->from];
			c->pos = from;
		}
	}
	c->gain = -1.0f;                /* at once as loud as it shall be */
	c->period = c->out = limit(period_of(m, (float)(note - 1 + c->rel), c->fine));
	return true;
}

static void anew(const struct xmc *m, struct xmc_channel *c)
{
	const uint8_t *const i = instrument(m, c->plays);

	c->held = true;
	c->at = 0;
	c->fade = 32768;
	c->retrig_n = c->tremor_n = 0;
	if (!(c->vib_wave & 4)) c->vib_at = 0;
	if (!(c->trem_wave & 4)) c->trem_at = 0;
	c->auto_at = 0;
	c->auto_amp = i && !i[96 + 11] ? (uint16_t)(i[96 + 12] << 8) : 0;
}

static void let_go(const struct xmc *m, struct xmc_channel *c)
{
	const uint8_t *const i = instrument(m, c->plays);

	c->held = false;
	if (!i || !(i[96 + 8] & 1)) c->volume = 0;
}

static void louder(struct xmc_channel *c, int by)
{
	const int v = c->volume + by;
	c->volume = (int8_t)(v < 0 ? 0 : v > 64 ? 64 : v);
}
static int slide_of(uint8_t x) { return x >> 4 ? x >> 4 : -(x & 15); }

/* A cell's note, instrument and set volume; on the row's first tick, or late (EDx): then an empty note is the last one again.
 * A glide keeps the sample and the instrument that sound, and starts nothing where nothing does, as FastTracker's */
static void strike(struct xmc *m, struct xmc_channel *c, struct xmc_cell e, bool late)
{
	const bool glides = !late && (e.effect == 3 || e.effect == 5 || e.vol >> 4 == 15);
	const int note = late && !e.note ? c->note : e.note;

	if (e.ins) c->ins = e.ins;
	if (note == 97) let_go(m, c);
	else if (note && glides) c->target = limit(period_of(m, (float)(note - 1 + c->rel), c->fine));
	else if (note) {
		if (e.effect == 9 && e.param) c->offset = e.param;
		if (begin(m, c, note, e.effect == 9 ? c->offset * 256u : 0)) {
			if (e.effect == 14 && e.param >> 4 == 5) {
				c->fine = (int8_t)((e.param & 15) * 16 - 128);
				c->period = c->out = limit(period_of(m, (float)(note - 1 + c->rel), c->fine));
			}
			c->target = 0.0f;
		}
	}
	if (e.ins) c->volume = (int8_t)c->base;
	if ((e.ins || late) && note != 97) anew(m, c);
	if (e.vol >= 0x10 && e.vol <= 0x50) c->volume = (int8_t)(e.vol - 0x10);
}

static void keep(uint8_t *mem, uint8_t x) { if (x) *mem = x; }
static void keep_both(uint8_t *mem, uint8_t x)
{
	if (x & 0xF0) *mem = (uint8_t)((*mem & 15) | (x & 0xF0));
	if (x & 15) *mem = (uint8_t)((*mem & 0xF0) | (x & 15));
}

static void first(struct xmc *m, struct xmc_channel *c, struct xmc_cell e, int *jump, int *brk, int *back, int *hold)
{
	const int x = e.effect == 14 ? e.param >> 4 : -1, y = e.param & 15;

	if (c->was == 2 || (c->was == 1 && e.effect != 4 && e.effect != 6)) c->out = c->period;
	const uint8_t is = e.effect == 4 || e.effect == 6 ? 1 : e.effect == 0 && e.param ? 2 : e.effect == 7 ? 4 : 0;
	const bool on = is == 4 && c->was == 4 && !e.note && !e.ins && !e.vol;
	c->was = is;
	if (!(x == 13 && y)) strike(m, c, e, false);
	switch (e.vol >> 4) {
	case 8: louder(c, -(e.vol & 15)); break;
	case 9: louder(c, e.vol & 15); break;
	case 10: if (e.vol & 15) c->vib = (uint8_t)((c->vib & 15) | (e.vol & 15) << 4); break;
	case 11: if (e.vol & 15) c->vib = (uint8_t)((c->vib & 0xF0) | (e.vol & 15)); break;
	case 15: if (e.vol & 15) c->porta = (uint8_t)((e.vol & 15) << 4); break;
	}
	switch (e.effect) {
	case 1: keep(&c->up, e.param); break;
	case 2: keep(&c->down, e.param); break;
	case 3: keep(&c->porta, e.param); break;
	case 4: keep_both(&c->vib, e.param); break;
	case 5: case 6: case 10: keep(&c->slide, e.param); break;
	case 7: keep_both(&c->trem, e.param); break;
	case 11: *jump = e.param; break;
	case 12: c->volume = (int8_t)(e.param > 64 ? 64 : e.param); break;
	case 13: *brk = (e.param >> 4) * 10 + y; break;
	case 15:
		if (e.param >= 32) m->tempo = e.param;
		else if (e.param) m->speed = e.param;
		break;
	case 16: m->volume = e.param > 64 ? 64 : e.param; break;
	case 17: keep(&c->global, e.param); break;
	case 20: if (!e.param) let_go(m, c); break;
	case 21: c->at = e.param; break;
	case 27: keep_both(&c->retrig, e.param); break;
	case 29: keep(&c->tremor, e.param); break;
	case 33:
		if (y) c->extra = (uint8_t)y;
		if (e.param >> 4 == 1) c->period = c->out = limit(c->period - (float)c->extra);
		if (e.param >> 4 == 2) c->period = c->out = limit(c->period + (float)c->extra);
		break;
	case 14:
		switch (x) {
		case 1: keep(&c->fine_up, (uint8_t)y); c->period = c->out = limit(c->period - 4.0f * (float)c->fine_up); break;
		case 2: keep(&c->fine_down, (uint8_t)y); c->period = c->out = limit(c->period + 4.0f * (float)c->fine_down); break;
		case 4: c->vib_wave = (uint8_t)y; break;
		case 7: c->trem_wave = (uint8_t)y; break;
		case 6:
			if (!y) { c->loop_row = (uint8_t)m->row; break; }
			c->loops = c->loops ? (uint8_t)(c->loops - 1) : (uint8_t)y;
			if (c->loops) *back = c->loop_row;
			break;
		case 10: keep(&c->vol_up, (uint8_t)y); louder(c, c->vol_up); break;
		case 11: keep(&c->vol_down, (uint8_t)y); louder(c, -c->vol_down); break;
		case 12: if (!y) c->volume = 0; break;
		case 14: *hold = y; break;
		}
	}
	if (e.note || e.ins || e.vol || e.effect == 12) c->hushed = 0;
	if (!on) c->loud = c->hushed == c->volume + 1 ? 0.0f : (float)c->volume;
}

static void row(struct xmc *m)
{
	int jump = -1, brk = -1, back = -1, hold = 0;

	m->order = m->next_order;
	m->row = m->next_row;
	for (int i = 0; i < m->channels; i++) {
		struct xmc_channel *const c = &m->ch[i];
		struct track t = { c->track, c->empty, c->again, c->cell };
		const struct xmc_cell e = next_cell(m, &t);
		c->track = t.p;
		c->empty = t.empty;
		c->again = t.again;
		c->cell = t.cell;
		c->now = e;
		first(m, c, e, &jump, &brk, &back, &hold);
	}
	m->repeat = hold;
	if (back >= 0) { enter(m, m->order, back); return; }
	if (jump < 0 && brk < 0 && m->row + 1 < m->rows) { m->next_row = m->row + 1; return; }
	int order = jump >= 0 ? jump : m->order + 1;
	if (order >= m->orders) order = m->restart;
	for (int i = 0; i < m->channels; i++) m->ch[i].loop_row = 0;
	enter(m, order, brk >= 0 ? brk : 0);
}

static void glide(struct xmc_channel *c)
{
	const float by = 4.0f * (float)c->porta;

	if (c->target <= 0.0f) return;
	if (c->period < c->target) c->period = fminf(c->period + by, c->target);
	else c->period = fmaxf(c->period - by, c->target);
	c->out = c->period;
}

static float wave(uint8_t kind, uint8_t at)     /* at: 0..63; -255..255 */
{
	switch (kind & 3) {
	case 0: return 255.0f * sinf((float)at * (6.2831853f / 64.0f));
	case 1: return at & 32 ? (float)((at & 31) * 8) - 255.0f : (float)((at & 31) * 8);
	default: return at & 32 ? -255.0f : 255.0f;
	}
}

/* A tick's end: the envelope, the vibrato of the instrument; pitch and volume go to the mixer */
static void set(struct xmc *m, struct xmc_channel *c, float period, float volume)
{
	const uint8_t *const i = instrument(m, c->plays);
	float v = volume * (float)m->volume * (1.0f / 64.0f / 64.0f / 128.0f);

	if (i) {
		const uint8_t *const more = i + 96;     /* count of points, 2: sustain, loop's begin, end; 8: type; 10: vibrato */
		const uint8_t *const r = m->envelopes_at + ENVELOPE * more[9];
		const int n = more[9] >= m->envelopes ? 0 : more[0] > 12 ? 12 : more[0];
		if (!c->held) {
			const uint32_t out = u16(more + 14);
			c->fade = (uint16_t)(c->fade > out ? c->fade - out : 0);
		}
		v *= (float)c->fade * (1.0f / 32768.0f);
		if (more[8] & 1 && n) {
			int k = 0;
			while (k + 1 < n && c->at >= u16(r + 4 * (k + 1))) k++;
			const float y = (float)u16(r + 4 * k + 2);
			float e = y;
			if (k + 1 < n && c->at >= u16(r + 4 * k)) {
				const uint32_t x0 = u16(r + 4 * k), x1 = u16(r + 4 * (k + 1));
				if (x1 > x0) e += ((float)u16(r + 4 * (k + 1) + 2) - y) * (float)(c->at - x0) / (float)(x1 - x0);
			}
			v *= e > 64.0f ? 1.0f : e * (1.0f / 64.0f);
			const bool stays = more[8] & 2 && c->held && more[2] < n && c->at == u16(r + 4 * more[2]);
			if (!stays && c->at < u16(r + 4 * (n - 1))) c->at++;
			if (more[8] & 4 && more[4] < n && more[3] <= more[4] && c->at == u16(r + 4 * more[4])
				&& !(more[8] & 2 && more[2] == more[4])) c->at = (uint16_t)u16(r + 4 * more[3]);
		}
		const uint8_t kind = more[10], sweep = more[11], depth = more[12], speed = more[13];
		if (depth) {
			if (sweep && c->held && c->auto_amp < depth << 8) {
				const uint32_t a = c->auto_amp + ((uint32_t)depth << 8) / sweep;
				c->auto_amp = (uint16_t)(a > (uint32_t)depth << 8 ? (uint32_t)depth << 8 : a);
			}
			c->auto_at = (uint8_t)(c->auto_at + speed);
			const uint8_t p = c->auto_at;
			const float w = kind == 0 ? -64.0f * sinf((float)p * (6.2831853f / 256.0f)) : kind == 1 ? (p > 127 ? 64.0f : -64.0f)
				: kind == 2 ? (float)(((p >> 1) + 64) & 127) - 64.0f : (float)((-(p >> 1) + 64) & 127) - 64.0f;
			period += w * (float)c->auto_amp * (1.0f / 16384.0f);
		}
	}
	c->to = v < 0.0f ? 0.0f : v;
	if (c->gain < 0.0f) c->gain = c->to;
	c->by = (c->to - c->gain) * (1.0f / GLIDE);
	c->ramp = c->by != 0.0f ? GLIDE : 0;
	period = limit(period);
	const float hz = m->linear ? 8363.0f * exp2f((4608.0f - period) * (1.0f / 768.0f)) : 8363.0f * 1712.0f / period;
	const float step = hz * 65536.0f / (float)m->rate;
	c->step = c->period > 0.0f ? step < 4e6f ? (uint32_t)step : 4000000u : 0;
}

static void slide(struct xmc *m, struct xmc_channel *c, struct xmc_cell e, bool begins)
{

	if (!begins) {
		const int y = e.param & 15, t = m->tick;
		bool sways = false;

		if (e.effect == 14 && e.param >> 4 == 13 && t == y) strike(m, c, e, true);
		switch (e.vol >> 4) {
		case 6: louder(c, -(e.vol & 15)); break;
		case 7: louder(c, e.vol & 15); break;
		case 11: sways = true; break;
		case 15: glide(c); break;
		}
		switch (e.effect) {
		case 1: c->period = c->out = limit(c->period - 4.0f * (float)c->up); break;
		case 2: c->period = c->out = limit(c->period + 4.0f * (float)c->down); break;
		case 3: glide(c); break;
		case 4: sways = true; break;
		case 5: glide(c); louder(c, slide_of(c->slide)); break;
		case 6: sways = true; louder(c, slide_of(c->slide)); break;
		case 10: louder(c, slide_of(c->slide)); break;
		case 17: {
			const int v = m->volume + slide_of(c->global);
			m->volume = v < 0 ? 0 : v > 64 ? 64 : v;
			break;
		}
		case 20: if (t == e.param) let_go(m, c); break;
		case 27:
			if (++c->retrig_n >= (c->retrig & 15) && c->retrig & 15) {
				static const int8_t add[16] = { 0, -1, -2, -4, -8, -16, 0, 0, 0, 1, 2, 4, 8, 16, 0, 0 };
				const int how = c->retrig >> 4;
				c->retrig_n = 0;
				louder(c, add[how]);
				if (how == 6) c->volume = (int8_t)(c->volume * 2 / 3);
				if (how == 7) c->volume = (int8_t)(c->volume / 2);
				if (how == 14) louder(c, c->volume / 2);
				if (how == 15) louder(c, c->volume);
				if (c->note) begin(m, c, c->note, 0);
			}
			break;
		case 14:
			if (e.param >> 4 == 9 && y && t % y == 0 && c->note) { begin(m, c, c->note, 0); anew(m, c); }
			if (e.param >> 4 == 12 && t == y) c->volume = 0;
			break;
		}
		if (e.effect != 29) c->loud = c->hushed == c->volume + 1 ? 0.0f : (float)c->volume;
		if (e.effect == 0 && e.param) {
			const int k = (m->speed - t) % 3, up = k == 1 ? e.param >> 4 : k == 2 ? y : 0;
			c->out = m->linear ? c->period - 64.0f * (float)up : c->period * exp2f((float)-up * (1.0f / 12.0f));
		}
		if (sways) {
			c->out = c->period + wave(c->vib_wave, c->vib_at) * (float)(c->vib & 15) * (1.0f / 32.0f);
			c->vib_at = (uint8_t)((c->vib_at + (c->vib >> 4)) & 63);
		}
		if (e.effect == 7) {
			const float volume = c->loud + wave(c->trem_wave, c->trem_at) * (float)(c->trem & 15) * (1.0f / 64.0f);
			c->loud = volume < 0.0f ? 0.0f : volume > 64.0f ? 64.0f : volume;
			c->trem_at = (uint8_t)((c->trem_at + (c->trem >> 4)) & 63);
		}
		if (e.effect == 29) {
			const int on = (c->tremor >> 4) + 1, off = (c->tremor & 15) + 1;
			c->hushed = c->tremor_n < on ? 0 : (uint8_t)(c->volume + 1);
			c->loud = c->hushed ? 0.0f : (float)c->volume;
			if (++c->tremor_n >= on + off) c->tremor_n = 0;
		}
	}
	set(m, c, c->out, c->loud);
}

static void tick(struct xmc *m)
{
	const bool begins = !m->tick && !m->repeat;

	if (begins) row(m);
	else if (!m->tick) m->repeat--;
	for (int i = 0; i < m->channels; i++) slide(m, &m->ch[i], m->ch[i].now, begins);
	const uint32_t n = m->rate * 5 + m->rest, d = (uint32_t)m->tempo * 2;
	m->left = n / d;
	m->rest = n % d;
}

/* ---- the sound */


static void turn(struct xmc_channel *c)         /* past an end */
{
	const uint32_t n = c->len - c->loop;

	if (!c->kind) { c->data = NULL; return; }
	if (c->kind == 1) { c->pos = c->loop + (c->pos - c->loop) % n; return; }
	if (!c->back) {
		const uint32_t over = (c->pos - c->len) % n;
		c->pos = c->len - 1 - over;
	} else {
		const uint32_t over = (uint32_t)((int32_t)c->loop - 1 - (int32_t)c->pos) % n;
		c->pos = c->loop + over;
	}
	c->frac = 0xFFFF - c->frac;
	c->back = !c->back;
}

XMC_RAM static void mix(struct xmc *m, struct xmc_channel *c, float *out, int n)
{
	float last = 0.0f;

	if (c->ramp == 0) c->gain = c->to;
	while (n > 0 && c->data) {
		at_hand(c);
		const int8_t *const d = c->four ? c->win : c->data;
		const uint32_t base = c->from;
		if (c->pos + 1 >= c->len) {     /* the last value, before what the loop has next */
			const int a = d[c->pos - base], b = c->kind == 1 ? c->first : c->kind ? a : 0;
			last = (float)(a * 65536 + (b - a) * (int)c->frac) * (1.0f / 65536.0f) * c->gain;
			*out++ += last;
			n--;
			if (c->ramp) c->gain = --c->ramp ? c->gain + c->by : c->to;
			if (c->back) c->frac -= c->step;
			else c->frac += c->step;
			c->pos += (uint32_t)((int32_t)c->frac >> 16);
			c->frac &= 0xFFFF;
			if (c->back ? (int32_t)c->pos < (int32_t)c->loop : c->pos >= c->len) turn(c);
			continue;
		}
		/* as many as come from what is at hand, up to an end, in the same direction and with the same change of volume */
		uint32_t low = !c->back ? c->pos : c->loop > base ? c->loop : base, high = c->four && base + XMC_WINDOW < c->len ? base + XMC_WINDOW : c->len - 1;
		if (c->pos - low > 0x3FFF) low = c->pos - 0x3FFF;
		if (high - c->pos > 0x3FFF) high = c->pos + 0x3FFF;
		const int8_t *const from = d + (low - base);
		uint32_t at = (c->pos - low) << 16 | c->frac, k = (uint32_t)n;
		const uint32_t step = c->step;
		if (step) {
			const uint32_t most = c->back ? at / step + 1 : (((high - low) << 16) - at + step - 1) / step;
			if (most < k) k = most;
		}
		if (c->ramp && c->ramp < k) k = c->ramp;
		const uint32_t by = c->back ? 0u - step : step, count = k;
		const float change = c->ramp ? c->by * (1.0f / 65536.0f) : 0.0f;
		float gain = c->gain * (1.0f / 65536.0f), v = 0.0f;
		for (; k; k--) {
			const int8_t *const p = from + (at >> 16);
			const int a = p[0];
			v = (float)(a * 65536 + (p[1] - a) * (int)(at & 0xFFFF)) * gain;
			*out++ += v;
			gain += change;
			at += by;
		}
		last = v;
		n -= (int)count;
		if (c->ramp) {
			c->ramp = (uint8_t)(c->ramp - count);
			c->gain = c->ramp ? gain * 65536.0f : c->to;
		}
		c->pos = low + (uint32_t)((int32_t)at >> 16);
		c->frac = at & 0xFFFF;
		if (c->back ? (int32_t)c->pos < (int32_t)c->loop : c->pos >= c->len) turn(c);
	}
	c->last = last;
	if (c->data) return;
	for (; n > 0; n--) *out++ += last *= DIES;      /* it ended here */
	c->last = 0.0f;
	m->tail += last;
}

void xmc_run(struct xmc *m, float *out, int n)
{
	memset(out, 0, (size_t)n * sizeof *out);
	while (n > 0) {
		if (!m->left) tick(m);
		const int k = (uint32_t)n < m->left ? n : (int)m->left;
		float tail = fabsf(m->tail) > 1e-4f ? m->tail : 0.0f;
		m->tail = 0.0f;
		for (int i = 0; tail != 0.0f && i < k; i++) {
			tail *= DIES;
			out[i] += tail;
			if (fabsf(tail) < 1e-4f) tail = 0.0f;
		}
		for (int i = 0; i < m->channels; i++) {
			struct xmc_channel *const c = &m->ch[i];
			if (!c->data) continue;
			if (m->mute >> i & 1) { c->last = c->gain = c->to = 0.0f; c->ramp = 0; }
			if (c->to == 0.0f && c->gain == 0.0f && !c->step) continue;
			mix(m, c, out, k);
		}
		m->tail += tail;
		out += k;
		n -= k;
		m->played += (uint32_t)k;
		m->left -= (uint32_t)k;
		if (!m->left && ++m->tick >= m->speed) m->tick = 0;
	}
}

void xmc_look(const struct xmc *m, int channel, float *out, int n, float samples)
{
	struct xmc_channel c = m->ch[channel];
	const uint32_t by = (uint32_t)((float)c.step * samples / (float)n);

	for (int i = 0; i < n; i++) {
		if (c.data) at_hand(&c);
		out[i] = c.data ? (float)(c.four ? c.win : c.data)[c.pos - c.from] * c.gain : 0.0f;
		if (!c.data) continue;
		if (!c.back) {
			c.frac += by & 0xFFFF;
			c.pos += (by >> 16) + (c.frac >> 16);
			c.frac &= 0xFFFF;
			if (c.pos >= c.len) turn(&c);
		} else {
			c.pos -= by >> 16;
			if ((int32_t)c.pos < (int32_t)c.loop) turn(&c);
		}
	}
}
