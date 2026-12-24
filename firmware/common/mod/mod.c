/* The Amiga's .mod files, see mod.h. As ProTracker 2.3 plays them: a row has `speed` ticks; on the first the notes and
 * the effects that are done once, on the others the slides. */
#include "mod.h"

#include <math.h>
#include <string.h>

#define PAULA 3546895.0f        /* PAL: a period of 1 is so many samples a second */
#define HEAD 1084

static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }

static int channels_of(const uint8_t *t)
{
	if (!memcmp(t, "M.K.", 4) || !memcmp(t, "M!K!", 4) || !memcmp(t, "FLT4", 4) || !memcmp(t, "4CHN", 4)) return 4;
	if (!memcmp(t + 1, "CHN", 3) && t[0] >= '1' && t[0] <= '8') return t[0] - '0';
	return 0;
}

static const uint8_t *cell_at(const struct mod *m, int pattern, int row, int c)
{
	return m->file + HEAD + (pattern * 64 + row) * m->channels * 4 + c * 4;
}

static void start(struct mod *m)
{
	memset(m->ch, 0, sizeof m->ch);
	memset(m->been, 0, sizeof m->been);
	m->order = m->row = m->tick = m->next_order = m->next_row = m->repeat = 0;
	m->speed = 6;
	m->tempo = 125;
	m->left = m->rest = m->played = 0;
	m->ended = false;
}

bool mod_load(struct mod *m, const uint8_t *file, size_t size, uint32_t rate)
{
	memset(m, 0, sizeof *m);
	if (size < HEAD || !(m->channels = channels_of(file + 1080))) return false;
	m->file = file;
	m->rate = rate;
	m->orders = file[950];
	if (!m->orders || m->orders > 128) return false;
	for (int i = 0; i < 128; i++) {         /* all 128: patterns stored but not played count, too */
		if (file[952 + i] > 127) {
			if (i < m->orders) return false;
			continue;               /* rubbish behind the song */
		}
		if (file[952 + i] >= m->patterns) m->patterns = file[952 + i] + 1;
	}
	size_t at = HEAD + (size_t)m->patterns * 256 * (size_t)m->channels;
	if (at > size) return false;
	for (int i = 1; i <= 31; i++) {
		const uint8_t *const h = file + 20 + (i - 1) * 30;
		struct mod_sample *const s = &m->sample[i];
		const uint32_t len = be16(h + 22) * 2;
		s->data = (const int8_t *)file + at;
		s->len = len < size - at ? len : (uint32_t)(size - at);
		at += s->len;
		s->finetune = (int8_t)((h[24] & 15) ^ 8);
		s->finetune = (int8_t)(s->finetune - 8);
		s->volume = h[25] > 64 ? 64 : h[25];
		s->loop = be16(h + 26) * 2;
		s->loop_len = be16(h + 28) * 2;
		if (s->loop_len <= 2 || s->loop >= s->len) s->loop = s->loop_len = 0;
		else if (s->loop + s->loop_len > s->len) s->loop_len = s->len - s->loop;
	}
	/* ProTracker's three octaves; a file with notes beyond them comes from another tracker, with wider limits */
	m->low = 113.0f;
	m->high = 856.0f;
	for (const uint8_t *p = cell_at(m, 0, 0, 0), *const end = cell_at(m, m->patterns, 0, 0); p < end; p += 4) {
		const uint32_t period = be16(p) & 0xFFF;
		if (period && (period < 108 || period > 907)) { m->low = 28.0f; m->high = 3424.0f; }
	}
	for (int i = 0; i < 20; i++) m->title[i] = file[i] >= 32 && file[i] < 127 ? (char)file[i] : ' ';
	for (int i = 19; i >= 0 && m->title[i] == ' '; i--) m->title[i] = 0;
	start(m);
	return true;
}

/* ---- the notes */

static float limit(const struct mod *m, float period) { return period < m->low ? m->low : period > m->high ? m->high : period; }

static float tuned(uint32_t period, int finetune) { return finetune ? roundf((float)period * exp2f((float)finetune * (-1.0f / 96.0f))) : (float)period; }

