/* told.h */
#include "told.h"

#include <string.h>

static void put16(uint8_t *b, int v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static int get16(const uint8_t *b) { return b[0] | b[1] << 8; }
static uint32_t length(uint8_t state, uint32_t channels)
{
	return TOLD_HEAD + (state == TOLD_PLAYS || state == TOLD_WAITS ? channels * (SCOPE_MOD_WAVE + SCOPE_MOD_ROWS * (channels <= 4 ? 2u : 1u)) : 0u);
}

uint32_t told_pack(uint8_t out[TOLD_MOST], const struct told *t)
{
	const int n = t->s.channels;
	const uint32_t len = length(t->state, (uint32_t)n);
	uint8_t *at = out + TOLD_HEAD;

	out[0] = t->state; out[1] = t->result; out[2] = (uint8_t)n; out[3] = t->busy;
	put16(out + 4, t->s.row); put16(out + 6, t->s.rows); put16(out + 8, t->s.seconds); put16(out + 10, t->s.length);
	memcpy(out + 12, t->title, 20);
	out[32] = t->late;
	if (len == TOLD_HEAD) return len;
	for (int c = 0; c < n; c++, at += SCOPE_MOD_WAVE) memcpy(at, t->s.wave[c], SCOPE_MOD_WAVE);
	for (int r = 0; r < SCOPE_MOD_ROWS; r++)
		for (int c = 0; c < n; c++) {
			*at++ = t->s.cell[r][c].note;
			if (n <= 4) *at++ = t->s.cell[r][c].sample;
		}
	return len;
}

bool told_read(struct told *t, const uint8_t *b, uint32_t n)
{
	if (n < TOLD_HEAD || b[0] >= TOLD_STATES || b[2] > SCOPE_MOD_CHANNELS || n != length(b[0], b[2])) return false;
	const int channels = b[2];
	const uint8_t *at = b + TOLD_HEAD;

	t->state = b[0]; t->result = b[1]; t->busy = b[3]; t->late = b[32];
	t->s.channels = channels;
	t->s.row = get16(b + 4); t->s.rows = get16(b + 6); t->s.seconds = get16(b + 8); t->s.length = get16(b + 10);
	memcpy(t->title, b + 12, 20);
	t->title[20] = 0;
	t->s.title = t->title;
	if (n == TOLD_HEAD) return true;
	for (int c = 0; c < channels; c++, at += SCOPE_MOD_WAVE) memcpy(t->s.wave[c], at, SCOPE_MOD_WAVE);
	for (int r = 0; r < SCOPE_MOD_ROWS; r++)
		for (int c = 0; c < channels; c++) {
			t->s.cell[r][c].note = *at++;
			t->s.cell[r][c].sample = channels <= 4 ? *at++ : 0;
		}
	return true;
}
