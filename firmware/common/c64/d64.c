/* See d64.h */
#include "d64.h"

#include <string.h>

/* Where a sector is in the image; -1: not on the disk */
static long sector(size_t len, int track, int sec)
{
	long n = 0;

	if (track < 1 || track > 40) return -1;
	for (int t = 1; t <= track; t++) {
		const int there = t < 18 ? 21 : t < 25 ? 19 : t < 31 ? 18 : 17;

		if (t == track && sec >= there) return -1;
		n += t == track ? sec : there;
	}
	return (size_t)(n + 1) * 256 <= len ? n * 256 : -1;
}

/* A file's chain of sectors, as one piece; 0: broken, or too long for a C64 */
static uint32_t read_file(const uint8_t *d64, size_t len, int track, int sec, uint8_t *out, uint32_t max)
{
	uint32_t n = 0;

	while (track) {
		const long at = sector(len, track, sec);

		if (at < 0) return 0;
		const uint8_t *b = d64 + at;
		const uint32_t have = b[0] ? 254 : b[1] > 1 ? (uint32_t)b[1] - 1 : 0;

		if (n + have > max) return 0;   /* (a chain that bites its tail ends here too) */
		memcpy(out + n, b + 2, have);
		n += have;
		track = b[0];
		sec = b[1];
		if (!have) break;
	}
	return n;
}

bool d64_open(struct d64_dir *d, const uint8_t *d64, size_t len)
{
	if (len < 174848 || len > 206114 || d64[sector(len, 18, 0) + 2] != 'A') return false;
	*d = (struct d64_dir){.d64 = d64, .len = len, .track = 18, .sec = 1};
	return true;
}

bool d64_next(struct d64_dir *d, uint8_t *out, uint32_t max, uint32_t *n)
{
	while (d->track && d->sectors < 19) {
		const long at = sector(d->len, d->track, d->sec);

		if (at < 0) return false;
		while (d->entry < 8) {   /* 8 files a sector */
			const uint8_t *e = d->d64 + at + 32 * d->entry++;

			if ((e[2] & 0x87) != 0x82) continue;   /* a program, closed */
			*n = read_file(d->d64, d->len, e[3], e[4], out, max);
			return true;
		}
		d->entry = 0;
		d->sectors++;
		d->track = d->d64[at];
		d->sec = d->d64[at + 1];
	}
	return false;
}