static void strike(struct mod_channel *c, const struct mod_sample *s, float period, uint32_t from)
{
	c->period = period;
	c->struck = true;
	c->pos = c->frac = 0;
	if (!(c->vib_wave & 4)) c->vib_at = 0;
	if (!(c->trem_wave & 4)) c->trem_at = 0;
	c->data = s->len > 2 ? s->data : NULL;
	c->len = s->loop ? s->loop + s->loop_len : s->len;      /* the first time from its very beginning */
	c->then = s->loop_len ? s->data + s->loop : NULL;
	c->then_len = s->loop_len;
	if (from >= c->len) {
		c->data = c->then;
		c->len = c->then_len;
	} else {
		c->pos = from;
	}
}

static const uint8_t sine[32] = { 0, 24, 49, 74, 97, 120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253,
	255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97, 74, 49, 24 };
/* -255..255; at: 0..63 */
static int wave(uint8_t kind, uint8_t at)
{
	int v;

	switch (kind & 3) {
	case 0: v = sine[at & 31]; break;
	case 1: v = (at & 31) * 8; if (at & 32) v = 255 - v; break;
	default: v = 255;
	}
	return at & 32 ? -v : v;
}

static void slide_volume(struct mod_channel *c, int by)
{
	const int v = c->volume + by;
	c->volume = (int8_t)(v < 0 ? 0 : v > 64 ? 64 : v);
}
static int slide_of(uint8_t param) { return param >> 4 ? param >> 4 : -(param & 15); }

/* A row's first tick. jump, brk: where it goes on, if not at the next row; -1: nothing said */
static void first(struct mod *m, struct mod_channel *c, const uint8_t *cell, int *jump, int *brk, int *hold)
{
	const uint32_t period = be16(cell) & 0xFFF;
	const int inst = (cell[0] & 0xF0) | cell[2] >> 4;

	c->effect = cell[2] & 15;
	c->param = cell[3];
	const int x = c->effect == 14 ? c->param >> 4 : -1, y = c->param & 15;
	c->late = 0;
	if (inst && inst <= 31) {
		const struct mod_sample *const s = &m->sample[inst];
		c->sample = (uint8_t)inst;
		c->finetune = s->finetune;
		c->volume = (int8_t)s->volume;
		if (!period) {          /* without a note: at the end of what sounds this one's loop follows, as on the Amiga */
			c->then = s->loop_len ? s->data + s->loop : NULL;
			c->then_len = s->loop_len;
			if (!c->data) {
				c->data = c->then;
				c->len = c->then_len;
				c->pos = c->frac = 0;
			}
		}
	}
	if (x == 5) c->finetune = (int8_t)((y ^ 8) - 8);
	if (period) {
		const float p = tuned(period, c->finetune);
		if ((c->effect == 3 || c->effect == 5) && c->period > 0.0f) c->target = p;
		else if (x == 13 && y) c->late = (uint16_t)period;
		else {
			if (c->effect == 9 && c->param) c->offset = c->param;
			strike(c, &m->sample[c->sample], p, c->effect == 9 ? c->offset * 256u : 0);
		}
	}
	switch (c->effect) {
	case 3: if (c->param) c->porta = c->param; break;
	case 4:
		if (c->param & 0xF0) c->vibrato = (uint8_t)((c->vibrato & 15) | (c->param & 0xF0));
		if (c->param & 15) c->vibrato = (uint8_t)((c->vibrato & 0xF0) | (c->param & 15));
		break;
	case 7:
		if (c->param & 0xF0) c->tremolo = (uint8_t)((c->tremolo & 15) | (c->param & 0xF0));
		if (c->param & 15) c->tremolo = (uint8_t)((c->tremolo & 0xF0) | (c->param & 15));
		break;
	case 11: *jump = c->param; *brk = 0; break;
	case 12: c->volume = (int8_t)(c->param > 64 ? 64 : c->param); break;
	case 13:
		*brk = (c->param >> 4) * 10 + y;
		if (*brk > 63) *brk = 0;
		break;
	case 15:
		if (!c->param) m->ended = true;         /* "stop" */
		else if (c->param < 32) m->speed = c->param;
		else m->tempo = c->param;
		break;
	case 14:
		switch (x) {
		case 1: c->period = limit(m, c->period - (float)y); break;
		case 2: c->period = limit(m, c->period + (float)y); break;
		case 4: c->vib_wave = (uint8_t)y; break;
		case 7: c->trem_wave = (uint8_t)y; break;
		case 6:
			if (!y) { c->loop_row = (uint8_t)m->row; break; }
			if (c->loops) c->loops--;
			else c->loops = (uint8_t)y;
			if (c->loops) {
				*jump = -2 - c->loop_row;
				for (int r = c->loop_row; r <= m->row; r++) m->been[m->order][r >> 3] &= (uint8_t)~(1u << (r & 7));
			}
			break;
		case 10: slide_volume(c, y); break;
		case 11: slide_volume(c, -y); break;
		case 12: if (!y) c->volume = 0; break;
		case 14: *hold = y; break;
		}
	}
}

