/*
 * Settings in one flash sector (4 KB, below BTstack's), with a checksum: the
 * Wi-Fi network and the time zone so far. Writing pauses the output for
 * about 50 ms (flash_safe_execute, see beam.c): the flash can't be read
 * while it is written.
 */
#pragma once

#include <stdbool.h>

#define TZ_DEFAULT "CET-1CEST,M3.5.0,M10.5.0/3"   /* Germany */

struct settings {
	char ssid[33];
	char pass[65];
	char tz[64];
};

extern struct settings settings;

/* Load (or the defaults); true if the flash held valid settings */
bool settings_load(void);
void settings_save(void);
