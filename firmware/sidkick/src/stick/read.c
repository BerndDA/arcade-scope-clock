/* read.h */
#include "read.h"

#include <string.h>
#include <strings.h>

#include "ff.h"

static FATFS fs;
static FIL file;
/* A file that comes in parts (SFILE_PART), in SFILE_NEW */
static struct { FIL f; bool open; uint32_t n, crc; } new;
static struct { char name[SFILE_NAME + 1]; uint32_t n, crc; } finished;    /* the last one */

enum sfile_result stick_mount(void)
{
	new.open = false;               /* (another stick, perhaps) */
	finished.name[0] = 0;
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

/* Folders on the way to it, as far as they are missing */
static void folders(const char *name)
{
	char part[SFILE_NAME + 1];

	for (uint32_t i = 0; name[i]; i++) {
		if (name[i] != '/' || !i) continue;
		memcpy(part, name, i);
		part[i] = 0;
		f_mkdir(part);          /* (it says so if it is there) */
	}
}

/* See sfile.h: a file is made once, full of zeros; then only its bytes change */
static enum sfile_result store(const struct sfile_ask *a, uint32_t *size)
{
	static const uint8_t none[512];
	UINT n;

	*size = 0;
	if (strncmp(a->name, SFILE_OURS, sizeof SFILE_OURS - 1) || strstr(a->name, "..") || a->size > SFILE_LARGEST) return SFILE_NOT_WRITTEN;
	FRESULT o = f_open(&file, a->name, FA_READ | FA_WRITE);
	if (o == FR_NO_FILE || o == FR_NO_PATH) {
		if (!a->size) return SFILE_NO_FILE;
		folders(a->name);
		o = f_open(&file, a->name, FA_READ | FA_WRITE | FA_CREATE_NEW);
		for (uint32_t at = 0; o == FR_OK && at < a->size; at += n) {
			const UINT m = a->size - at < sizeof none ? a->size - at : sizeof none;
			o = f_write(&file, none, m, &n);
			if (n != m) { f_close(&file); f_unlink(a->name); return SFILE_NOT_WRITTEN; }   /* full */
		}
		if (o == FR_OK) o = f_sync(&file);
	}
	if (o != FR_OK) return SFILE_NOT_WRITTEN;
	*size = (uint32_t)f_size(&file);
	bool ok = a->from <= *size && a->n <= *size - a->from && f_lseek(&file, a->from) == FR_OK;
	ok = ok && f_write(&file, a->data, a->n, &n) == FR_OK && n == a->n;
	return f_close(&file) == FR_OK && ok ? SFILE_OK : SFILE_NOT_WRITTEN;
}

/* See sfile.h */
static enum sfile_result fill(const struct sfile_ask *a, uint32_t *size)
{
	UINT n;

	*size = new.open ? new.n : 0;
	if (strncmp(a->name, SFILE_FOLDER, sizeof SFILE_FOLDER - 1) || !strncasecmp(a->name, SFILE_OURS, sizeof SFILE_OURS - 1) || !strcasecmp(a->name, SFILE_NEW) || strstr(a->name, "..") || strstr(a->name, "//") || strchr(a->name, '\\'))
		return SFILE_NOT_WRITTEN;
	if (a->fill == SFILE_AWAY) {
		const FRESULT r = f_unlink(a->name);
		return r == FR_OK || r == FR_NO_FILE || r == FR_NO_PATH ? SFILE_OK : SFILE_NOT_WRITTEN;
	}
	if (a->fill == SFILE_PART) {
		if (new.open && a->from + a->n == new.n && (a->from || sload_crc(0, a->data, a->n) == new.crc)) return SFILE_OK;         /* again: the answer got lost */
		if (!a->from) {
			if (new.open) f_close(&new.f);
			folders(SFILE_NEW);
			new.open = f_open(&new.f, SFILE_NEW, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK;
			new.n = new.crc = 0;
		}
		if (!new.open || a->from != new.n) return SFILE_NOT_WRITTEN;
		if (f_write(&new.f, a->data, a->n, &n) != FR_OK || n != a->n) {  /* full */
			f_close(&new.f);
			new.open = false;
			f_unlink(SFILE_NEW);
			return SFILE_NOT_WRITTEN;
		}
		new.crc = sload_crc(new.crc, a->data, n);
		*size = new.n += n;
		return SFILE_OK;
	}
	if (a->n != 4) return SFILE_NOT_WRITTEN;
	const uint32_t crc = sfile_get(a->data);
	if (!new.open) {                                /* again, as above */
		const bool same = !strcmp(finished.name, a->name) && finished.n == a->size && finished.crc == crc;
		if (same) *size = finished.n;
		return same ? SFILE_OK : SFILE_NOT_WRITTEN;
	}
	if (new.n != a->size || new.crc != crc) return SFILE_NOT_WRITTEN;
	new.open = false;
	if (f_close(&new.f) != FR_OK) return SFILE_NOT_WRITTEN;
	folders(a->name);
	const FRESULT r = f_unlink(a->name);
	if ((r != FR_OK && r != FR_NO_FILE) || f_rename(SFILE_NEW, a->name) != FR_OK) return SFILE_NOT_WRITTEN;
	strcpy(finished.name, a->name);
	finished.n = a->size;
	finished.crc = crc;
	return SFILE_OK;
}

static enum sfile_result opened(const char *name)
{
	const FRESULT o = f_open(&file, name, FA_READ);
	if (o == FR_NO_FILE || o == FR_NO_PATH || o == FR_INVALID_NAME || o == FR_DENIED) return SFILE_NO_FILE;
	return o == FR_OK ? SFILE_OK : SFILE_BROKEN;
}

enum sfile_result stick_read(const char *name, uint8_t *to, uint32_t max, uint32_t *size, bool (*go)(void))
{
	*size = 0;
	const enum sfile_result r = opened(name);
	if (r != SFILE_OK) return r;
	const uint32_t all = *size = (uint32_t)f_size(&file);
	bool ok = true;
	for (uint32_t at = 0; ok && all <= max && at < all; at += PIECE) {
		const UINT n = all - at < PIECE ? all - at : PIECE;
		UINT got = 0;
		ok = go() && f_read(&file, to + at, n, &got) == FR_OK && got == n;
	}
	f_close(&file);
	return ok ? SFILE_OK : SFILE_BROKEN;
}

void stick_serve(const struct sfile_ask *a, struct piece *(*room)(void), void (*push)(void))
{
	struct piece *p = room();
	enum sfile_result r = SFILE_OK;

	if (!p) return;
	if (a->write) {
		uint32_t has;
		r = a->fill ? fill(a, &has) : store(a, &has);
		stick_says(p, a, r, has);
		push();
		return;
	}
	r = opened(a->name);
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
