/*
 * Settings in one flash sector (4 KB, below BTstack's), with a checksum: the
 * Wi-Fi network, the time zone, the scene at start, the digital face's 12
 * hours and the burn-in drift. Writing pauses the output for
 * about 50 ms (flash_safe_execute, see beam.c): the flash can't be read
 * while it is written.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define TZ_DEFAULT "CET-1CEST,M3.5.0,M10.5.0/3"   /* Germany */

struct settings {
	char ssid[33];
	char pass[65];
	char tz[64];
	/* version 2 */
	uint8_t scene;   /* main.c's enum scene, shown at start */
	bool h12;        /* the digital face in 12 hours */
	bool drift;      /* burn-in drift */
};

extern struct settings settings;

/* Load (or the defaults); true if the flash held valid settings */
bool settings_load(void);
void settings_save(void);
