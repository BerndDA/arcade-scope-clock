/*
 * What a program keeps (the cartridges' battery memory: Super Mario Kart's best times, F-Zero's records, Super Mario
 * World's three games; any other may), 2 KB each, on its way between the clock, which gets it from the server and sends
 * it there (controller/src/system/times.c), and the programs, which have no Wi-Fi (saves.h). By the program's name, as
 * programs.h has it, in small letters: there is no list of them.
 * There are places for three at the top of the RAM, for the one that is about to run and for two that wait to be stored.
 * A restart keeps the RAM, and the loader's own lies far below. The clock and these games have nothing there but the end
 * of their heap, which none needs that much of (looked at below); Doom's variables reach into the last two.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CARRY_BYTES 2048
enum { CARRY_NEW = 1,       /* not yet on the server */
       CARRY_KNOWN = 2 };   /* they go on from the server's; else nobody could ask it */

#define CARRY_PLACES 3
#define CARRY_NAME 9        /* with the 0 */
/* `called` came later: a game built before has its place, and leaves the name there as it is */
struct carry { uint32_t magic, flags; uint8_t sram[CARRY_BYTES]; uint32_t check; char name[8]; uint32_t called; };
static const char *const carry_old[CARRY_PLACES] = {"kart", "fzero", "mworld"};

#ifdef CARRY_HOST           /* the test */
extern struct carry carry_ram[CARRY_PLACES];
static inline struct carry *carry_at(int place) { return &carry_ram[place]; }
static inline bool carry_free(int place) { (void)place; return true; }
#else
#include <unistd.h>
static inline struct carry *carry_at(int place) { return (struct carry *)(0x2007F400u - 0x900u * (unsigned)place); }
static inline bool carry_free(int place) { return (uintptr_t)sbrk(0) <= (uintptr_t)carry_at(place); }
#endif

#define CARRY_MAGIC 0x59524143u
static inline uint32_t carry_sum(const void *p, size_t n)
{
	const uint8_t *b = p;
	uint32_t h = 2166136261u;
	while (n--) h = (h ^ *b++) * 16777619u;
	return h;
}
static inline bool carry_good(int place)
{
	const struct carry *c = carry_at(place);
	return carry_free(place) && c->magic == CARRY_MAGIC && c->check == carry_sum(c, offsetof(struct carry, check));
}
/* Whose it is; "": nobody's */
static inline void carry_whose(int place, char name[CARRY_NAME])
{
	const struct carry *c = carry_at(place);

	name[0] = 0;
	if (!carry_good(place)) return;
	if (c->called == carry_sum(c->name, 8)) {
		memcpy(name, c->name, 8);
		name[8] = 0;
	} else strcpy(name, carry_old[place]);
}
/* Where the program's is; -1: the clock left none */
static inline int carry_find(const char *name)
{
	char its[CARRY_NAME];

	for (int i = 0; i < CARRY_PLACES; i++) {
		carry_whose(i, its);
		if (its[0] && !strcmp(its, name)) return i;
	}
	return -1;
}
static inline void carry_put(int place, const char *name, const uint8_t *sram, uint32_t flags)
{
	struct carry *c = carry_at(place);

	if (!carry_free(place)) return;
	memset(c->name, 0, 8);
	for (int i = 0; i < 8 && name[i]; i++) c->name[i] = name[i];
	c->called = carry_sum(c->name, 8);
	c->magic = CARRY_MAGIC;
	c->flags = flags;
	for (unsigned i = 0; i < CARRY_BYTES; i++) c->sram[i] = sram[i];
	c->check = carry_sum(c, offsetof(struct carry, check));
}
static inline void carry_clear(int place) { if (carry_good(place)) carry_at(place)->magic = 0; }
