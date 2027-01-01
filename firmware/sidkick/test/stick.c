/* src/stick/read.c and ../common/snes/sfile.c, both ends, on the Mac; the stick is an image:
 *   stick IMAGE NAME RESULT [CRC32 LOSS]   LOSS: of so many bytes on the wire one is lost or wrong, 0: none
 *   stick IMAGE write              what the clock keeps, written to the image (a copy)
 *   stick IMAGE fill               the clock fills it (a copy) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio.h"
#include "read.h"

static FILE *img;
static bool may_write;
static uint32_t writes, lowest = UINT32_MAX;    /* sectors */
DSTATUS disk_status(BYTE d) { return d ? STA_NOINIT : may_write ? 0 : STA_PROTECT; }
DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
DRESULT disk_read(BYTE d, BYTE *to, LBA_t at, UINT n) { (void)d; return !fflush(img) && !fseek(img, (long)at * 512, SEEK_SET) && fread(to, 512, n, img) == n ? RES_OK : RES_ERROR; }
DRESULT disk_write(BYTE d, const BYTE *from, LBA_t at, UINT n) 
{
	(void)d;
	if (!may_write) { printf("stick: it writes\n"); exit(1); }
	for (UINT i = 0; i < n; i++) if (at + i < lowest) lowest = (uint32_t)(at + i);
	writes += n;
	return !fseek(img, (long)at * 512, SEEK_SET) && fwrite(from, 512, n, img) == n ? RES_OK : RES_ERROR;
}
DRESULT disk_ioctl(BYTE d, BYTE cmd, void *p) { (void)d; (void)cmd; (void)p; return RES_OK; }

static uint8_t ring[32768], *file;
static uint32_t wr, loss, asks, most;
static struct sfile_rx rx = { .ring = ring, .mask = sizeof ring - 1 };
static struct piece piece;
static bool again;

static void take(uint32_t at, const uint8_t *d, uint32_t n) { if (at + n > most) { most = at + n; file = realloc(file, most); } memcpy(file + at, d, n); }
static struct piece *room(void) { return again ? NULL : &piece; }
static void push(void)
{
	uint8_t out[SFILE_MOST + 4 + SFILE_ROUND];
	uint32_t done = 0, n;

	while ((n = stick_packet(&piece, &done, out))) {
		for (uint32_t i = 0; i < n; i++) {
			const bool bad = loss && !(rand() % (int)loss);
			if (bad && rand() & 1) continue;
			ring[wr++ & rx.mask] = (uint8_t)(out[i] ^ (bad ? 1 << rand() % 8 : 0));
		}
		if (sfile_take(&rx, wr, take)) again = true;
	}
}

/* One request, over the bus and back. Returns the result */
static int says;
static uint32_t says_size;
static void pushed(void) { says = (int)piece.len; says_size = piece.at; }
static int request(struct sfile_ask *q)
{
	static struct sfile_heard h;
	static uint8_t b[SFILE_REQUEST];
	struct sfile_ask a;
	bool whole = false;

	q->speed = 30;
	q->number++;
	const uint32_t n = sfile_request(b, q);
	for (uint32_t i = 0; i < n; i++) whole = sfile_heard(&h, i ? SFILE_MORE : SFILE_BEGIN, b[i], &a);
	if (!whole) return -1;
	says = -2;
	stick_serve(&a, room, pushed);
	return says;
}
#define MUST(c) do { if (!(c)) { printf("stick: writing: line %d\n", __LINE__); return 1; } } while (0)
static int writing(void)
{
	static uint8_t d[SFILE_BYTES], back[2 * SFILE_BYTES + 1], want[2 * SFILE_BYTES];
	struct sfile_ask q = { .write = true, .data = d, .n = 2084, .size = 2 * SFILE_BYTES };
	FIL f;
	UINT n;

	may_write = true;
	MUST(stick_mount() == SFILE_OK);
	strcpy(q.name, "scope-clock/state/kart");
	for (int k = 0; k < 200; k++) {
		const uint32_t slot = (uint32_t)k & 1, was = writes;
		for (uint32_t i = 0; i < q.n; i++) d[i] = (uint8_t)rand();
		q.from = slot * SFILE_BYTES;
		memcpy(want + q.from, d, q.n);
		lowest = UINT32_MAX;
		const int said = request(&q);
		if (said != SFILE_OK || says_size != sizeof want) printf("stick: writing: round %d: %d, %u bytes\n", k, said, says_size);
		MUST(said == SFILE_OK && says_size == sizeof want);
		/* after the first: its sectors and the folder's line with the date, nothing else */
		MUST(f_open(&f, q.name, FA_READ) == FR_OK && f_read(&f, back, sizeof back, &n) == FR_OK && n == sizeof want && !memcmp(back, want, n));
		if (k) MUST(writes - was <= 7 && lowest >= f.obj.fs->database);
		f_close(&f);
	}
	const uint32_t was = writes;
	q.from = SFILE_BYTES + 1000; MUST(request(&q) == SFILE_NOT_WRITTEN);    /* behind its end */
	q.from = 0xFFFFFFFF; MUST(request(&q) == SFILE_NOT_WRITTEN);
	q.from = 0;
	strcpy(q.name, "SCOPE.BIN"); MUST(request(&q) == SFILE_NOT_WRITTEN);
	strcpy(q.name, "scope-clock/state/../../SCOPE.BIN"); MUST(request(&q) == SFILE_NOT_WRITTEN);
	strcpy(q.name, "scope-clock/state/other"); q.size = SFILE_LARGEST + 1; MUST(request(&q) == SFILE_NOT_WRITTEN);
	q.size = 0; MUST(request(&q) == SFILE_NO_FILE);
	MUST(writes - was <= 2);
	q.n = SFILE_BYTES + 1; MUST(request(&q) == -1);
	q.n = SFILE_BYTES; q.size = SFILE_BYTES; MUST(request(&q) == SFILE_OK);
	q.data = (const uint8_t *)"x"; q.n = 1; q.from = 5; MUST(request(&q) == SFILE_OK);
	fflush(img);
	printf("stick: writing: 200 times in place, nothing elsewhere: ok\n");
	return 0;
}

