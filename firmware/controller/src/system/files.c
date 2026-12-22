/* The clock's files in the flash, see files.h */
#include "files.h"

#include <stdio.h>

#include "app.h"
#include "c64.h"
#include "digi_play.h"
#include "game.h"
#include "hardware/flash.h"
#include "hardware/watchdog.h"
#include "pico/btstack_flash_bank.h"
#include "pico/flash.h"
#include "pico/stdio/driver.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "sidtest.h"
#include "sound.h"
#include "store_link.h"

#define QUIET_US 5000000     /* the Mac is gone */

_Static_assert(STORE_OFFSET + STORE_SIZE == PICO_FLASH_BANK_STORAGE_OFFSET - FLASH_SECTOR_SIZE, "up to the settings' sector (settings.c)");
_Static_assert(sizeof(struct store_link_work) <= 0x10000, "in the C64's RAM");

struct op { uint32_t at, n; const uint8_t *data; };

static void do_erase(void *p)
{
	const struct op *o = p;
	flash_range_erase(STORE_OFFSET + o->at, STORE_SECTOR);
}

static void do_program(void *p)
{
	const struct op *o = p;
	flash_range_program(STORE_OFFSET + o->at, o->data, o->n);
}

/* beam.c pauses the output for each: about 50 ms dark */
static void erase(uint32_t at)
{
	struct op o = {at, 0, NULL};
	flash_safe_execute(do_erase, &o, 1000);
	watchdog_update();
}

static void program(uint32_t at, const uint8_t *data, uint32_t n)
{
	struct op o = {at, n, data};
	flash_safe_execute(do_program, &o, 1000);
	watchdog_update();
}

static const struct store_flash flash = {(const uint8_t *)(XIP_BASE + STORE_OFFSET), STORE_SIZE, erase, program};

/* The scenes that keep a pointer to their file */
static void changed(void)
{
	const struct store_file *f = store_find("comics/comics");
	comic_pack(store_data(f), f ? f->size : 0);
}

void files_init(void)
{
	store_open(&flash, (struct store_work *)(void *)c64_reset());
	c64_reset();
	changed();
}

void files_list(void)
{
	for (int i = 0; i < store_count(""); i++) {
		const struct store_file *f = store_nth("", i);
		printf("  %7lu %s\n", (unsigned long)f->size, f->name);
	}
	printf("files: %d, %lu KB free of %lu\n", store_count(""), (unsigned long)(store_free() / 1024), (unsigned long)((STORE_SIZE - STORE_DATA) / 1024));
}

static bool usb_read(uint8_t *buf, uint32_t n)
{
	uint64_t t = time_us_64();

	while (n) {
		const int got = stdio_usb.in_chars((char *)buf, (int)n);
		watchdog_update();
		if (got > 0) {
			buf += got;
			n -= (uint32_t)got;
			t = time_us_64();
		} else if (time_us_64() - t > QUIET_US) {
			return false;
		} else {
			sleep_us(50);
		}
	}
	return true;
}

/* What still comes of a broken upload: not for the console, whose keys it would be */
static void usb_drain(void)
{
	char buf[64];

	for (uint64_t t = time_us_64(); time_us_64() - t < 200000; watchdog_update())
		if (stdio_usb.in_chars(buf, sizeof buf) > 0) t = time_us_64();
}

static void usb_line(const char *s) { printf("%s\n", s); }

/* As VICE takes the SID (main.c): no scene that reads a file or needs the C64's RAM, which is the upload's now */
void files_upload(void)
{
	static const struct store_link_io io = {usb_read, usb_line};
	const enum scene was = app_scene();

	app_set_scene(SCENE_DIGITAL, true);
	sidtest_stop();
	digi_stop();   /* @digi, @radio in another scene */
	sound_pause();
	const bool ended = store_link_run(&io, (struct store_link_work *)(void *)c64_reset());
	store_open(&flash, (struct store_work *)(void *)c64_reset());   /* (what was committed) */
	c64_reset();
	changed();
	sound_resume();
	if (!ended) {
		usb_drain();
		printf("files: the upload broke off\n");
	}
	app_set_scene(was == SCENE_VIDEO || was == SCENE_TRAILER ? SCENE_DIGITAL : was, true);
}
