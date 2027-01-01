/* sfile.h */
#include "sfile.h"

#include <string.h>

static bool fills(uint8_t what) { return what == SFILE_PART || what == SFILE_WHOLE || what == SFILE_AWAY; }

bool sfile_heard(struct sfile_heard *h, uint8_t adr, uint8_t val, struct sfile_ask *a)
{
	if (adr == SFILE_BEGIN) { h->b[0] = val; h->n = 1; return false; }
	if (adr != SFILE_MORE || !h->n) return false;
	h->b[h->n++] = val;
	if (h->n < 4) return false;
	const uint32_t len = h->b[2] | (uint32_t)h->b[3] << 8;
	const bool write = h->b[0] == SFILE_WRITE || fills(h->b[0]);
	const bool song = h->b[0] == SFILE_SONG, dac = h->b[0] == SFILE_DAC;
	if ((h->b[0] != SFILE_FILE && !write && !song && !dac) || len < (write ? 12 : dac ? 5 : 6) || len > (write ? 10 + SFILE_NAME + SFILE_BYTES : 5 + SFILE_NAME)) { h->n = 0; return false; }
	if (h->n < 4 + len + 4) return false;
	h->n = 0;
	if (sload_crc(0, h->b, 4 + len) != sfile_get(h->b + 4 + len)) return false;
	const uint32_t at = write ? 14 : 9, name = write ? h->b[13] : len - 5;
	if (!name != dac || name > SFILE_NAME || at + name > 4 + len) return false;
	a->number = h->b[1];
	a->write = write;
	a->fill = fills(h->b[0]) ? h->b[0] : 0;
	a->song = song;
	a->dac = dac;
	a->from = sfile_get(h->b + 4);
	a->speed = h->b[8];
	memcpy(a->name, h->b + at, name);
	a->name[name] = 0;
	a->size = write ? sfile_get(h->b + 9) : 0;
	a->data = h->b + at + name;
	a->n = 4 + len - at - name;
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
	const uint32_t n = (uint32_t)strlen(a->name), at = a->write ? 14 : 9, len = at - 4 + n + (a->write ? a->n : 0);

	if (!n != a->dac || n > SFILE_NAME || (a->write && (!a->n || a->n > SFILE_BYTES))) return 0;
	out[0] = a->write ? a->fill ? a->fill : SFILE_WRITE : a->song ? SFILE_SONG : a->dac ? SFILE_DAC : SFILE_FILE; out[1] = a->number; out[2] = (uint8_t)len; out[3] = (uint8_t)(len >> 8);
	sfile_put(out + 4, a->from);
	out[8] = a->speed;
	if (a->write) {
		sfile_put(out + 9, a->size);
		out[13] = (uint8_t)n;
		memcpy(out + at + n, a->data, a->n);
	}
	memcpy(out + at, a->name, n);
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
		if (b[0] != SFILE_HEAD || (b[1] != SFILE_IS && b[1] != SFILE_DATA && b[1] != SFILE_SONG) || b[2] != r->ask.number || len < 5 || len > SFILE_MOST + 4) { r->rd++; continue; }
		if (wr - r->rd < len + SFILE_ROUND) return false;
		for (uint32_t i = 5; i < len + SFILE_ROUND; i++) b[i] = r->ring[(r->rd + i) & r->mask];
		if (sload_crc(0, b + 1, 4 + len) != sfile_get(b + 5 + len)) { r->rd++; r->bad++; continue; }
		r->rd += len + SFILE_ROUND;
		if (b[1] == SFILE_SONG) {
			if (r->song) r->song(b + 5, len);
			continue;
		}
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
