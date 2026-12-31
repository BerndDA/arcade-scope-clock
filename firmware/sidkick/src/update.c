/* update.h */
#include "update.h"

#include <string.h>

enum { PAGE = 256, IMAGE_BLOCK = 0x138 };

static uint32_t get(const uint8_t *b, int n)
{
	uint32_t v = 0;
	while (n--) v = v << 8 | b[n];
	return v;
}
static void put(uint8_t *b, uint32_t v, int n) { for (; n--; v >>= 8) *b++ = (uint8_t)v; }

static uint32_t note_at(uint32_t part) { return SLOAD_AT_NOTES + part * SLOAD_SECTOR; }
static struct sload_note note(const struct update *u, uint32_t part)
{
	struct sload_note n;
	memcpy(&n, u->chip->flash + note_at(part), sizeof n);
	return n;
}
static bool whole(const struct update *u, uint32_t part)
{
	const struct sload_note n = note(u, part);
	return sload_whole(&n);
}
bool update_sid(const struct update *u) { return whole(u, SLOAD_SID); }

static bool empty(const uint8_t *b, uint32_t n)
{
	while (n--) if (*b++ != 0xFF) return false;
	return true;
}

/* A sector as d has it. The pages in their order: the first sector's vectors before the block by which the boot ROM
 * takes it for a program, so that it never starts into nothing. */
static enum sload_result write(const struct update *u, uint32_t at, const uint8_t *d, uint32_t n)
{
	const uint8_t *const there = u->chip->flash + at;

	if (!memcmp(there, d, n) && empty(there + n, SLOAD_SECTOR - n)) return SLOAD_OK;
	if (!empty(there, SLOAD_SECTOR)) u->chip->erase(at);
	for (uint32_t p = 0; p < n; p += PAGE) if (!empty(d + p, PAGE)) u->chip->program(at + p, d + p);
	return memcmp(there, d, n) || !empty(there + n, SLOAD_SECTOR - n) ? SLOAD_BROKEN : SLOAD_OK;
}

/* The boot ROM has to come through the first sector to the loader, whatever the rest is: the loader's address, and an
 * image block that leads to no other (tools/image.py makes it so) */
static bool starts(const uint8_t *d)
{
	static const uint8_t block[20] = { 0xD3, 0xDE, 0xFF, 0xFF, 0x42, 0x01, 0x21, 0x10, 0xFF, 0x01, 0, 0, 0, 0, 0, 0, 0x79, 0x35, 0x12, 0xAB };
	const uint32_t stack = get(d, 4);

	return stack > 0x20000000 && stack <= 0x20082000 && !(stack & 3) && get(d + 4, 4) == SLOAD_ENTRY && !memcmp(d + IMAGE_BLOCK, block, sizeof block);
}

static enum sload_result open(const struct update *u, uint32_t part)
{
	if (part >= SLOAD_PARTS) return SLOAD_PLACE;
	return write(u, note_at(part), u->chip->flash, 0);
}

static enum sload_result close(const struct update *u, uint32_t part, uint32_t start)
{
	const uint8_t *const f = u->chip->flash;
	uint8_t page[PAGE];

	if (part >= SLOAD_PARTS) return SLOAD_PLACE;
	const uint32_t from = SLOAD_XIP + (part == SLOAD_SID ? SLOAD_AT_SID : SLOAD_AT_SNES), to = SLOAD_XIP + (part == SLOAD_SID ? SLOAD_AT_SNES : SLOAD_AT_LOADER);
	if (!(start & 1) || start < from || start >= to || empty(f + (start & ~1u) - SLOAD_XIP, 2)) return SLOAD_WRONG;
	if (part == SLOAD_SID ? !starts(f) : get(f + SLOAD_AT_SNES + 4, 4) != start) return SLOAD_WRONG;
	const struct sload_note n = { SLOAD_MAGIC, start, ~start, ~SLOAD_MAGIC };
	memset(page, 0xFF, sizeof page);
	memcpy(page, &n, sizeof n);
	return write(u, note_at(part), page, PAGE);
}

static enum sload_result obey(struct update *u, uint8_t command, const uint8_t *d, uint32_t n, uint8_t *out, uint32_t *told)
{
	const uint8_t *const f = u->chip->flash;

