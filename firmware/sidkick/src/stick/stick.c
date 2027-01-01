/* stick.h */
#include "stick.h"

#include "hardware/dma.h"
#include "hardware/sync.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include <string.h>

#include "tusb.h"
#include "host/hcd.h"
#include "ff.h"
#include "diskio.h"

#include "back.h"
#include "read.h"
#include "tracker.h"

enum { BLUE = 0x000028, VIOLET = 0x200028, YELLOW = 0x281800, GREEN = 0x002800, RED = 0x280000 };

enum state { WAITS, PLUGGED, READY, SENDS, FAILED = 10 };        /* FAILED + sfile_result */
static uint32_t state;
static void (*beside)(void);
static void (*samples)(uint32_t rate, bool dark);
static void (*loud)(uint8_t volume);

static uint8_t asked_data[SFILE_BYTES];
static struct sfile_ask asked;          /* core 1 writes it, and counts before and after: odd, it is being written */
static volatile uint32_t asks;
static uint32_t taken;                  /* the request that is answered */
static uint32_t asked_us, wire_us;      /* the last request; the last packet */
#define PIECES 8u
static struct piece pieces[PIECES];
/* A tracker's song (SFILE_SONG). tells: it was the last request, so the wire is its */
static struct { bool tells, is, todo, dark; uint8_t which, number, speed, state, result; uint32_t told_us; char name[SFILE_NAME + 1]; } song;
static uint8_t load_busy, load_late;
void stick_load(uint8_t busy, uint8_t late) { load_busy = busy; load_late = late; }
static uint32_t shown;                  /* requests for the LED */
static uint32_t head, tail;             /* read from the stick, sent; counting on */

static volatile uint8_t device, stick;  /* their addresses, 0: none */
static volatile bool busy, good;

void tuh_mount_cb(uint8_t a) { device = a; }
void tuh_umount_cb(uint8_t a) { if (a == device) device = 0; }
void tuh_msc_mount_cb(uint8_t a) { stick = a; }
void tuh_msc_umount_cb(uint8_t a) { if (a == stick) stick = 0; }

static bool done(uint8_t a, tuh_msc_complete_data_t const *d)
{
	(void)a;
	good = d->csw->status == MSC_CSW_STATUS_PASSED;
	busy = false;
	return true;
}

/* ---- The wire: the DMA sends a packet while the next ones are read */
static int channel;
static uint8_t out[SFILE_MOST + 4 + SFILE_ROUND];

/* What there is to say about the song, each 20 ms. 0: nothing now */
static uint32_t song_packet(void)
{
	const uint32_t now = time_us_32();
	uint32_t n = 0;

	if (!song.tells || asks != taken || now - song.told_us < TOLD_EVERY_US) return 0;
	if (song.state == TOLD_PLAYS) {
		n = tracker_tells(out + 5);
		if (!n && now - song.told_us < 4 * TOLD_EVERY_US) return 0;     /* core 1 makes it just now */
	}
	if (!n) {
		static struct told t;           /* (1 KB, half the stack) */
		t.state = song.state == TOLD_PLAYS ? TOLD_LOADS : song.state;
		t.result = song.result;
		n = told_pack(out + 5, &t);
	}
	told_load(out + 5, load_busy, load_late);
	song.told_us = now;
	return sfile_pack(out, SFILE_SONG, song.number, n);
}

static void send(void)
{
	static uint32_t sent;           /* of the piece */

	if (dma_channel_is_busy((uint)channel)) {
		if (time_us_32() - wire_us < 100000) return;
		dma_channel_abort((uint)channel);       /* the clock is gone: a packet takes 10 ms at most */
	}
	if (tail == head) {
		if (!song.tells || !back_at(song.speed * 100000u)) return;
		const uint32_t n = song_packet();
		if (!n) return;
		wire_us = time_us_32();
		dma_channel_transfer_from_buffer_now((uint)channel, out, n);
		return;
	}
	const struct piece *const p = &pieces[tail % PIECES];
	if (!back_at(p->speed * 100000u)) return;
	const uint32_t n = asks == taken && p->number == asked.number ? stick_packet(p, &sent, out) : 0;     /* asked anew: nobody waits for these any more */
	if (!n) { sent = 0; tail++; return; }
	wire_us = time_us_32();
	dma_channel_transfer_from_buffer_now((uint)channel, out, n);
}

static void waits(void)
{
	tuh_task();
	send();
	beside();
}