static void row(struct mod *m)
{
	int jump = -1, brk = -1, hold = 0;

	m->order = m->next_order;
	m->row = m->next_row;
	uint8_t *const b = &m->been[m->order][m->row >> 3], bit = (uint8_t)(1u << (m->row & 7));
	if (*b & bit) {                         /* round again */
		m->ended = true;
		memset(m->been, 0, sizeof m->been);
	}
	*b |= bit;
	for (int i = 0; i < m->channels; i++) first(m, &m->ch[i], cell_at(m, m->file[952 + m->order], m->row, i), &jump, &brk, &hold);
	m->repeat = hold;
	if (jump <= -2) {                       /* a loop inside the pattern */
		m->next_row = -2 - jump;
		return;
	}
	m->next_row = brk >= 0 ? brk : m->row + 1;
	if (jump >= 0) m->next_order = jump;
	else if (brk >= 0 || m->next_row > 63) m->next_order = m->order + 1;
	if (m->next_row > 63) m->next_row = 0;
	if (m->next_order >= m->orders) m->next_order = 0;
}

static void to_target(struct mod_channel *c)
{
	if (c->target <= 0.0f) return;
	if (c->period < c->target) c->period = fminf(c->period + (float)c->porta, c->target);
	else c->period = fmaxf(c->period - (float)c->porta, c->target);
}

/* The other ticks */
static void slide(struct mod *m, struct mod_channel *c)
{
	const int x = c->param >> 4, y = c->param & 15;

	switch (c->effect) {
	case 1: c->period = limit(m, c->period - (float)c->param); break;
	case 2: c->period = limit(m, c->period + (float)c->param); break;
	case 5: slide_volume(c, slide_of(c->param)); to_target(c); break;
	case 3: to_target(c); break;
	case 6:
	case 10: slide_volume(c, slide_of(c->param)); break;
	case 14:
		if (x == 9 && y && m->tick % y == 0) strike(c, &m->sample[c->sample], c->period, 0);
		if (x == 12 && m->tick == y) c->volume = 0;
		if (x == 13 && m->tick == y && c->late) strike(c, &m->sample[c->sample], tuned(c->late, c->finetune), 0);
		break;
	}
}

/* What the tick sounds like: pitch and volume. On a row's first tick (sway false) nothing sways */
static void set(const struct mod *m, struct mod_channel *c, bool sway)
{
	static const float up[16] = { 1.0f, 0.943874f, 0.890899f, 0.840896f, 0.793701f, 0.749154f, 0.707107f, 0.667420f,
		0.629961f, 0.594604f, 0.561231f, 0.529732f, 0.5f, 0.471937f, 0.445449f, 0.420448f };
	float p = c->period, v = (float)c->volume;

	if (c->effect == 0 && c->param && m->tick % 3) p *= up[m->tick % 3 == 1 ? c->param >> 4 : c->param & 15];
	if (sway && (c->effect == 4 || c->effect == 6)) {
		p += (float)(wave(c->vib_wave, c->vib_at) * (c->vibrato & 15) / 128);
		c->vib_at = (uint8_t)((c->vib_at + (c->vibrato >> 4)) & 63);
	}
	if (sway && c->effect == 7) {
		v += (float)(wave(c->trem_wave, c->trem_at) * (c->tremolo & 15) / 64);
		c->trem_at = (uint8_t)((c->trem_at + (c->tremolo >> 4)) & 63);
	}
	c->gain = (v < 0.0f ? 0.0f : v > 64.0f ? 64.0f : v) * (1.0f / 64.0f / 128.0f);
	c->step = p >= 14.0f ? (uint32_t)(PAULA * 65536.0f / (float)m->rate / p) : 0;
}