	switch (command) {
	case SLOAD_INFO: {
		if (n) break;
		struct sload_info i = { .version = SLOAD_VERSION, .sectors = SLOAD_FLASH / SLOAD_SECTOR };
		for (uint32_t p = 0; p < SLOAD_PARTS; p++) if (whole(u, p)) { i.whole |= (uint8_t)(1 << p); i.start[p] = note(u, p).start; }
		memcpy(out, &i, *told = sizeof i);
		return SLOAD_OK;
	}
	case SLOAD_SUMS: {
		if (n != 4) break;
		const uint32_t at = get(d, 2), many = get(d + 2, 2);
		if (many > SLOAD_SUMS_MOST || at + many > SLOAD_FLASH / SLOAD_SECTOR) return SLOAD_PLACE;
		for (uint32_t k = 0; k < many; k++) put(out + 4 * k, sload_crc(0, f + (at + k) * SLOAD_SECTOR, SLOAD_SECTOR), 4);
		*told = 4 * many;
		return SLOAD_OK;
	}
	case SLOAD_READ: {
		if (n != 6) break;
		const uint32_t at = get(d, 4), many = get(d + 4, 2);
		if (many > SLOAD_READ_MOST || at > SLOAD_FLASH - many) return SLOAD_PLACE;
		memcpy(out, f + at, *told = many);
		return SLOAD_OK;
	}
	case SLOAD_OPEN:
		if (n != 1) break;
		return open(u, d[0]);
	case SLOAD_WRITE: {
		if (n != 4 + SLOAD_SECTOR) break;
		const uint32_t at = get(d, 4);
		if (at % SLOAD_SECTOR || at >= SLOAD_AT_LOADER) return SLOAD_PLACE;
		if (!empty(f + note_at(at < SLOAD_AT_SNES ? SLOAD_SID : SLOAD_SNES), SLOAD_SECTOR)) return SLOAD_CLOSED;
		if (!at && !starts(d + 4)) return SLOAD_WRONG;
		return write(u, at, d + 4, SLOAD_SECTOR);
	}
	case SLOAD_CLOSE:
		if (n != 5) break;
		return close(u, d[0], get(d + 1, 4));
	case SLOAD_LEAVE:
		if (n) break;
		u->leave = LEAVE;
		return SLOAD_OK;
	}
	return SLOAD_UNKNOWN;
}

/* The LED: what changes the flash lights it, before it is done; a question doesn't */
static enum sload_result light(struct update *u, uint8_t command, const uint8_t *d, uint32_t n, uint8_t *out, uint32_t *told)
{
	const bool changes = command == SLOAD_OPEN || command == SLOAD_WRITE || command == SLOAD_CLOSE;

	if (changes) u->light = PULSE_WRITES;
	const enum sload_result r = obey(u, command, d, n, out, told);
	if (changes && r != SLOAD_OK) u->light = PULSE_FAILED;
	else if (command == SLOAD_CLOSE && update_sid(u)) u->light = PULSE_DONE;        /* (without a SID it isn't) */
	return r;
}

void update_start(struct update *u, const struct update_chip *chip)
{
	memset(u, 0, sizeof *u);
	u->chip = chip;
}

bool update_heard(struct update *u, uint8_t adr, uint8_t val)
{
	if (adr == 0x1F) {              /* as the clock starts any of them anew */
		if (u->was == 0xFC && val == 0xF9) u->leave = AT_ONCE;
		u->was = val;
		return false;
	}
	if (adr == SLOAD_BEGIN) { u->in[0] = val; u->n = 1; return false; }
	if (adr != SLOAD_MORE || !u->n) return false;
	u->in[u->n++] = val;
	if (u->n < 4) return false;
	const uint32_t n = get(u->in + 2, 2);
	if (n > SLOAD_MOST) { u->n = 0; return false; }
	if (u->n < 4 + n + 4) return false;
	u->n = 0;
	if (sload_crc(0, u->in, 4 + n) != get(u->in + 4 + n, 4)) return false;

	uint8_t *const o = u->out;
	uint32_t told = 0;
	o[0] = SLOAD_HEAD; o[1] = u->in[0]; o[2] = u->in[1];
	o[5] = (uint8_t)light(u, u->in[0], u->in + 4, n, o + 6, &told);
	put(o + 3, 1 + told, 2);
	put(o + 6 + told, sload_crc(0, o + 1, 5 + told), 4);
	u->chip->say(o, 6 + told + 4);
	return true;
}
