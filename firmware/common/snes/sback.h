/*
 * The way back: what the SIDKick, as the SNES' sound chip (../../sidkick), tells the clock over a wire of its own, from
 * its A8/IO to the clock's GP1. 16 bytes every 20 ms, 1 Mbaud, 8N1. The clock's UART keeps 32 bytes, so it needn't
 * look more often than once a frame, and nothing happens if it doesn't: a packet that isn't whole is dropped, the next
 * one says all there is again. Both ends, without hardware; test/sback.c.
 *
 *   0  $A5   1  the version   2  bit 0: the SNES is told (else silence), 1: it knows trackers' songs and samples (SFILE_SONG, SFILE_DAC), 2: it
 *   plays samples, 3: it fills the stick (SFILE_PART)   3  its core 1 busy, %
 *   4-7  ms since it started   8-9  gaps in the writes' count   10-11  writes it knows it lost   12-13  times its sound was late
 *   14  its volume, 1 to 15 (slink.h's SLINK_LOUD, and 1); 0: it has none, who sends scales   15  all others added up, inverted
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { SBACK_SIZE = 16, SBACK_HEAD = 0xA5, SBACK_VERSION = 1 };
#define SBACK_BAUD 1000000
#define SBACK_EVERY_US 20000

struct sback {
	bool on, more, dac, fills;
	uint8_t busy, volume;
	uint32_t up_ms;
	uint16_t gaps, lost, late;      /* counting on, from where they like */
};
struct sback_rx { uint8_t b[SBACK_SIZE], n; };

static inline uint8_t sback_sum(const uint8_t *b)
{
	uint8_t s = 0;
	for (int i = 0; i < SBACK_SIZE - 1; i++) s = (uint8_t)(s + b[i]);
	return (uint8_t)~s;
}

static inline void sback_pack(uint8_t b[SBACK_SIZE], const struct sback *s)
{
	b[0] = SBACK_HEAD; b[1] = SBACK_VERSION; b[2] = (uint8_t)(s->on | s->more << 1 | s->dac << 2 | s->fills << 3); b[3] = s->busy;
	for (int i = 0; i < 4; i++) b[4 + i] = (uint8_t)(s->up_ms >> 8 * i);
	b[8] = (uint8_t)s->gaps; b[9] = (uint8_t)(s->gaps >> 8);
	b[10] = (uint8_t)s->lost; b[11] = (uint8_t)(s->lost >> 8);
	b[12] = (uint8_t)s->late; b[13] = (uint8_t)(s->late >> 8);
	b[14] = s->volume;
	b[15] = sback_sum(b);
}

/* A byte arrives. True: a packet is whole, *s is new */
static inline __attribute__((always_inline)) bool sback_heard(struct sback_rx *r, uint8_t c, struct sback *s)
{
	uint8_t *const b = r->b;

	b[r->n++] = c;
	for (;;) {
		if (r->n && b[0] == SBACK_HEAD && (r->n < 2 || b[1] == SBACK_VERSION)) {
			if (r->n < SBACK_SIZE) return false;
			uint8_t sum = 0;
			for (int i = 0; i < SBACK_SIZE; i++) sum = (uint8_t)(sum + b[i]);
			if (sum == 0xFF) break;
		}
		if (!r->n) return false;
		/* not the beginning: perhaps one byte on (no memmove: it may be in the flash) */
		r->n--;
		for (int i = 0; i < r->n; i++) ((volatile uint8_t *)b)[i] = b[i + 1];
	}
	r->n = 0;
	s->on = b[2] & 1;
	s->more = b[2] & 2;
	s->dac = b[2] & 4;
	s->fills = b[2] & 8;
	s->busy = b[3];
	s->up_ms = b[4] | (uint32_t)b[5] << 8 | (uint32_t)b[6] << 16 | (uint32_t)b[7] << 24;
	s->gaps = (uint16_t)(b[8] | b[9] << 8);
	s->lost = (uint16_t)(b[10] | b[11] << 8);
	s->late = (uint16_t)(b[12] | b[13] << 8);
	s->volume = b[14];
	return true;
}
