/*
 * Super Mario Kart's best times on their way between the clock, which gets them from the server and sends them there,
 * and Kart, which has no Wi-Fi: 2 KB at the top of the RAM. A restart keeps the RAM, and the loader's own lies far
 * below. No program has anything there but the end of its heap, which none needs that much of (looked at below).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CARRY_BYTES 2048
enum { CARRY_NEW = 1,       /* not yet on the server */
       CARRY_KNOWN = 2 };   /* they go on from the server's; else nobody could ask it */

struct carry { uint32_t magic, flags; uint8_t sram[CARRY_BYTES]; uint32_t check; };

#ifdef CARRY_HOST           /* the test */
extern struct carry carry_ram;
static inline struct carry *carry_at(void) { return &carry_ram; }
static inline bool carry_free(void) { return true; }
#else
#include <unistd.h>
static inline struct carry *carry_at(void) { return (struct carry *)0x2007F400u; }
static inline bool carry_free(void) { return (uintptr_t)sbrk(0) <= (uintptr_t)carry_at(); }
#endif

#define CARRY_MAGIC 0x59524143u
static inline uint32_t carry_sum(const void *p, size_t n)
{
	const uint8_t *b = p;
	uint32_t h = 2166136261u;
	while (n--) h = (h ^ *b++) * 16777619u;
	return h;
}
static inline bool carry_good(void)
{
	const struct carry *c = carry_at();
	return carry_free() && c->magic == CARRY_MAGIC && c->check == carry_sum(c, offsetof(struct carry, check));
}
static inline void carry_put(const uint8_t *sram, uint32_t flags)
{
	struct carry *c = carry_at();

	if (!carry_free()) return;
	c->magic = CARRY_MAGIC;
	c->flags = flags;
	for (unsigned i = 0; i < CARRY_BYTES; i++) c->sram[i] = sram[i];
	c->check = carry_sum(c, offsetof(struct carry, check));
}
static inline void carry_clear(void) { if (carry_good()) carry_at()->magic = 0; }
