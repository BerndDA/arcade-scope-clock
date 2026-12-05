/*
 * SID player for the scope clock's SID board, on an nRF52840.
 *
 * The board shows up as a small USB drive in RAM (nothing goes to flash, and
 * it is empty after every power-up). Copy a .sid file onto it and it plays:
 * once a second the firmware rescans the drive, and when the listing has been
 * stable for a second, a file that wasn't there before (or changed size) is
 * loaded.
 */
#include "player.h"
#include "sid_bus.h"
#include "usb.h"

#include <ff.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

#define MNT       "/RAM:"
#define MAX_FILES 32
#define MAX_NAME  64

static FATFS fat_fs;
static struct fs_mount_t mnt = {
	.type = FS_FATFS,
	.mnt_point = MNT,
	.fs_data = &fat_fs,
	.storage_dev = (void *)"RAM",
};

struct entry {
	char name[MAX_NAME];
	uint32_t size;
};

struct listing {
	int n;
	uint32_t sig;
	struct entry e[MAX_FILES];
};

static struct listing scanned, acted;
static char current[MAX_NAME]; /* playing now, "" if nothing */
static int cur_song, cur_songs;

/* ------------------------------------------------------------ buttons */

enum { BTN_NEXT_FILE, BTN_PREV_FILE, BTN_NEXT_SONG, BTN_PREV_SONG, BTN_COUNT };

static atomic_t buttons;
static K_SEM_DEFINE(main_wake, 0, 1);

#define BTN_SPEC(i) GPIO_DT_SPEC_GET_OR(DT_ALIAS(sw##i), gpios, {0})
static const struct gpio_dt_spec btn[BTN_COUNT] = {BTN_SPEC(0), BTN_SPEC(1), BTN_SPEC(2),
						    BTN_SPEC(3)};
static struct gpio_callback btn_cb[BTN_COUNT];
static int64_t btn_last[BTN_COUNT];

static void btn_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	int i = cb - btn_cb;
	int64_t t = k_uptime_get();

	if (t - btn_last[i] < 250) {
		return; /* bounce */
	}
	btn_last[i] = t;
	atomic_set_bit(&buttons, i);
	k_sem_give(&main_wake);
}

static void buttons_init(void)
{
	for (int i = 0; i < BTN_COUNT; i++) {
		if (!btn[i].port || !gpio_is_ready_dt(&btn[i])) {
			continue;
		}
		gpio_pin_configure_dt(&btn[i], GPIO_INPUT);
		gpio_pin_interrupt_configure_dt(&btn[i], GPIO_INT_EDGE_TO_ACTIVE);
		gpio_init_callback(&btn_cb[i], btn_isr, BIT(btn[i].pin));
		gpio_add_callback(btn[i].port, &btn_cb[i]);
	}
}

/* -------------------------------------------------------- file system */

static int mount_ro(void)
{
	mnt.flags = FS_MOUNT_FLAG_READ_ONLY | FS_MOUNT_FLAG_NO_FORMAT;
	return fs_mount(&mnt);
}

static void write_file(const char *path, const char *text)
{
	struct fs_file_t f;

	fs_file_t_init(&f);
	if (fs_open(&f, path, FS_O_CREATE | FS_O_WRITE) == 0) {
		fs_write(&f, text, strlen(text));
		fs_close(&f);
	}
}

/* Before USB is up: a fresh FAT file system on the RAM disk. */
static int fs_setup(void)
{
	int err = fs_mkfs(FS_FATFS, (uintptr_t)"RAM:", NULL, 0);

	if (err) {
		LOG_ERR("mkfs: %d", err);
		return err;
	}
	mnt.flags = FS_MOUNT_FLAG_NO_FORMAT;
	err = fs_mount(&mnt);
	if (err) {
		LOG_ERR("mount after mkfs: %d", err);
		return err;
	}
	f_setlabel("RAM:SID PLAYER");
	/* Keep macOS from filling the small drive with its indexes */
	write_file(MNT "/.metadata_never_index", "");
	fs_mkdir(MNT "/.fseventsd");
	write_file(MNT "/.fseventsd/no_log", "");
	write_file(MNT "/README.TXT",
		   "Copy a .sid file (PSID or RSID) here and it plays.\r\n"
		   "This drive is in RAM: it is empty again after a power cycle.\r\n"
		   "nRF52840 DK buttons: 1/2 next/previous file, 3/4 next/previous subtune.\r\n");
	fs_unmount(&mnt);
	return 0;
}

static bool is_sid(const char *name)
{
	size_t n = strlen(name);

	return name[0] != '.' && n > 4 && strcasecmp(name + n - 4, ".sid") == 0;
}

static int cmp_entry(const void *a, const void *b)
{
	return strcasecmp(((const struct entry *)a)->name, ((const struct entry *)b)->name);
}