static void tick(struct mod *m)
{
	const bool begins = !m->tick && !m->repeat;

	if (begins) row(m);
	else {
		if (!m->tick) m->repeat--;
		for (int i = 0; i < m->channels; i++) slide(m, &m->ch[i]);
	}
	for (int i = 0; i < m->channels; i++) set(m, &m->ch[i], !begins);
	const uint32_t n = m->rate * 5 + m->rest, d = (uint32_t)m->tempo * 2;
	m->left = n / d;
	m->rest = n % d;
}
static void tick_over(struct mod *m) { if (++m->tick >= m->speed) m->tick = 0; }

/* ---- the sound */

/* The piece is over: the next */
static void go_on(struct mod_channel *c)
{
	const uint32_t over = c->pos - c->len;

	c->data = c->then;
	c->len = c->then_len;
	c->pos = c->data ? over % c->len : 0;
}

static void mix(struct mod_channel *c, float *out, int n)
{
	while (n > 0 && c->data) {
		if (c->pos + 1 >= c->len) {             /* its last sample: towards what follows */
			const float a = (float)c->data[c->pos], b = c->then ? (float)c->then[0] : 0.0f;
			*out++ += (a + (b - a) * ((float)c->frac * (1.0f / 65536.0f))) * c->gain;
			n--;
			c->frac += c->step;
			c->pos += c->frac >> 16;
			c->frac &= 0xFFFF;
			if (c->pos >= c->len) go_on(c);
			continue;
		}
		const int8_t *const d = c->data;
		const uint32_t end = c->len - 1, step = c->step;
		const float gain = c->gain;
		uint32_t pos = c->pos, frac = c->frac;
		for (; n > 0 && pos < end; n--) {
			const float a = (float)d[pos], b = (float)d[pos + 1];
			*out++ += (a + (b - a) * ((float)frac * (1.0f / 65536.0f))) * gain;
			frac += step;
			pos += frac >> 16;
			frac &= 0xFFFF;
		}
		c->pos = pos;
		c->frac = frac;
		if (pos >= c->len) go_on(c);
	}
}

void mod_run(struct mod *m, float *out, int n)
{
	memset(out, 0, (size_t)n * sizeof *out);
	while (n > 0) {
		if (!m->left) tick(m);
		const int k = (uint32_t)n < m->left ? n : (int)m->left;
		for (int i = 0; i < m->channels; i++) mix(&m->ch[i], out, k);
		out += k;
		n -= k;
		m->played += (uint32_t)k;
		m->left -= (uint32_t)k;
		if (!m->left) tick_over(m);
	}
}

uint32_t mod_length(struct mod *m)
{
	uint32_t n = 0;

	start(m);
	/* (an hour at most: a song that loops in a pattern without an end) */
	while (n < m->rate * 3600u) {
		tick(m);
		if (m->ended) break;
		n += m->left;
		tick_over(m);
	}
	start(m);
	return n;
}

/* ---- the picture */

struct mod_cell mod_cell(const struct mod *m, int r, int c)
{
	const uint8_t *const p = cell_at(m, m->file[952 + m->order], r, c);
	const uint32_t period = be16(p) & 0xFFF;

	return (struct mod_cell){ period ? (int)lroundf(60.0f - 12.0f * log2f((float)period / 428.0f)) : -1,
		(uint8_t)((p[0] & 0xF0) | p[2] >> 4), p[2] & 15, p[3] };
}

void mod_look(const struct mod *m, int channel, float *out, int n, float samples)
{
	struct mod_channel c = m->ch[channel];

	const float by = (float)c.step * (1.0f / 65536.0f) * samples / (float)n;
	float at = (float)c.pos;
	for (int i = 0; i < n; i++, at += by) {
		while (c.data && at >= (float)c.len) {
			at -= (float)c.len;
			c.data = c.then;
			c.len = c.then_len;
		}
		out[i] = c.data ? (float)c.data[(uint32_t)at] * c.gain : 0.0f;
	}
}
