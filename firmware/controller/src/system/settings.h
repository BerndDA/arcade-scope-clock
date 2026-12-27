/*
 * Settings in one flash sector (4 KB, below BTstack's), with a checksum: the
 * Wi-Fi network, the time zone, the digital face's 12
 * hours, the burn-in drift, the screen (the round tube or a scope), the
 * files' server, the SID chip (or AUTO), the speaker and all sound on or off and the circle generator's
 * calibration (@cal). Only what the clock needs and what rarely changes; the rest is in notes.h. Writing pauses the output for
 * about 50 ms (flash_safe_execute, see beam.c): the flash can't be read
 * while it is written.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SETTINGS_EDGE 0xED
#define TZ_DEFAULT "CET-1CEST,M3.5.0,M10.5.0/3"   /* Germany */

struct settings {
	char ssid[33];
	char pass[65];
	char tz[64];
	/* version 2 */
	uint8_t edge;    /* SETTINGS_EDGE: the screen's edge is drawn faintly (SCREEN EDGE), any other value: not.
	                  * Was the scene's number, 0..19 (now in notes.h). Its byte is used, not a new version,
	                  * because Kart, Doom and the boot loader read these settings too, and an older build
	                  * of them refuses a newer version */
	bool h12;        /* the digital face in 12 hours: chosen in the clock's menu and kept in notes.h; this is the start's value */
	bool drift;      /* burn-in drift */
	/* version 3 */
	bool round;      /* the round tube: the picture is cut at its edge (SCOPE_TUBE_R); off for a scope */
	/* version 4 */
	uint8_t station; /* the web radio's, from 0 (radio.c's list); a change isn't stored here but in notes.h */
	/* version 5 */
	bool sid8580;    /* the SID board holds an 8580 (else a 6581): the filter effects' cutoff;
	                  * the SIDKick (make sidkick) emulates it */
	/* version 6 */
	bool sid_auto;   /* the SIDKick: each tune on the chip its header names, the rest on a 6581 */
	/* version 7: the circle generator's calibration (@cal) */
	int16_t cal_yx;  /* the circles' Y size against X, in 0.1 % (0: as drawn) */
	int8_t cal_phase; /* the blanking's phase, in 0.5 us steps from the default (step 48) */
	/* version 8 */
	int8_t cal_settle; /* dark steps after a change of the DACs or the mux, from the default (4 = 2 us) */
	/* version 9 */
	int16_t cal_size;  /* every shape's size against the positions, in 0.1 % (0: as drawn) */
	/* version 10 */
	bool speaker_off;  /* the SID board's speaker shut down (AMP_EN low); the line out plays on */
	/* version 11 */
	bool sound_off;    /* nothing goes to the SID at all: silent, the line out, too */
	/* version 12 */
	char server[48];   /* where the files come from (make serve): "host:port"; empty: from the flash */
};

extern struct settings settings;

/* Load (or the defaults); true if the flash held valid settings */
bool settings_load(void);
/* The screen's edge is drawn: scope_edge_mark */
static inline bool settings_edge(void) { return settings.edge == SETTINGS_EDGE; }
void settings_save(void);
