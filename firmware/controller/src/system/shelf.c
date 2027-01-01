/* See shelf.h */
#include "shelf.h"

#include <stdio.h>
#include <string.h>

#include "files.h"
#include "programs.h"
#include "roms.h"
#include "settings.h"

#define ROOM (0x3F8000u - 0x200000u)     /* a game's place: BOOT_KART_AT to BOOT_KART_END, ../../../common/boot/boot.h */

static char flash[BOOT_NAME], flash_title[BOOT_TITLE];

void shelf_flash(const char *name, const char *title)
{
	snprintf(flash, sizeof flash, "%s", name);
	snprintf(flash_title, sizeof flash_title, "%s", title);
}

bool shelf_here(const char *name) { return *name && !strcmp(name, flash); }
bool shelf_whole(const char *name)
{
	uint32_t size, crc;
	return !shelf_here(name) && roms_program(name, &size, &crc) && size > ROOM;
}
bool shelf_there(const char *name)
{
	/* (what lies over the clock needs one for the way back) */
	return shelf_here(name) || (*name && strcmp(name, "CLOCK") && roms_reached() && roms_firmware(name) && (!shelf_whole(name) || roms_firmware("CLOCK")));
}
bool shelf_coming(void) { return roms_may_come() && (settings.ssid[0] || !files_any()); }

const char *shelf_title(const char *name)
{
	const char *t = roms_title(name);
	return *t ? t : shelf_here(name) && *flash_title ? flash_title : name;
}

/* The server's in its order, then the flash's, if it is none of them */
static const char *at(int i, int n) { return i < n ? roms_name(ROM_FIRMWARE, i) : flash; }
const char *shelf_next(const char *from, int dir)
{
	const int n = roms_count(ROM_FIRMWARE), all = n + !roms_firmware(flash);
	int i = dir > 0 ? all - 1 : 0;

	for (int k = 0; k < all; k++) if (*from && !strcmp(at(k, n), from)) i = k;
	for (int k = 0; k < all; k++) {
		i = (i + dir + all) % all;
		if (shelf_there(at(i, n))) return at(i, n);
	}
	return "";
}
