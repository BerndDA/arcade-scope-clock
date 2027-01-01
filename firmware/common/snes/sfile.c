/* sfile.h */
#include "sfile.h"

#include <string.h>

bool sfile_heard(struct sfile_heard *h, uint8_t adr, uint8_t val, struct sfile_ask *a)
{
	if (adr == SFILE_BEGIN) { h->b[0] = val; h->n = 1; return false; }
	if (adr != SFILE_MORE || !h->n) return false;
	h->b[h->n++] = val;
	if (h->n < 4) return false;
	const uint32_t len = h->b[2] | (uint32_t)h->b[3] << 8;
	if (h->b[0] != SFILE_FILE || len < 6 || len > 5 + SFILE_NAME) { h->n = 0; return false; }
	if (h->n < 4 + len + 4) return false;
	h->n = 0;
	if (sload_crc(0, h->b, 4 + len) != sfile_get(h->b + 4 + len)) return false;
	a->number = h->b[1];
	a->from = sfile_get(h->b + 4);
	a->speed = h->b[8];
	memcpy(a->name, h->b + 9, len - 5);
	a->name[len - 5] = 0;
	return true;
}

uint32_t sfile_pack(uint8_t *out, uint8_t what, uint8_t number, uint32_t len)
{
	out[0] = SFILE_HEAD; out[1] = what; out[2] = number;
	out[3] = (uint8_t)len; out[4] = (uint8_t)(len >> 8);
	sfile_put(out + 5 + len, sload_crc(0, out + 1, 4 + len));
	return len + SFILE_ROUND;
}

uint32_t sfile_request(uint8_t *out, const struct sfile_ask *a)
{
	const uint32_t n = (uint32_t)strlen(a->name), len = 5 + n;

	if (!n || n > SFILE_NAME) return 0;
	out[0] = SFILE_FILE; out[1] = a->number; out[2] = (uint8_t)len; out[3] = 0;
	sfile_put(out + 4, a->from);
	out[8] = a->speed;
	memcpy(out + 9, a->name, n);
	sfile_put(out + 4 + len, sload_crc(0, out, 4 + len));
	return 4 + len + 4;
}

bool sfile_take(struct sfile_rx *r, uint32_t wr, void (*take)(uint32_t at, const uint8_t *d, uint32_t n))
{
	uint8_t *const b = r->b;

	if (wr - r->rd > r->mask + 1) { r->rd = wr; r->gaps++; return true; }   /* it went round: the clock was too late */
	while (wr - r->rd >= SFILE_ROUND) {
		for (uint32_t i = 0; i < 5; i++) b[i] = r->ring[(r->rd + i) & r->mask];
		const uint32_t len = b[3] | (uint32_t)b[4] << 8;
		if (b[0] != SFILE_HEAD || (b[1] != SFILE_IS && b[1] != SFILE_DATA) || b[2] != r->ask.number || len < 5 || len > SFILE_MOST + 4) { r->rd++; continue; }
		if (wr - r->rd < len + SFILE_ROUND) return false;
		for (uint32_t i = 5; i < len + SFILE_ROUND; i++) b[i] = r->ring[(r->rd + i) & r->mask];
		if (sload_crc(0, b + 1, 4 + len) != sfile_get(b + 5 + len)) { r->rd++; r->bad++; continue; }
		r->rd += len + SFILE_ROUND;
		if (b[1] == SFILE_IS) {
			r->result = b[5];
			if (r->result == SFILE_OK && !r->known) { r->size = sfile_get(b + 6); r->known = true; }
			continue;
		}
		const uint32_t at = sfile_get(b + 5), n = len - 4;
		if (!r->known || at > r->got) { r->gaps++; return true; }
		if (at < r->got) continue;
		r->crc = sload_crc(r->crc, b + 9, n);
		if (take) take(at, b + 9, n);
		r->got += n;
	}
	return false;
}
