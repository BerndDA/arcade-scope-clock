/* The store on a simulated flash: a model of what must be in it, with the power cut at random moments; and
 *   store_test pty FILE   the clock's end of store_link on a pty, for tools/store.py's test (its name on stdout) */
#define _XOPEN_SOURCE 600
#define _DARWIN_C_SOURCE
#include "store_link.h"

#include <fcntl.h>
#include <poll.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define CHECK(c) do { if (!(c)) { printf("store_test.c:%d: %s (round %d)\n", __LINE__, #c, round_no); exit(1); } } while (0)

#define SIZE_MAX_ 0x2AC000u
static _Alignas(8) uint8_t mem[SIZE_MAX_];
static struct store_link_work w;
static int round_no;
static long power = -1;              /* flash steps until the cut; -1: never */
static jmp_buf cut;
static long cuts, moves_cut;

static uint32_t rnd(uint32_t n)
{
	static uint32_t x = 2463534242u;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	return x % n;
}

/* A step the power may fail in: then part of it has happened */
static bool fails(void) { return power >= 0 && power-- == 0; }

static struct store_flash fl;
static void f_erase(uint32_t at)
{
	CHECK(at % STORE_SECTOR == 0 && at + STORE_SECTOR <= fl.size);
	if (fails()) {
		for (uint32_t i = 0; i < STORE_SECTOR; i++) if (rnd(2)) mem[at + i] = (uint8_t)(mem[at + i] | rnd(256));
		longjmp(cut, 1);
	}
	memset(mem + at, 0xFF, STORE_SECTOR);
}
static void f_program(uint32_t at, const uint8_t *data, uint32_t n)
{
	CHECK(at % STORE_PAGE == 0 && n % STORE_PAGE == 0 && at + n <= fl.size);
	for (uint32_t p = 0; p < n; p += STORE_PAGE) {
		const uint32_t part = fails() ? rnd(STORE_PAGE) : STORE_PAGE;
		for (uint32_t i = p; i < p + part; i++) {
			CHECK(data[i] == 0xFF || mem[at + i] == 0xFF);   /* only on erased flash */
			mem[at + i] &= data[i];
		}
		if (part < STORE_PAGE) longjmp(cut, 1);
	}
}
static struct store_flash fl = {mem, 0, f_erase, f_program};

/* The model: name i has version v (0: not there), its bytes follow from both */
#define NAMES 40
struct model { uint32_t v[NAMES], size[NAMES]; };
static struct model now, next, mid;   /* committed; with this session's changes; what making room is committing */

static void name_of(int i, char *s) { sprintf(s, "%s/file%02d", i % 3 ? "tunes" : "gameboy", i); }
static uint8_t byte_of(int i, uint32_t v, uint32_t k) { return (uint8_t)((k * 2654435761u >> 11) + v * 31 + (uint32_t)i * 7); }

static bool is(const struct model *m)
{
	int n = 0;
	for (int i = 0; i < NAMES; i++) {
		char s[32];
		name_of(i, s);
		const struct store_file *f = store_find(s);
		if (!f != !m->v[i]) return false;
		if (!f) continue;
		n++;
		if (f->size != m->size[i]) return false;
		const uint8_t *d = store_data(f);
		for (uint32_t k = 0; k < f->size; k++) if (d[k] != byte_of(i, m->v[i], k)) return false;
	}
	if (n != store_count("") || n != store_count("tunes/") + store_count("gameboy/")) return false;
	for (int i = 1; i < n; i++) if (strcmp(store_nth("", i - 1)->name, store_nth("", i)->name) >= 0) return false;
	return !store_nth("", n);
}

static enum store_err put_file(int i, uint32_t v, uint32_t size)
{
	static uint8_t data[SIZE_MAX_];
	char s[32];
	name_of(i, s);
	for (uint32_t k = 0; k < size; k++) data[k] = byte_of(i, v, k);
	const uint32_t crc = store_crc(0, data, size);
	enum store_err e = store_put(s, size, crc);
	if (e == STORE_NO_ROOM) {
		mid = next;
		const bool room = store_make_room(size);
		now = next;
		if (room) { e = store_put(s, size, crc); CHECK(e == STORE_OK); }
	}
	for (uint32_t k = 0; !e && k < size; k += STORE_SECTOR) e = store_write(data + k, size - k < STORE_SECTOR ? size - k : STORE_SECTOR);
	return e;
}

