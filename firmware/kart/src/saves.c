/*
 * The best times in the flash, see saves.h: four sectors in turn, below the clock's settings. A save goes into an erased
 * one, so the one before is there until the new one is complete, and the beam and the sound stop only for the writing
 * (erasing takes 50 ms a sector: done at the start). tools/times.py reads the same.
 */
#include "saves.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "hardware/flash.h"
#include "hardware/regs/addressmap.h"
#include "pico/flash.h"
#include "pico/time.h"

#define OFFSET 0x3F8000u    /* to 0x3FC000, where the settings are */
#define SLOTS 4
#define MAGIC 0x54524B53u   /* "SKRT" */
#define SETTLE 60           /* frames */

struct save { uint32_t magic, number; uint8_t sram[SAVE_BYTES]; uint32_t check; };
static union { struct save s; uint8_t page[(sizeof(struct save) + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE]; } next;
static int newest = -1, unsettled, target;
static uint32_t seen, kept, writes, failed, longest;   /* seen, kept: sums of the game's memory */

static const struct save *slot(int i) { return (const struct save *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + OFFSET + (uint32_t)i * FLASH_SECTOR_SIZE); }
static uint32_t fnv(const void *p, size_t n)
{
	const uint8_t *b = p;
	uint32_t h = 2166136261u;
	while (n--) h = (h ^ *b++) * 16777619u;
	return h;
}
static bool good(int i) { return slot(i)->magic == MAGIC && slot(i)->check == fnv(slot(i), offsetof(struct save, check)); }
static bool blank(int i)
{
	const uint32_t *p = (const uint32_t *)slot(i);
	for (unsigned k = 0; k < FLASH_SECTOR_SIZE / 4; k++) if (p[k] != 0xFFFFFFFFu) return false;
	return true;
}
static void erase(void *p) { (void)p; flash_range_erase(OFFSET + (uint32_t)target * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE); }
static void program(void *p) { (void)p; flash_range_program(OFFSET + (uint32_t)target * FLASH_SECTOR_SIZE, next.page, sizeof next.page); }

void saves_begin(void)
{
	for (int i = 0; i < SLOTS; i++) if (good(i) && (newest < 0 || (int32_t)(slot(i)->number - slot(newest)->number) > 0)) newest = i;
	for (target = 0; target < SLOTS; target++) if (target != newest && !blank(target)) flash_safe_execute(erase, NULL, 1000);
}

void saves_load(uint8_t sram[SAVE_BYTES])
{
	if (newest >= 0) memcpy(sram, slot(newest)->sram, SAVE_BYTES);
	else memset(sram, 0, SAVE_BYTES);
	seen = kept = fnv(sram, SAVE_BYTES);
	unsettled = 0;
}

void saves_frame(const uint8_t sram[SAVE_BYTES])
{
	static uint32_t n;
	/* the sum takes 0.1 ms: ten times a second are enough */
	if (++n % 6) return;
	const uint32_t is = fnv(sram, SAVE_BYTES);
	if (is != seen) { seen = is; unsettled = SETTLE; return; }
	if (is == kept || (unsettled -= 6) > 0) return;
	kept = is;      /* whatever comes of it: not again and again */
	target = (newest + 1) % SLOTS;
	memset(next.page, 0xFF, sizeof next.page);
	next.s.magic = MAGIC;
	next.s.number = newest < 0 ? 1 : slot(newest)->number + 1;
	memcpy(next.s.sram, sram, SAVE_BYTES);
	next.s.check = fnv(&next.s, offsetof(struct save, check));
	const uint32_t t = time_us_32();
	if (!blank(target)) flash_safe_execute(erase, NULL, 1000);      /* the fourth since the start */
	flash_safe_execute(program, NULL, 1000);
	const uint32_t took = time_us_32() - t;
	if (took > longest) longest = took;
	if (good(target) && !memcmp(slot(target)->sram, sram, SAVE_BYTES)) { newest = target; writes++; }
	else failed++;
}

bool saves_done(void) { return seen == kept; }

void saves_stats(void)
{
	printf("best times: save %u in slot %d, written %u times, failed %u, at most %u us\n", newest < 0 ? 0u : (unsigned)slot(newest)->number, newest, (unsigned)writes, (unsigned)failed, (unsigned)longest);
}
