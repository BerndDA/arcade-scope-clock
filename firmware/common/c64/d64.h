/*
 * The programs on a D64 disk image, one after the other: for the games' start from a disk (../giana, ../bubble).
 * On the Mac and in the simulator only; the clock has no disk images.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct d64_dir {
	const uint8_t *d64;
	size_t len;
	int track, sec, entry, sectors;   /* where in the directory; sectors read, so that one that bites its tail ends */
};

/* false: not a D64 (35 to 40 tracks) */
bool d64_open(struct d64_dir *d, const uint8_t *d64, size_t len);
/* The next program of the directory, with its load address, into out. n: its bytes, 0 if it is broken or longer
   than max. false: there is none left */
bool d64_next(struct d64_dir *d, uint8_t *out, uint32_t max, uint32_t *n);