static void random_rounds(int rounds)
{
	static uint32_t version;
	long filled = 0;

	fl.size = 0x40000 + STORE_DATA;
	memset(mem, 0xA5, sizeof mem);   /* what was there before the store */
	memset(&now, 0, sizeof now);
	CHECK(!store_open(&fl, &w.store) && is(&now));
	for (round_no = 1; round_no <= rounds; round_no++) {
		power = rnd(3) ? (long)rnd(rnd(4) ? 60 : 1200) : -1;
		next = mid = now;
		if (setjmp(cut)) {
			cuts++;
			do {     /* and again while it starts */
				power = rnd(3) ? -1 : (long)rnd(100);
				for (int c = 0; c < 2; c++) {
					const struct store_dir *d = (const void *)(mem + c * (STORE_DATA / 2));
					moves_cut += d->move != 0 && d->move < 256;
				}
			} while (setjmp(cut));
			store_open(&fl, &w.store);
			power = -1;
			/* as committed last, or what was being committed */
			if (is(&mid)) now = mid;
			else CHECK(is(&now));
			continue;
		}
		store_begin(&w.store);
		for (int k = (int)rnd(4) + 1; k--;) {
			const int i = (int)rnd(NAMES);
			char s[32];
			name_of(i, s);
			if (rnd(3) == 0) {
				const bool there = next.v[i];
				next.v[i] = 0;
				CHECK(store_remove(s) == there);
			} else {
				const uint32_t size = 1 + rnd(rnd(5) ? 9000 : 60000), v = ++version;
				const enum store_err e = put_file(i, v, size);
				CHECK(e == STORE_OK || e == STORE_NO_ROOM);
				if (e == STORE_NO_ROOM) { CHECK(store_free() < (size + STORE_SECTOR - 1) / STORE_SECTOR * STORE_SECTOR); filled++; continue; }
				next.v[i] = v;
				next.size[i] = size;
			}
		}
		if (rnd(10)) { mid = next; store_commit(); now = next; }
		else {     /* the Mac went away: not committed */
			power = -1;
			store_open(&fl, &w.store);
		}
		power = -1;
		CHECK(is(&now));
		store_open(&fl, &w.store);
		CHECK(is(&now));
	}
	printf("%d rounds, %ld power cuts (%ld with a move under way), %ld times full: every file whole\n", rounds, cuts, moves_cut, filled);
	CHECK(cuts > rounds / 10 && moves_cut > 20 && filled > 10);
}

static void simple(void)
{
	fl.size = SIZE_MAX_;
	memset(mem, 0xFF, sizeof mem);
	CHECK(store_crc(0, "123456789", 9) == 0xCBF43926u);
	CHECK(!store_open(&fl, &w.store) && !store_find("a/b") && !store_data(NULL));
	store_begin(&w.store);
	CHECK(store_put("noslash", 5, 0) == STORE_BAD_NAME && store_put("a/b", 0, 0) == STORE_BAD_DATA);
	CHECK(store_put("a/b", 5, 1) == STORE_OK && store_write((const uint8_t *)"hello", 5) == STORE_BAD_DATA);   /* wrong crc */
	CHECK(store_put("a/b", 5000, 1) == STORE_OK && store_write((const uint8_t *)"hello", 5) == STORE_BAD_DATA);   /* wrong piece */
	CHECK(store_put("a/b", 0xFFFFFFFFu, 1) == STORE_NO_ROOM && !store_make_room(0xFFFFFFFFu));
	CHECK(store_free() == fl.size - STORE_DATA);
	for (int i = 0; i < STORE_FILES_MAX; i++) {
		char s[16];
		snprintf(s, sizeof s, "n/%d", i);
		CHECK(store_put(s, 5, store_crc(0, "hello", 5)) == STORE_OK && store_write((const uint8_t *)"hello", 5) == STORE_OK);
	}
	CHECK(store_put("n/more", 5, 0) == STORE_FULL && store_put("n/7", 5, 0) == STORE_OK && !store_count(""));
	store_commit();
	CHECK(store_count("n/") == STORE_FILES_MAX && !strcmp(store_label(store_nth("n/", 1)), "1") && !memcmp(store_data(store_find("n/254")), "hello", 5));
}

/* The clock on a pty */
static int fd;
static bool p_read(uint8_t *b, uint32_t n)
{
	while (n) {
		struct pollfd p = {fd, POLLIN, 0};
		if (poll(&p, 1, 5000) <= 0) return false;
		const ssize_t r = read(fd, b, n);
		if (r <= 0) return false;
		b += r;
		n -= (uint32_t)r;
	}
	return true;
}
static void p_line(const char *s) { dprintf(fd, "some log\r\n%s\r\n", s); }

static void pty(const char *file)
{
	static const struct store_link_io io = {p_read, p_line};
	struct termios t;
	fd = posix_openpt(O_RDWR | O_NOCTTY);
	CHECK(fd >= 0 && !grantpt(fd) && !unlockpt(fd));
	const int keep = open(ptsname(fd), O_RDWR | O_NOCTTY);   /* so the line stays when the tool closes it */
	CHECK(keep >= 0 && !tcgetattr(keep, &t));
	cfmakeraw(&t);
	tcsetattr(keep, TCSANOW, &t);
	fl.size = SIZE_MAX_;
	memset(mem, 0x5A, sizeof mem);
	FILE *f = fopen(file, "rb");
	if (f) { if (fread(mem, 1, sizeof mem, f) != sizeof mem) memset(mem, 0x5A, sizeof mem); fclose(f); }
	store_open(&fl, &w.store);
	printf("%s\n", ptsname(fd));
	fflush(stdout);
	char line[32];
	size_t n = 0;
	for (;;) {
		char c;
		if (read(fd, &c, 1) != 1) break;
		if (c == '@') n = 0;
		if (c != '\r') { if (n < sizeof line - 1) line[n++] = c; continue; }
		line[n] = 0;
		n = 0;
		if (strcmp(line, "@upload")) continue;
		fprintf(stderr, "session %s\n", store_link_run(&io, &w) ? "ended" : "broken off");
		store_open(&fl, &w.store);
		f = fopen(file, "wb");
		fwrite(mem, 1, sizeof mem, f);
		fclose(f);
	}
}

int main(int argc, char **argv)
{
	if (argc == 3 && !strcmp(argv[1], "pty")) { pty(argv[2]); return 0; }
	simple();
	random_rounds(argc > 1 ? atoi(argv[1]) : 20000);
	printf("store: ok\n");
	return 0;
}