/* As the clock fills it: whole files in parts, some said twice or not at all */
static bool same(const char *name, const uint8_t *d, uint32_t size)
{
	static uint8_t b[300000];
	FIL f;
	UINT n = 0;
	const bool ok = f_open(&f, name, FA_READ) == FR_OK && f_size(&f) == size && f_read(&f, b, sizeof b, &n) == FR_OK && n == size && !memcmp(b, d, size);
	f_close(&f);
	return ok;
}
static uint8_t big[300000];
static int part(struct sfile_ask *q, uint32_t at, uint32_t size)
{
	q->fill = SFILE_PART;
	q->from = at;
	q->n = size - at < SFILE_BYTES ? size - at : SFILE_BYTES;
	q->data = big + at;
	q->size = size;
	return request(q);
}
static int whole(struct sfile_ask *q, uint32_t size, uint32_t crc)
{
	static uint8_t c[4];
	sfile_put(c, crc);
	q->fill = SFILE_WHOLE;
	q->from = 0;
	q->size = size;
	q->data = c;
	q->n = 4;
	return request(q);
}
static int filling(void)
{
	static const char *const odd[] = { "SCOPE.BIN", "scope-clock/state/kart", "scope-clock/STATE/kart", "scope-clock//state/kart", "scope-clock/../SCOPE.BIN", "scope-clock/new.tmp", "scope-clock\\state\\kart" };
	struct sfile_ask q = { .write = true };
	FILINFO info;

	may_write = true;
	MUST(stick_mount() == SFILE_OK);
	for (int k = 0; k < 60; k++) {
		const uint32_t size = k == 1 ? SFILE_BYTES : k == 2 ? 1 : 1 + (uint32_t)rand() % (k % 10 ? 9000 : sizeof big - 1);
		for (uint32_t i = 0; i < size; i++) big[i] = (uint8_t)rand();
		snprintf(q.name, sizeof q.name, "scope-clock/%s/%08x", k & 1 ? "games" : "tunesaa", k % 7);     /* some are there already */
		if (!(k % 5)) { MUST(part(&q, 0, sizeof big) == SFILE_OK); if (k & 1) MUST(part(&q, SFILE_BYTES, sizeof big) == SFILE_OK); big[0]++; }  /* one that broke off */
		for (uint32_t at = 0; at < size; at += q.n) {
			MUST(part(&q, at, size) == SFILE_OK && says_size == at + q.n);
			if (!(rand() % 4)) MUST(part(&q, at, size) == SFILE_OK && says_size == at + q.n);      /* its answer got lost */
			if (at + 2 * SFILE_BYTES < size && !(rand() % 4)) { MUST(part(&q, at + 2 * SFILE_BYTES, size) == SFILE_NOT_WRITTEN && says_size == at + SFILE_BYTES); q.n = SFILE_BYTES; }
		}
		const uint32_t crc = sload_crc(0, big, size);
		MUST(whole(&q, size, crc ^ 1) == SFILE_NOT_WRITTEN);
		MUST(whole(&q, size + 1, crc) == SFILE_NOT_WRITTEN);
		MUST(whole(&q, size, crc) == SFILE_OK && whole(&q, size, crc) == SFILE_OK);
		MUST(whole(&q, size, crc ^ 1) == SFILE_NOT_WRITTEN);
		MUST(same(q.name, big, size) && f_stat(SFILE_NEW, &info) == FR_NO_FILE);
	}
	q.fill = SFILE_AWAY;
	q.n = 1;
	MUST(request(&q) == SFILE_OK && f_stat(q.name, &info) == FR_NO_FILE && request(&q) == SFILE_OK);
	for (unsigned k = 0; k < sizeof odd / sizeof *odd; k++) {
		strcpy(q.name, odd[k]);
		MUST(part(&q, 0, 100) == SFILE_NOT_WRITTEN && whole(&q, 100, 0) == SFILE_NOT_WRITTEN);
		q.fill = SFILE_AWAY;
		MUST(request(&q) == SFILE_NOT_WRITTEN);
	}
	/* full */
	strcpy(q.name, "scope-clock/full");
	uint32_t at = 0;
	int r = SFILE_OK;
	FIL f;
	UINT n;
	MUST(f_open(&f, "fills", FA_WRITE | FA_CREATE_NEW) == FR_OK);
	while (f_write(&f, big, sizeof big, &n) == FR_OK && n == sizeof big) {}
	f_lseek(&f, f_size(&f) - 50000); f_truncate(&f); f_close(&f);
	for (; at < sizeof big && r == SFILE_OK; at += q.n) r = part(&q, at, sizeof big);
	MUST(r == SFILE_NOT_WRITTEN && at > 40000 && f_stat(SFILE_NEW, &info) == FR_NO_FILE && f_stat(q.name, &info) == FR_NO_FILE);
	f_unlink("fills");
	MUST(part(&q, 0, 100) == SFILE_OK && whole(&q, 100, sload_crc(0, big, 100)) == SFILE_OK && same(q.name, big, 100));
	fflush(img);
	printf("stick: filling: whole files in parts, over others, broken off, a full stick: ok\n");
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 3 && !strcmp(argv[2], "write")) return !(img = fopen(argv[1], "r+b")) ? 2 : writing();
	if (argc == 3 && !strcmp(argv[2], "fill")) return !(img = fopen(argv[1], "r+b")) ? 2 : filling();
	struct sfile_heard h = { 0 };
	struct sfile_ask a;
	uint8_t q[16 + SFILE_NAME];

	if (argc < 4 || !(img = fopen(argv[1], "rb"))) return 2;
	loss = argc > 5 ? (uint32_t)atoi(argv[5]) : 0;
	rx.ask.speed = 10;
	strcpy(rx.ask.name, argv[2]);
	rx.result = (uint8_t)stick_mount();
	while (rx.result == SFILE_OK && !(rx.known && rx.got == rx.size) && asks < 5000) {
		rx.ask.number++;
		rx.ask.from = rx.got;
		const uint32_t n = sfile_request(q, &rx.ask);
		bool whole = false;
		asks++;
		if (!n) return 2;
		if (asks % 7 == 3) for (uint32_t i = 0; i < n / 2; i++) if (sfile_heard(&h, i ? SFILE_MORE : SFILE_BEGIN, q[i], &a)) return 3;   /* cut off */
		for (uint32_t i = 0; i < n; i++) whole = sfile_heard(&h, i ? SFILE_MORE : SFILE_BEGIN, q[i], &a);
		if (!whole || strcmp(a.name, argv[2]) || a.from != rx.got || a.number != rx.ask.number || a.speed != 10) { printf("stick: the request isn't heard\n"); return 1; }
		again = false;
		stick_serve(&a, room, push);
	}
	const uint32_t crc = argc > 4 ? (uint32_t)strtoul(argv[4], NULL, 16) : 0;
	const bool ok = rx.result == (uint8_t)atoi(argv[3]) && (rx.result != SFILE_OK || (rx.got == rx.size && rx.crc == crc && sload_crc(0, file, rx.size) == crc));
	printf("stick: %s: result %d, %u bytes, asked %u times, %u packets broken, %u gaps%s\n", argv[2], rx.result, (unsigned)rx.got, (unsigned)asks, (unsigned)rx.bad, (unsigned)rx.gaps, ok ? "" : " WRONG");
	return !ok;
}