/* ---- FatFs' disk */
DSTATUS disk_status(BYTE d) { return d || !stick ? STA_NOINIT | STA_NODISK : 0; }
DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
static void begins(void) { busy = true; good = false; }
static DRESULT ends(bool sent, uint8_t a)
{
	const uint32_t from = time_us_32();

	if (!sent) { busy = false; return RES_ERROR; }
	while (busy && stick == a && time_us_32() - from < 3000000) waits();
	return !busy && good ? RES_OK : RES_ERROR;
}
DRESULT disk_read(BYTE d, BYTE *to, LBA_t at, UINT n)
{
	const uint8_t a = stick;

	if (d || !a) return RES_NOTRDY;
	if (tuh_msc_get_block_size(a, 0) != 512) return RES_ERROR;
	begins();
	return ends(tuh_msc_read10(a, 0, to, at, (uint16_t)n, done, 0), a);
}
DRESULT disk_write(BYTE d, const BYTE *from, LBA_t at, UINT n)
{
	const uint8_t a = stick;

	if (d || !a) return RES_NOTRDY;
	begins();
	return ends(tuh_msc_write10(a, 0, from, at, (uint16_t)n, done, 0), a);
}
/* What the stick still has in its memory to its flash. Many don't know that command: then they write at once */
DRESULT disk_ioctl(BYTE d, BYTE cmd, void *p)
{
	const uint8_t a = stick;
	msc_cbw_t c = { .signature = MSC_CBW_SIGNATURE, .tag = 0x53594E43, .lun = 0, .cmd_len = 10, .command = { 0x35 } };

	(void)p;
	if (d || !a) return RES_NOTRDY;
	if (cmd != CTRL_SYNC) return RES_PARERR;
	begins();
	ends(tuh_msc_scsi_command(a, &c, NULL, done, 0), a);
	return stick == a ? RES_OK : RES_NOTRDY;
}

static struct piece *room(void)
{
	while (head - tail >= PIECES) {
		if (asks != taken || !stick) return NULL;
		waits();
	}
	return asks == taken ? &pieces[head % PIECES] : NULL;
}
static void push(void) { head++; }

/* ---- */
void __not_in_flash_func(stick_hears)(uint8_t adr, uint8_t val)
{
	static struct sfile_heard heard;
	struct sfile_ask a;

	if (!sfile_heard(&heard, adr, val, &a)) return;
	if (a.dac) {
		samples(a.from & 0xFFFF, a.from >> 16 & SFILE_DARK);
		if (a.from & 0xFFFF) song.tells = false;
		return;
	}
	if (!a.speed || a.speed > SFILE_FASTEST) return;
	asks++;
	__dmb();
	asked = a;
	if (a.write) memcpy(asked_data, a.data, a.n);
	__dmb();
	asks++;
}

bool stick_has_wire(void)
{
	return song.tells || (asks && (asks != taken || head != tail || dma_channel_is_busy((uint)channel) || time_us_32() - asked_us < 200000 || time_us_32() - wire_us < 200000));
}

bool stick_colour(uint32_t *rgb)
{
	const uint32_t now = time_us_32(), ms = now / 1000, st = state;
	static uint32_t were;
	static bool on;

	if (were != shown || head != tail || song.todo) on = true;
	else if (now - asked_us > 2000000) on = false;
	were = shown;
	if (!on) return false;
	if (st >= FAILED) {             /* n flashes, 0.25 s on and off, then 1.5 s dark */
		const uint32_t n = st - FAILED, t = ms % (n * 500 + 1500);
		*rgb = t < n * 500 && t % 500 < 250 ? RED : 0;
	} else *rgb = st == WAITS ? BLUE : st == PLUGGED ? VIOLET : st == SENDS || head != tail ? YELLOW : GREEN;
	return true;
}

/* ---- A tracker's song */
void stick_song_ends(void)
{
	song.tells = song.is = song.todo = false;
	tracker_stop();
}
bool stick_dark(void) { return song.is && song.dark; }

/* A request that came, complete (core 1 may write the next one just now: false) */
static bool heard(struct sfile_ask *a, uint32_t k)
{
	if (k & 1) return false;
	__dmb();
	*a = asked;
	__dmb();
	return asks == k;
}

