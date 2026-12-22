/* The clock's files in the flash, see store.h */
#include "store.h"

#include <stddef.h>
#include <string.h>

#define MAGIC "SCSTORE1"
#define SLOT ((STORE_DIR_SECTORS + 1u) * STORE_SECTOR)
#define MARKS (STORE_DIR_SECTORS * STORE_SECTOR)   /* in a slot */

static const struct store_flash *flash;
static const struct store_dir *active;   /* in the flash; NULL: an empty store */
static struct store_work *work;
static bool dirty;
static struct { struct store_file f; uint32_t done; } put;   /* size 0: none */

static uint32_t sectors(uint32_t size) { return (size + STORE_SECTOR - 1) / STORE_SECTOR; }
static uint32_t end_of(const struct store_file *f) { return f->offset + sectors(f->size) * STORE_SECTOR; }

uint32_t store_crc(uint32_t crc, const void *data, uint32_t n)
{
	static const uint32_t t[16] = {
		0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
		0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
	const uint8_t *p = data;

	crc = ~crc;
	while (n--) {
		crc ^= *p++;
		crc = crc >> 4 ^ t[crc & 15];
		crc = crc >> 4 ^ t[crc & 15];
	}
	return ~crc;
}

static uint32_t dir_crc(const struct store_dir *d)
{
	return store_crc(store_crc(0, d, offsetof(struct store_dir, crc)), d->file, d->count * sizeof d->file[0]);
}

static bool valid(const struct store_dir *d)
{
	if (memcmp(d->magic, MAGIC, 8) || d->count > STORE_FILES_MAX || d->move > d->count || d->crc != dir_crc(d)) return false;
	for (uint32_t i = 0; i < d->count; i++) {
		const struct store_file *f = &d->file[i];
		if (f->offset < STORE_DATA || f->offset % STORE_SECTOR || f->offset > flash->size || !f->size
		    || f->size > flash->size - f->offset || f->name[STORE_NAME_MAX - 1]) return false;
	}
	return true;
}

/* work's directory to the copy that doesn't count, which then does */
static void write_dir(bool marks)
{
	struct store_dir *d = &work->dir;
	const uint32_t at = active && (const uint8_t *)active == flash->base ? SLOT : 0;
	const uint32_t n = (uint32_t)offsetof(struct store_dir, file) + d->count * (uint32_t)sizeof d->file[0];

	memcpy(d->magic, MAGIC, 8);
	d->seq = active ? active->seq + 1 : 1;
	d->crc = dir_crc(d);
	if (marks) flash->erase(at + MARKS);   /* before the directory that needs them blank */
	for (uint32_t s = 0; s < n; s += STORE_SECTOR) flash->erase(at + s);
	flash->program(at, (const uint8_t *)d, (n + STORE_PAGE - 1) / STORE_PAGE * STORE_PAGE);
	active = (const struct store_dir *)(const void *)(flash->base + at);
	dirty = false;
}

/* The move the active directory tells of, from the first sector without a mark. It goes down, so a sector is only
 * written over once it has been copied itself. work's directory is the active one */
static void finish_move(void)
{
	struct store_dir *d = &work->dir;
	struct store_file *f = &d->file[d->move - 1];
	const uint8_t *marks = (const uint8_t *)active + MARKS;
	const uint32_t n = sectors(f->size), marks_at = (uint32_t)(marks - flash->base);
	uint32_t k = 0;

	while (k < n && marks[k] == 0) k++;
	for (; k < n; k++) {
		const uint32_t to = d->move_to + k * STORE_SECTOR;
		memcpy(work->sector, flash->base + f->offset + k * STORE_SECTOR, STORE_SECTOR);
		flash->erase(to);
		flash->program(to, work->sector, STORE_SECTOR);
		memset(work->sector, 0xFF, STORE_PAGE);   /* (0xFF leaves the marks beside it) */
		work->sector[k % STORE_PAGE] = 0;
		flash->program(marks_at + k / STORE_PAGE * STORE_PAGE, work->sector, STORE_PAGE);
	}
	f->offset = d->move_to;
	d->move = d->move_to = 0;
	write_dir(false);
}

bool store_open(const struct store_flash *fl, struct store_work *w)
{
	flash = fl;
	active = NULL;
	work = NULL;
	put.f.size = 0;
	for (uint32_t at = 0; at <= SLOT; at += SLOT) {
		const struct store_dir *d = (const struct store_dir *)(const void *)(flash->base + at);
		if (valid(d) && (!active || d->seq > active->seq)) active = d;
	}
	if (active && active->move) {
		store_begin(w);
		finish_move();
		work = NULL;
	}
	return active != NULL;
}

int store_count(const char *kind)
{
	const size_t len = strlen(kind);
	int n = 0;

	for (uint32_t i = 0; active && i < active->count; i++) n += !strncmp(active->file[i].name, kind, len);
	return n;
}

const struct store_file *store_nth(const char *kind, int n)
{
	const size_t len = strlen(kind);

	for (uint32_t i = 0; active && n >= 0 && i < active->count; i++)
		if (!strncmp(active->file[i].name, kind, len) && !n--) return &active->file[i];
	return NULL;
}

static struct store_file *find_in(const struct store_dir *d, const char *name)
{
	for (uint32_t i = 0; d && i < d->count; i++)
		if (!strcmp(d->file[i].name, name)) return (struct store_file *)(uintptr_t)&d->file[i];
	return NULL;
}

const struct store_file *store_find(const char *name) { return find_in(active, name); }
const uint8_t *store_data(const struct store_file *f) { return f ? flash->base + f->offset : NULL; }

const char *store_label(const struct store_file *f)
{
	const char *s = strchr(f->name, '/');
	return s ? s + 1 : f->name;
}

void store_begin(struct store_work *w)
{
	work = w;
	dirty = false;
	put.f.size = 0;
	if (active) memcpy(&w->dir, active, sizeof w->dir);
	else memset(&w->dir, 0, sizeof w->dir);
}

/* Past a file that is in the way of n bytes at at; at itself: none is */
static uint32_t past(const struct store_dir *d, uint32_t at, uint32_t n)
{
	for (uint32_t i = 0; d && i < d->count; i++)
		if (d->file[i].offset < at + n && end_of(&d->file[i]) > at) return end_of(&d->file[i]);
	return at;
}

/* The first gap for size bytes, 0: none. What the active directory has stays too, until the new one counts */
static uint32_t gap(uint32_t size)
{
	uint32_t at = STORE_DATA;

	if (!size || size > flash->size - STORE_DATA) return 0;
	const uint32_t n = sectors(size) * STORE_SECTOR;
	while (at + n <= flash->size) {
		uint32_t next = past(&work->dir, at, n);
		if (next == at) next = past(active, at, n);
		if (next == at) return at;
		at = next;
	}
	return 0;
}

enum store_err store_put(const char *name, uint32_t size, uint32_t crc)
{
	const size_t len = strlen(name);

	put.f.size = 0;
	if (!len || len >= STORE_NAME_MAX || !strchr(name, '/')) return STORE_BAD_NAME;
	if (!size) return STORE_BAD_DATA;
	if (work->dir.count == STORE_FILES_MAX && !find_in(&work->dir, name)) return STORE_FULL;
	const uint32_t at = gap(size);
	if (!at) return STORE_NO_ROOM;
	memset(&put, 0, sizeof put);
	memcpy(put.f.name, name, len);
	put.f.offset = at;
	put.f.size = size;
	put.f.crc = crc;
	return STORE_OK;
}

uint32_t store_missing(void) { return put.f.size - put.done; }

enum store_err store_write(const uint8_t *data, uint32_t n)
{
	const uint32_t left = store_missing(), at = put.f.offset + put.done;

	if (!left || n != (left < STORE_SECTOR ? left : STORE_SECTOR)) return STORE_BAD_DATA;
	memset(work->sector, 0xFF, STORE_SECTOR);
	memcpy(work->sector, data, n);
	flash->erase(at);
	flash->program(at, work->sector, (n + STORE_PAGE - 1) / STORE_PAGE * STORE_PAGE);
	put.done += n;
	if (put.done < put.f.size) return STORE_OK;

	const bool good = store_crc(0, flash->base + put.f.offset, put.f.size) == put.f.crc;
	if (good) {
		struct store_file *f = find_in(&work->dir, put.f.name);
		*(f ? f : &work->dir.file[work->dir.count++]) = put.f;
		dirty = true;
	}
	memset(&put, 0, sizeof put);
	return good ? STORE_OK : STORE_BAD_DATA;
}

bool store_remove(const char *name)
{
	struct store_file *f = find_in(&work->dir, name);

	if (!f) return false;
	*f = work->dir.file[--work->dir.count];
	dirty = true;
	return true;
}

void store_commit(void)
{
	struct store_dir *d = &work->dir;

	if (!dirty) return;
	for (uint32_t i = 1; i < d->count; i++) {   /* by name, as the menus show them */
		const struct store_file f = d->file[i];
		uint32_t k = i;
		for (; k && strcmp(d->file[k - 1].name, f.name) > 0; k--) d->file[k] = d->file[k - 1];
		d->file[k] = f;
	}
	write_dir(false);
}

bool store_make_room(uint32_t size)
{
	struct store_dir *d = &work->dir;
	uint32_t at = STORE_DATA;

	put.f.size = 0;
	store_commit();
	if (!size || size > flash->size || sectors(size) * STORE_SECTOR > store_free()) return false;
	while (!gap(size)) {
		uint32_t next = STORE_FILES_MAX;   /* the first file from at on */
		for (uint32_t i = 0; i < d->count; i++)
			if (d->file[i].offset >= at && (next == STORE_FILES_MAX || d->file[i].offset < d->file[next].offset)) next = i;
		if (next == STORE_FILES_MAX) return false;
		if (d->file[next].offset > at) {
			d->move = next + 1;
			d->move_to = at;
			write_dir(true);
			finish_move();
		}
		at = end_of(&d->file[next]);
	}
	return true;
}

uint32_t store_free(void)
{
	uint32_t used = STORE_DATA;
	const struct store_dir *d = work ? &work->dir : active;

	for (uint32_t i = 0; d && i < d->count; i++) used += sectors(d->file[i].size) * STORE_SECTOR;
	return flash->size - used;
}
