/* For mode.c, and test/roms_test.c: room in the modes' shared RAM beside a file that is to come there, and the parts below it
 * as they were (mode.h: mode_ram_spare, mode_ram_again) */
#pragma once

#include <stdint.h>
#include <string.h>

struct mode_ram_part { unsigned part; uint8_t *data; const uint8_t *load; uint8_t *zero, *end; };

/* start, rest, stop: the shared RAM, the end of the mode's parts in it, its end */
static inline uint8_t *spare_find(uint8_t *start, uint8_t *rest, uint8_t *stop, const uint8_t *at, uint32_t size, uint32_t n)
{
	const uintptr_t from = (uintptr_t)start, to = (uintptr_t)stop;
	const bool within = (uintptr_t)at >= from && (uintptr_t)at < to;
	const uintptr_t file = within ? (uintptr_t)at : to, behind = within ? (file + size + 7) & ~(uintptr_t)7 : to;

	if (behind >= (uintptr_t)rest && behind + n <= to) return start + (behind - from);
	if ((uintptr_t)rest + n <= file) return rest;
	return from + n <= file ? start : NULL;
}

static inline void spare_again(const struct mode_ram_part *p, int count, unsigned parts, uint8_t *from, uint32_t n)
{
	uint8_t *const to = from + n;

	for (; count--; p++) {
		if (!(parts & p->part)) continue;
		uint8_t *a = from > p->data ? from : p->data, *b = to < p->zero ? to : p->zero;
		if (a < b) memcpy(a, p->load + (a - p->data), (size_t)(b - a));
		a = from > p->zero ? from : p->zero;
		b = to < p->end ? to : p->end;
		if (a < b) memset(a, 0, (size_t)(b - a));
	}
}