static uint32_t fnv(uint32_t h, const void *p, size_t n)
{
	const uint8_t *b = p;

	while (n--) {
		h = (h ^ *b++) * 16777619u;
	}
	return h;
}

/* List the .sid files in the root, sorted. The file system must be mounted. */
static void scan(struct listing *l)
{
	struct fs_dir_t dir;
	static struct fs_dirent ent;

	l->n = 0;
	fs_dir_t_init(&dir);
	if (fs_opendir(&dir, MNT "/") == 0) {
		while (fs_readdir(&dir, &ent) == 0 && ent.name[0] && l->n < MAX_FILES) {
			if (ent.type != FS_DIR_ENTRY_FILE || !is_sid(ent.name) ||
			    strlen(ent.name) >= MAX_NAME) {
				continue;
			}
			strcpy(l->e[l->n].name, ent.name);
			l->e[l->n].size = ent.size;
			l->n++;
		}
		fs_closedir(&dir);
	}
	qsort(l->e, l->n, sizeof(l->e[0]), cmp_entry);
	l->sig = 2166136261u;
	for (int i = 0; i < l->n; i++) {
		l->sig = fnv(l->sig, l->e[i].name, strlen(l->e[i].name));
		l->sig = fnv(l->sig, &l->e[i].size, sizeof(l->e[i].size));
	}
}

static int find(const struct listing *l, const char *name, uint32_t size, bool match_size)
{
	for (int i = 0; i < l->n; i++) {
		if (strcmp(l->e[i].name, name) == 0 && (!match_size || l->e[i].size == size)) {
			return i;
		}
	}
	return -1;
}

/* The file system must be mounted. song 0: the tune's start song. */
static void play(const char *name, int song)
{
	char path[sizeof(MNT) + 1 + MAX_NAME];

	snprintf(path, sizeof(path), MNT "/%s", name);
	if (name != current) {
		strcpy(current, name);
	}
	if (player_load(path, song, &cur_songs, &cur_song) != 0) {
		/* Leave it as current, so a fixed copy (new size) is picked up again */
		cur_songs = 0;
		player_stop();
	}
}

static void step_song(int dir)
{
	if (current[0] && cur_songs > 1) {
		play(current, ((cur_song - 1 + dir) % cur_songs + cur_songs) % cur_songs + 1);
	}
}

/* ---------------------------------------------------------------- main */

static void step_file(const struct listing *l, int dir)
{
	int i = find(l, current, 0, false);

	if (l->n == 0) {
		return;
	}
	i = (i < 0) ? 0 : ((i + dir) % l->n + l->n) % l->n;
	play(l->e[i].name, 0);
}

int main(void)
{
	LOG_INF("SID player starting");

	if (sid_bus_init() != 0) {
		LOG_ERR("SID bus failed, continuing without sound");
	}
	player_init();
	buttons_init();

	if (fs_setup() == 0 && mount_ro() == 0) {
		scan(&acted);
		fs_unmount(&mnt);
	}
	scanned = acted;

	usb_start();
	LOG_INF("USB drive ready: copy a .sid file onto it");

	for (;;) {
		k_sem_take(&main_wake, K_SECONDS(1));

		if (mount_ro() != 0) {
			continue;
		}
		uint32_t prev_sig = scanned.sig;

		scan(&scanned);

		if (atomic_test_and_clear_bit(&buttons, BTN_NEXT_FILE)) {
			step_file(&scanned, 1);
		}
		if (atomic_test_and_clear_bit(&buttons, BTN_PREV_FILE)) {
			step_file(&scanned, -1);
		}
		if (atomic_test_and_clear_bit(&buttons, BTN_NEXT_SONG)) {
			step_song(1);
		}
		if (atomic_test_and_clear_bit(&buttons, BTN_PREV_SONG)) {
			step_song(-1);
		}

		/* Act only on a listing that held still for one scan */
		if (scanned.sig == prev_sig && scanned.sig != acted.sig) {
			int fresh = -1;

			for (int i = 0; i < scanned.n && fresh < 0; i++) {
				if (find(&acted, scanned.e[i].name, scanned.e[i].size, true) < 0) {
					fresh = i;
				}
			}
			if (fresh >= 0) {
				LOG_INF("new file: %s", scanned.e[fresh].name);
				play(scanned.e[fresh].name, 0);
			} else if (current[0] && find(&scanned, current, 0, false) < 0) {
				LOG_INF("%s was removed", current);
				current[0] = 0;
				player_stop();
				if (scanned.n > 0) {
					play(scanned.e[0].name, 0);
				}
			}
			acted = scanned;
		}
		fs_unmount(&mnt);
	}
	return 0;
}
