/*
 * Settings in flash, see settings.h.
 */
#include "settings.h"

#include <stddef.h>
#include <string.h>

#include "hardware/flash.h"
#include "hardware/structs/qmi.h"
#include "hardware/sync.h"
#include "pico/btstack_flash_bank.h"
#include "pico/flash.h"

#define MAGIC   0x53434C4Bu   /* "SCLK" */
#define VERSION 12
/* The sector below BTstack's two (unused: pad.c stores no pairing), which sit below the
 * last sector: that one stays free for erratum RP2350-E10 (a UF2 copied onto
 * the drive may write there). */
#define OFFSET     (PICO_FLASH_BANK_STORAGE_OFFSET - FLASH_SECTOR_SIZE)
#define OFFSET_OLD (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)   /* until the gamepad came */

/* As it lies in the chip: a program of firmware/boot sees only its own partition at XIP_BASE */
#define FLASH      XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE

struct stored {
	uint32_t magic, version;
	struct settings s;
	uint32_t check;
};
_Static_assert(offsetof(struct stored, check) == ((8 + sizeof(struct settings) + 3) & ~3u), "the checksum where load_from looks");

/* Each version adds fields at the end: an older one is the start of struct
 * settings, this many bytes, and its checksum follows at the next multiple of 4 */
static const size_t version_size[] = {
	0,
	offsetof(struct settings, edge),   /* 1: the network and the time zone */
	offsetof(struct settings, round),   /* 2: + scene, 12 hours, drift */
	offsetof(struct settings, station), /* 3: + the screen */
	offsetof(struct settings, sid8580), /* 4: + the radio's station */
	offsetof(struct settings, sid_auto), /* 5: + the SID chip */
	offsetof(struct settings, sid_auto) + 1, /* 6: + its AUTO */
	offsetof(struct settings, cal_phase) + 2, /* 7: + the calibration (and its padding byte, in the checksum) */
	offsetof(struct settings, cal_size), /* 8: + the settle time */
	offsetof(struct settings, speaker_off), /* 9: + the size */
	offsetof(struct settings, sound_off) + 1, /* 10: + the speaker (and its padding byte, in the checksum) */
	offsetof(struct settings, server),  /* 11: + all sound */
	sizeof(struct settings),            /* 12: + the server */
};
_Static_assert(sizeof version_size / sizeof version_size[0] == VERSION + 1, "a size for every version");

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
	settings.drift = true;
	settings.round = true;   /* the clock's own screen is the tube */
}

/* Settings of any version at p: into settings (the newer fields at their
 * defaults); false if there are none */
static bool load_from(const uint8_t *p)
{
	uint32_t magic, version, check;

	memcpy(&magic, p, 4);
	memcpy(&version, p + 4, 4);
	if (magic != MAGIC || version < 1 || version > VERSION) return false;
	size_t size = version_size[version];
	memcpy(&check, p + ((8 + size + 3) & ~(size_t)3), 4);
	if (check != fnv(p + 8, size)) return false;
	defaults();
	memcpy(&settings, p + 8, size);
	if (version < 8) settings.cal_settle = 0;   /* version 7's padding byte */
	if (version < 11) settings.sound_off = false;   /* version 10's */
	return true;
}

bool settings_load(void)
{
	const uint8_t *here = (const uint8_t *)(FLASH + OFFSET);
	uint32_t version;
	bool moved = false;

	memcpy(&version, here + 4, 4);
	if (load_from(here)) {
		moved = version != VERSION;   /* store it as the current version */
	} else if (load_from((const uint8_t *)(FLASH + OFFSET_OLD))) {
		moved = true;   /* version 1 at the old place */
	} else {
		defaults();
		return false;
	}
	settings.ssid[sizeof settings.ssid - 1] = 0;
	settings.pass[sizeof settings.pass - 1] = 0;
	settings.tz[sizeof settings.tz - 1] = 0;
	settings.server[sizeof settings.server - 1] = 0;
	if (!settings.tz[0]) strcpy(settings.tz, TZ_DEFAULT);
	if (moved) settings_save();   /* the old place is left alone: picotool or a UF2 may use it */
	return true;
}

static uint8_t page[STORED_SIZE];

/* In RAM, interrupts off, core 1 paused. After each write the SDK sets up reading the flash again with what the boot
 * ROM left for it; to a program started by firmware/boot that is one bit at a time at 1/256 of the clock: everything
 * that runs from the flash was 300 times slower from then on, until the watchdog. So back to how it was before. (Each
 * read brings its command along, rfmt's prefix, so the registers are all there is to it) */
static void __no_inline_not_in_flash_func(write_page)(void *param)
{
	const uint32_t timing = qmi_hw->m[0].timing, rcmd = qmi_hw->m[0].rcmd, rfmt = qmi_hw->m[0].rfmt;

	(void)param;
	flash_range_erase(OFFSET, FLASH_SECTOR_SIZE);
	flash_range_program(OFFSET, page, sizeof page);
	__dsb();
	qmi_hw->m[0].timing = timing;
	qmi_hw->m[0].rcmd = rcmd;
	qmi_hw->m[0].rfmt = rfmt;
	__dsb();
}

void settings_save(void)
{
	struct stored st = {MAGIC, VERSION, settings, fnv(&settings, sizeof settings)};

	memset(page, 0xFF, sizeof page);
	memcpy(page, &st, sizeof st);
	flash_safe_execute(write_page, NULL, 1000);   /* beam.c pauses the output for it */
}