/* The request is a song's. The same one that plays, or comes: only how it sounds */
static bool same_song(const struct sfile_ask *a) { return song.is && song.which == (uint8_t)a->from && !strcmp(song.name, a->name); }
static void song_asked(const struct sfile_ask *a)
{
	const bool same = same_song(a);

	song.number = a->number;
	song.speed = a->speed;
	song.dark = a->from >> 16 & SFILE_DARK;
	tracker_pause(a->from >> 16 & SFILE_PAUSED);
	loud((uint8_t)(a->from >> 8));
	if (!same) {
		samples(0, false);
		tracker_stop();
		song.which = (uint8_t)a->from;
		strcpy(song.name, a->name);
		song.state = TOLD_LOADS;
		song.result = SFILE_OK;
		song.todo = song.is = true;
		shown++;
	}
	song.tells = true;
}

/* While it is read: another request that only changes how it sounds is no reason to stop */
static bool song_goes(void)
{
	struct sfile_ask a;
	const uint32_t k = asks;

	if (!stick || !song.is) return false;
	if (k == taken) return true;
	if (!heard(&a, k)) return true;
	if (!a.song || !same_song(&a)) return false;
	taken = k;
	song_asked(&a);
	return true;
}

static void song_loads(void)
{
	uint32_t size;

	while (!tracker_silent()) {             /* (8 ms) */
		waits();
		if (!song_goes()) return;
	}
	state = SENDS;
	const enum sfile_result r = stick_read(song.name, tracker_room(), TRACKER_ROOM, &size, song_goes);
	state = READY;
	if (!song.is) return;
	if (r == SFILE_BROKEN && (asks != taken || !stick)) {
		if (asks != taken) song.is = song.todo = false;         /* something else is wanted; else once more with the next stick */
		return;
	}
	song.todo = false;
	song.result = r;
	if (r != SFILE_OK) song.state = TOLD_NOT;
	else song.state = tracker_begin(size) ? TOLD_PLAYS : TOLD_NO_SONG;
}

void stick_start(void (*f)(void), void (*s)(uint32_t rate, bool dark), void (*l)(uint8_t volume))
{
	const tusb_rhport_init_t usb = { .role = TUSB_ROLE_HOST, .speed = TUSB_SPEED_FULL };

	beside = f;
	samples = s;
	loud = l;
	channel = dma_claim_unused_channel(true);
	dma_channel_config c = dma_channel_get_default_config((uint)channel);
	channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
	channel_config_set_dreq(&c, uart_get_dreq(uart1, true));
	dma_channel_configure((uint)channel, &c, &uart_get_hw(uart1)->dr, NULL, 0, false);
	tusb_init(0, &usb);
}

void stick_run(void)
{
	static enum sfile_result r = SFILE_WAIT;
	static uint32_t since, next;

	tuh_task();
	send();
	const uint32_t now = time_us_32();
	if (!stick) {
		r = SFILE_WAIT;
		since = next = now;
		state = device || hcd_port_connect_status(0) ? PLUGGED : WAITS;
		/* (PLUGGED until it can be read) */
	} else if (r != SFILE_OK && (int32_t)(now - next) >= 0) {
		r = stick_mount();
		next = time_us_32() + 50000;
		if (r == SFILE_OK) state = READY;
		else if (time_us_32() - since < 5000000) r = SFILE_WAIT;        /* some need a moment after they have said what they are */
		else { state = FAILED + r; next += 1000000; }
	}
	if (song.todo) {
		song.state = r == SFILE_OK || r == SFILE_WAIT ? TOLD_LOADS : TOLD_NOT;
		song.result = r == SFILE_WAIT && state == PLUGGED ? SFILE_STARTS : r;
	}
	const uint32_t k = asks;
	if (k == taken) {
		if (song.todo && r == SFILE_OK) song_loads();
		return;
	}
	if (k & 1) return;
	__dmb();
	static uint8_t data[SFILE_BYTES];       /* ours: the next request may come while it is written */
	struct sfile_ask a = asked;
	if (a.write) memcpy(data, asked_data, sizeof data);
	a.data = data;
	__dmb();
	if (asks != k) return;
	taken = k;
	asked_us = now;
	if (a.song) {
		song_asked(&a);
		return;
	}
	song.tells = false;
	shown++;
	if (r == SFILE_OK) {
		state = SENDS;
		stick_serve(&a, room, push);
		state = READY;
	} else {
		struct piece *const p = room();
		if (p) { stick_says(p, &a, r == SFILE_WAIT && state == PLUGGED ? SFILE_STARTS : r, 0); push(); }
	}
}
