/*
 * The clock's files in the flash: tunes, ROMs, games, comics in one area. Each file lies there in one piece, so it
 * is read in place through a pointer, as the emulators need it (littlefs would scatter its blocks). Written from the
 * Mac now and then (store_link.h), otherwise only read. Plain C; the platform brings the flash (struct store_flash).
 *
 * The area: two copies of the directory, then the files, each from a sector's start. A change goes to the older copy,
 * which then counts, so a power cut leaves the old directory or the new one. A file is moved (store_make_room) with a
 * mark for each sector done, and store_open() finishes the move after a power cut.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define STORE_SECTOR 4096u
#define STORE_PAGE 256u
#define STORE_FILES_MAX 255
#define STORE_NAME_MAX 52            /* with the 0: "gameboy/TETRIS", the kind before the slash */
#define STORE_DIR_SECTORS 4u         /* a copy of the directory; a sector for the marks follows it */
#define STORE_DATA (2u * (STORE_DIR_SECTORS + 1u) * STORE_SECTOR)   /* where the files begin */

struct store_file {
	char name[STORE_NAME_MAX];
	uint32_t offset, size, crc;   /* from the area's start; bytes; zlib's crc32 */
};

struct store_dir {
	char magic[8];
	uint32_t seq, count;          /* the copy with the higher seq counts */
	uint32_t move, move_to;       /* file move - 1 is on its way to move_to; 0: none */
	uint32_t spare[9];
	uint32_t crc;                 /* of all before it and the files' entries */
	struct store_file file[STORE_FILES_MAX];
};
_Static_assert(sizeof(struct store_file) == 64 && sizeof(struct store_dir) == STORE_DIR_SECTORS * STORE_SECTOR, "the directory's sectors");

/* The flash: base, where it is read; erase a sector; program whole pages from RAM. at: from the area's start */
struct store_flash {
	const uint8_t *base;
	uint32_t size;
	void (*erase)(uint32_t at);
	void (*program)(uint32_t at, const uint8_t *data, uint32_t n);
};

/* 20 KB of RAM to change something (the clock lends the C64 emulator's) */
struct store_work {
	struct store_dir dir;
	uint8_t sector[STORE_SECTOR];
};

uint32_t store_crc(uint32_t crc, const void *data, uint32_t n);   /* start with 0 */

/* At the start: finds the directory; work only for this call. False: none yet, the store is empty */
bool store_open(const struct store_flash *flash, struct store_work *work);

/* Reading: in place, no RAM. The pointers hold until the next change. kind: "gameboy/", its files by name */
int store_count(const char *kind);
const struct store_file *store_nth(const char *kind, int i);   /* NULL: no such file */
const struct store_file *store_find(const char *name);
const uint8_t *store_data(const struct store_file *f);         /* NULL for NULL */
const char *store_label(const struct store_file *f);           /* the name after the slash */

/* Changing: begin, then puts and removes, then commit; nothing counts before that */
enum store_err { STORE_OK, STORE_NO_ROOM, STORE_FULL, STORE_BAD_NAME, STORE_BAD_DATA };
void store_begin(struct store_work *work);
enum store_err store_put(const char *name, uint32_t size, uint32_t crc);
/* The file's data in order, STORE_SECTOR bytes a time, the last piece shorter; data in RAM. The last piece checks
 * the whole file as it is in the flash, and the file is in the directory */
enum store_err store_write(const uint8_t *data, uint32_t n);
uint32_t store_missing(void);         /* bytes of the file still to come */
bool store_remove(const char *name);
void store_commit(void);
/* Commits, then moves files together until one of this size fits. False: it can't */
bool store_make_room(uint32_t size);
uint32_t store_free(void);            /* bytes in free sectors, once committed */
