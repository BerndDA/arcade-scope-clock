/*
 * Settings in flash, see settings.h.
 */
#include "settings.h"

#include <string.h>

#include "hardware/flash.h"
#include "pico/btstack_flash_bank.h"
#include "pico/flash.h"

#define MAGIC   0x53434C4Bu   /* "SCLK" */
#define VERSION 2
/* The sector below BTstack's two (its pairing keys), which sit below the
 * last sector: that one stays free for erratum RP2350-E10 (a UF2 copied onto
 * the drive may write there). */
#define OFFSET     (PICO_FLASH_BANK_STORAGE_OFFSET - FLASH_SECTOR_SIZE)
#define OFFSET_OLD (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)   /* until the gamepad came */

struct stored {
	uint32_t magic, version;
	struct settings s;
	uint32_t check;
};

/* Version 1: the network and the time zone only */
struct settings_v1 {
	char ssid[33];
	char pass[65];
	char tz[64];
};
struct stored_v1 {
	uint32_t magic, version;
	struct settings_v1 s;
	uint32_t check;
};

/* A page multiple: flash_range_program writes whole pages */
#define STORED_SIZE ((sizeof(struct stored) + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE)

struct settings settings;

static uint32_t fnv(const void *p, size_t n)
{
	const uint8_t *b = p;
	uint32_t h = 2166136261u;

	while (n--) h = (h ^ *b++) * 16777619u;
	return h;
}

static void defaults(void)
{
	memset(&settings, 0, sizeof settings);
	strcpy(settings.tz, TZ_DEFAULT);
	settings.scene = 1;   /* the digital clock */
	settings.drift = true;
}

static bool valid(const struct stored *st)
{
	return st->magic == MAGIC && st->version == VERSION && st->check == fnv(&st->s, sizeof st->s);
}

static bool valid_v1(const struct stored_v1 *st)
{
	return st->magic == MAGIC && st->version == 1 && st->check == fnv(&st->s, sizeof st->s);
}

bool settings_load(void)
{
	const struct stored *st = (const struct stored *)(XIP_BASE + OFFSET);
	const struct stored_v1 *v1 = (const struct stored_v1 *)(XIP_BASE + OFFSET);
	const struct stored_v1 *old = (const struct stored_v1 *)(XIP_BASE + OFFSET_OLD);
	bool moved = false;

	if (valid(st)) {
		settings = st->s;
	} else {
		/* Version 1, here or at the old place: its network and time zone, the rest as new */
		if (!valid_v1(v1)) v1 = old;
		if (!valid_v1(v1)) {
			defaults();
			return false;
		}
		defaults();
		memcpy(settings.ssid, v1->s.ssid, sizeof settings.ssid);
		memcpy(settings.pass, v1->s.pass, sizeof settings.pass);
		memcpy(settings.tz, v1->s.tz, sizeof settings.tz);
		moved = true;
	}
	settings.ssid[sizeof settings.ssid - 1] = 0;
	settings.pass[sizeof settings.pass - 1] = 0;
	settings.tz[sizeof settings.tz - 1] = 0;
	if (!settings.tz[0]) strcpy(settings.tz, TZ_DEFAULT);
	if (moved) settings_save();   /* the old place is left alone: picotool or a UF2 may use it */
	return true;
}

static uint8_t page[STORED_SIZE];

static void write_page(void *param)
{
	(void)param;
	flash_range_erase(OFFSET, FLASH_SECTOR_SIZE);
	flash_range_program(OFFSET, page, sizeof page);
}

void settings_save(void)
{
	struct stored st = {MAGIC, VERSION, settings, fnv(&settings, sizeof settings)};

	memset(page, 0xFF, sizeof page);
	memcpy(page, &st, sizeof st);
	flash_safe_execute(write_page, NULL, 1000);   /* beam.c pauses the output for it */
}
