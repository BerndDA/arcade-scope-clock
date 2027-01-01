/* read.h */
#include "read.h"

#include <string.h>

#include "ff.h"

static FATFS fs;
static FIL file;

enum sfile_result stick_mount(void)
{
	const FRESULT r = f_mount(&fs, "", 1);
	return r == FR_OK ? SFILE_OK : r == FR_NO_FILESYSTEM ? SFILE_NO_FAT : SFILE_NO_DISK;
}

void stick_says(struct piece *p, const struct sfile_ask *a, enum sfile_result r, uint32_t size)
{
	p->what = SFILE_IS;
	p->number = a->number;
	p->speed = a->speed;
	p->at = size;
	p->len = r;
}

void stick_serve(const struct sfile_ask *a, struct piece *(*room)(void), void (*push)(void))
{
	struct piece *p = room();
	enum sfile_result r = SFILE_OK;

	if (!p) return;
	const FRESULT o = f_open(&file, a->name, FA_READ);
	if (o == FR_NO_FILE || o == FR_NO_PATH || o == FR_INVALID_NAME || o == FR_DENIED) r = SFILE_NO_FILE;
	else if (o != FR_OK) r = SFILE_BROKEN;
	const uint32_t size = r == SFILE_OK ? (uint32_t)f_size(&file) : 0;
	stick_says(p, a, r, size);
	push();
	if (r != SFILE_OK) return;
	uint32_t at = a->from;
	bool ok = at <= size && f_lseek(&file, at) == FR_OK;
	while (ok && at < size && (p = room())) {
		UINT n = PIECE - at % PIECE;            /* from then on whole sectors, straight to where they shall be */
		if (n > size - at) n = size - at;
		UINT got = 0;
		ok = f_read(&file, p->b, n, &got) == FR_OK && got == n;
		if (!ok) break;
		p->what = SFILE_DATA;
		p->number = a->number;
		p->speed = a->speed;
		p->at = at;
		p->len = n;
		push();
		at += n;
	}
	f_close(&file);
	if (!ok && (p = room())) { stick_says(p, a, SFILE_BROKEN, size); push(); }
}

uint32_t stick_packet(const struct piece *p, uint32_t *done, uint8_t *out)
{
	if (p->what == SFILE_IS) {
		if (*done) return 0;
		*done = 1;
		out[5] = (uint8_t)p->len;
		sfile_put(out + 6, p->at);
		return sfile_pack(out, SFILE_IS, p->number, 5);
	}
	uint32_t n = p->len - *done;
	if (!n) return 0;
	if (n > SFILE_MOST) n = SFILE_MOST;
	sfile_put(out + 5, p->at + *done);
	memcpy(out + 9, (const uint8_t *)p->b + *done, n);
	*done += n;
	return sfile_pack(out, SFILE_DATA, p->number, 4 + n);
}
