/*
 * What the cartridges keep with their batteries (Super Mario Kart's best times, F-Zero's records, Super Mario World's three games), on its way between
 * the clock, which gets it from the server and sends it there, and the games, which have no Wi-Fi: 2 KB each at the top
 * of the RAM. A restart keeps the RAM, and the loader's own lies far below. The clock and these games have nothing there
 * but the end of their heap, which none needs that much of (looked at below); Doom's variables reach into the last two.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CARRY_BYTES 2048
enum { CARRY_NEW = 1,       /* not yet on the server */
       CARRY_KNOWN = 2 };   /* they go on from the server's; else nobody could ask it */

enum { CARRY_KART, CARRY_FZERO, CARRY_MWORLD, CARRY_GAMES };
struct carry { uint32_t magic, flags; uint8_t sram[CARRY_BYTES]; uint32_t check; };

#ifdef CARRY_HOST           /* the test */
extern struct carry carry_ram[CARRY_GAMES];
static inline struct carry *carry_at(int game) { return &carry_ram[game]; }
static inline bool carry_free(int game) { (void)game; return true; }
#else
#include <unistd.h>
static inline struct carry *carry_at(int game) { return (struct carry *)(game == CARRY_KART ? 0x2007F400u : game == CARRY_FZERO ? 0x2007EB00u : 0x2007E200u); }
static inline bool carry_free(int game) { return (uintptr_t)sbrk(0) <= (uintptr_t)carry_at(game); }
#endif

#define CARRY_MAGIC 0x59524143u
static inline uint32_t carry_sum(const void *p, size_t n)
{
	const uint8_t *b = p;
	uint32_t h = 2166136261u;
	while (n--) h = (h ^ *b++) * 16777619u;
	return h;
}
static inline bool carry_good(int game)
{
	const struct carry *c = carry_at(game);
	return carry_free(game) && c->magic == CARRY_MAGIC && c->check == carry_sum(c, offsetof(struct carry, check));
}
static inline void carry_put(int game, const uint8_t *sram, uint32_t flags)
{
	struct carry *c = carry_at(game);

	if (!carry_free(game)) return;
	c->magic = CARRY_MAGIC;
	c->flags = flags;
	for (unsigned i = 0; i < CARRY_BYTES; i++) c->sram[i] = sram[i];
	c->check = carry_sum(c, offsetof(struct carry, check));
}
static inline void carry_clear(int game) { if (carry_good(game)) carry_at(game)->magic = 0; }
