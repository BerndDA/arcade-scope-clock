/* src/stick/read.c and ../common/snes/sfile.c, both ends, on the Mac; the stick is an image:
 *   stick IMAGE NAME RESULT [CRC32 LOSS]   LOSS: of so many bytes on the wire one is lost or wrong, 0: none */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio.h"
#include "read.h"

static FILE *img;
DSTATUS disk_status(BYTE d) { return d ? STA_NOINIT : STA_PROTECT; }
DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
DRESULT disk_read(BYTE d, BYTE *to, LBA_t at, UINT n) { (void)d; return !fseek(img, (long)at * 512, SEEK_SET) && fread(to, 512, n, img) == n ? RES_OK : RES_ERROR; }
DRESULT disk_write(BYTE d, const BYTE *from, LBA_t at, UINT n) { (void)d; (void)from; (void)at; (void)n; printf("stick: it writes\n"); exit(1); }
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

int main(int argc, char **argv)
{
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
