/* Standard MIDI files, see smf.h */
#include "smf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct raw { uint64_t tick; uint32_t order; uint32_t tempo; uint8_t status, d1, d2; };
static struct raw *raw;
static int raw_n, raw_cap;

static void add(uint64_t tick, uint8_t st, uint8_t d1, uint8_t d2, uint32_t tempo)
{
	if (raw_n == raw_cap) {
		raw_cap = raw_cap ? raw_cap * 2 : 4096;
		raw = realloc(raw, (size_t)raw_cap * sizeof *raw);
		if (!raw) abort();
	}
	raw[raw_n] = (struct raw){tick, (uint32_t)raw_n, tempo, st, d1, d2};
	raw_n++;
}

static int cmp(const void *a, const void *b)
{
	const struct raw *x = a, *y = b;
	if (x->tick != y->tick) return x->tick < y->tick ? -1 : 1;
	return x->order < y->order ? -1 : 1;
}

static uint32_t be(const uint8_t *p, int n)
{
	uint32_t v = 0;
	while (n--) v = v << 8 | *p++;
	return v;
}

static uint32_t varlen(const uint8_t **p, const uint8_t *end)
{
	uint32_t v = 0;
	for (int i = 0; i < 4 && *p < end; i++) {
		uint8_t b = *(*p)++;
		v = v << 7 | (b & 0x7F);
		if (!(b & 0x80)) break;
	}
	return v;
}

static void track(const uint8_t *p, const uint8_t *end)
{
	uint64_t tick = 0;
	uint8_t run = 0;

	while (p < end) {
		tick += varlen(&p, end);
		if (p >= end) return;
		uint8_t st = *p;
		if (st & 0x80) p++;
		else st = run;
		if (st == 0xFF) {
			if (p >= end) return;
			uint8_t type = *p++;
			uint32_t n = varlen(&p, end);
			if (n > (size_t)(end - p)) return;
			if (type == 0x51 && n == 3) add(tick, 0xFF, 0, 0, be(p, 3));
			if (type == 0x2F) return;
			p += n;
		} else if (st == 0xF0 || st == 0xF7) {
			uint32_t n = varlen(&p, end);
			if (n > (size_t)(end - p)) return;
			p += n;
		} else if (st >= 0x80 && st < 0xF0) {
			int n = (st & 0xE0) == 0xC0 ? 1 : 2;
			if (end - p < n) return;
			run = st;
			add(tick, st, p[0], n == 2 ? p[1] : 0, 0);
			p += n;
		} else {
			return;   /* broken */
		}
	}
}

struct smf_event *smf_read(const uint8_t *d, size_t len, int *n)
{
	*n = 0;
	if (len < 14 || memcmp(d, "MThd", 4) || be(d + 4, 4) < 6) return NULL;
	uint32_t div = be(d + 12, 2);
	size_t at = 8 + (size_t)be(d + 4, 4);
	raw_n = 0;
	while (at + 8 <= len) {
		size_t size = be(d + at + 4, 4);
		if (size > len - at - 8) size = len - at - 8;
		if (!memcmp(d + at, "MTrk", 4)) track(d + at + 8, d + at + 8 + size);
		at += 8 + size;
	}
	if (!raw_n || !div) return NULL;
	qsort(raw, (size_t)raw_n, sizeof *raw, cmp);

	struct smf_event *e = malloc((size_t)raw_n * sizeof *e);
	if (!e) abort();
	double us = 0, per_tick = 500000.0 / div;
	if (div & 0x8000) per_tick = 1e6 / ((256 - (div >> 8)) * (div & 0xFF));   /* SMPTE time */
	uint64_t last = 0;
	for (int i = 0; i < raw_n; i++) {
		us += (double)(raw[i].tick - last) * per_tick;
		last = raw[i].tick;
		if (raw[i].status == 0xFF) {
			if (!(div & 0x8000)) per_tick = (double)raw[i].tempo / div;
			continue;
		}
		e[*n] = (struct smf_event){(uint64_t)us, (uint32_t)*n, raw[i].status, raw[i].d1, raw[i].d2};
		(*n)++;
	}
	free(raw);
	raw = NULL;
	raw_n = raw_cap = 0;
	return e;
}

struct smf_event *smf_load(const char *path, int *n)
{
	FILE *f = fopen(path, "rb");
	*n = 0;
	if (!f) return NULL;
	fseek(f, 0, SEEK_END);
	long len = ftell(f);
	rewind(f);
	uint8_t *d = malloc(len > 0 ? (size_t)len : 1);
	struct smf_event *e = NULL;
	if (d && len > 0 && fread(d, 1, (size_t)len, f) == (size_t)len) e = smf_read(d, (size_t)len, n);
	free(d);
	fclose(f);
	return e;
}
