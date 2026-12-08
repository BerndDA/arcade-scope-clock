/*
 * Settings in flash, see settings.h.
 */
#include "settings.h"

#include <string.h>

#include "beam.h"
#include "hardware/flash.h"
#include "hardware/sync.h"

#define MAGIC   0x53434C4Bu   /* "SCLK" */
#define VERSION 1
#define OFFSET  (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)

struct stored {
	uint32_t magic, version;
	struct settings s;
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
}

bool settings_load(void)
{
	const struct stored *st = (const struct stored *)(XIP_BASE + OFFSET);

	if (st->magic != MAGIC || st->version != VERSION || st->check != fnv(&st->s, sizeof st->s)) {
		defaults();
		return false;
	}
	settings = st->s;
	settings.ssid[sizeof settings.ssid - 1] = 0;
	settings.pass[sizeof settings.pass - 1] = 0;
	settings.tz[sizeof settings.tz - 1] = 0;
	if (!settings.tz[0]) strcpy(settings.tz, TZ_DEFAULT);
	return true;
}

void settings_save(void)
{
	static uint8_t page[STORED_SIZE];
	struct stored st = {MAGIC, VERSION, settings, fnv(&settings, sizeof settings)};

	memset(page, 0xFF, sizeof page);
	memcpy(page, &st, sizeof st);

	/* Core 1 parked in RAM with the beam dark, core 0's interrupts off:
	 * nothing reads the flash while it is erased and written */
	beam_pause();
	uint32_t irq = save_and_disable_interrupts();
	flash_range_erase(OFFSET, FLASH_SECTOR_SIZE);
	flash_range_program(OFFSET, page, sizeof page);
	restore_interrupts(irq);
	beam_resume();
}
