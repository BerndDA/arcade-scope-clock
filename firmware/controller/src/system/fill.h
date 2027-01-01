/*
 * The USB stick on the SIDKick filled from the server in the settings, as `make stick` fills it in the Mac (#31): what is new
 * in the server's lists goes over, what no list names any more goes away. The server says in lists.txt what each of its
 * lists is, so those the stick has already needn't be looked at.
 *
 * A file comes over the Wi-Fi into a ring and goes on in parts over the SID's bus (sfile.h: SFILE_PART); only when all of
 * it is there and right the SIDKick gives it its name. The files first, then their list, lists.txt last: if it breaks off,
 * no list names a missing file, and the next time it goes on from there. (If the server's files are others by then, one that had
 * come may stay that no list names.)
 *
 * In the modes' shared RAM, all of it, and the SIDKick is no SID meanwhile. fill.c has no hardware: test/fill_test.c.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum fill_phase { FILL_OFF, FILL_STARTS, FILL_COMPARES, FILL_COPIES, FILL_DONE, FILL_FAILED };
struct fill_view {
	enum fill_phase phase;
	char kind[13];                  /* the list, */
	int file, files;                /* of its new files which, how many */
	uint32_t done, total;           /* their bytes */
	int all;                        /* files that went over, in all lists */
	char error[48];
};

#define FILL_ROOM 178000u               /* so much RAM it needs */
bool fill_start(uint8_t *ram, size_t n);    /* false: it can't, and says why */
void fill_poll(void);                   /* every frame; stays up to 12 ms */
void fill_stop(void);                   /* also in the middle: the SID again */
bool fill_busy(void);                   /* false: it has ended, and shown how */
const struct fill_view *fill_look(void);
