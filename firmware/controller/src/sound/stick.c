/* See stick.h */
#include "stick.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/dma.h"
#include "hardware/uart.h"
#include "mode.h"
#include "pico/stdlib.h"
#include "sfile.h"
#include "sid_bus.h"
#include "sound.h"
#include "told.h"

#define WAIT_US 50000u          /* the stick isn't read yet: asked again so soon */
#define NONE_US 2500000u        /* there is none */
#define SLOW_US 12000000u       /* there is one, and it starts: 2.1 s, on other days over 3.5 */
#define STILL_US 300000u        /* nothing came: once more */
#define DEAF_US 1200000u        /* never anything: a SIDKick without this firmware */
#define WRITE_US 1000000u       /* the same when it writes: a new file, with its folder */
#define PART_US 200000u         /* the same when it is filled: twice does no harm */
#define GIVE_UP_US 5000000u     /* in the middle of a file */
#define RING_BITS 14            /* at most; a loop that takes 40 ms is no gap with any of them (stick_memory) */
static uint8_t own[STICK_MEM] MODE_VAR(spc);    /* the DMA's ring, wherever it fits, and rx */

static enum stick_state state;
#define ASK_BYTES (SFILE_REQUEST - SFILE_BYTES) /* a request that writes nothing */
static uint8_t *ring, *dest;
static struct side { struct sfile_rx rx; uint8_t q[SFILE_REQUEST], spare[STICK_SPARE]; } *side;  /* only its own memory has all of it */
#define SIDE_LEAST ((uint32_t)offsetof(struct side, q) + ASK_BYTES)
static struct sfile_rx *rx;
static uint8_t bits = RING_BITS;        /* the ring's */
static bool lent;                       /* it isn't its own */
static uint32_t q_n, q_at, q_due;       /* the request on its way to the bus: its bytes, queued so far; the last one's time */
#define Q_MOST 1200u                    /* a frame: the bus' queue takes 2048 */
static int channel = -1;
static uint32_t wr, asks, began, asked, moved, had, first, last, room, size, got;      /* us: the start, the last request, the last news; its bytes then; the first answer, the end */
#define FASTEST 30
static uint8_t speed = FASTEST; /* in 100,000 baud */
static uint8_t number;          /* of the last request, also of the file before */
static bool has_not, no_stick;
static const char *error = "";
static bool singing, sang, new_told;      /* a song: it said something; just now */
static struct told *telling;
static uint32_t told_us;
static uint32_t looked, longest;        /* us: the last look at the ring; the longest time without one */
static uint32_t ris;                     /* the UART's errors since the request */

_Static_assert(STICK_MEM >= (1 << RING_BITS) + 2 * (sizeof(struct side) + 8), "room for the ring and what belongs to it");
_Static_assert(STICK_LEAST >= 2 * 2048 + SIDE_LEAST + 16, "room for the smallest ring");

/* The DMA away, the wire as it was */
void stick_stop(void)
{
	if (channel >= 0) {
		dma_channel_abort((uint)channel);
		dma_channel_unclaim((uint)channel);
		channel = -1;
		uart_init(uart0, SBACK_BAUD);   /* as sid_bus.c has it */
	}
	state = STICK_IDLE;
	singing = false;
}
static void fail(const char *why)
{
	stick_stop();
	error = why;
	state = STICK_FAILED;
}

/* What belongs to the ring goes before it or behind it: on one side there is room */
static bool place(uint8_t *mem, uint32_t n, uint8_t b, uint32_t beside)
{
	const uintptr_t size = (uintptr_t)1 << b, from = ((uintptr_t)mem + 7) & ~(uintptr_t)7, to = (uintptr_t)mem + n;

	for (uintptr_t r = (from + size - 1) & ~(size - 1); r + size <= to; r += size) {
		if (from + beside > r && r + size + beside > to) continue;
		ring = (uint8_t *)r;
		side = (struct side *)(from + beside <= r ? from : r + size);
		rx = &side->rx;
		bits = b;
		return true;
	}
	return false;
}
static void places(void) { if (!lent) place(own, sizeof own, RING_BITS, sizeof(struct side)); }
bool stick_memory(uint8_t *at, uint32_t n)
{
	static const uint8_t baud[] = {FASTEST, 20, 10, 5};     /* 55 ms, then 41 */

	lent = false;
	speed = FASTEST;
	if (!at) return true;
	for (int k = 0; k < 4; k++) {
		if (!place(at, n, (uint8_t)(RING_BITS - k), SIDE_LEAST)) continue;
		speed = baud[k];
		return lent = true;
	}
	return false;
}
void stick_memory_whole(uint8_t *at)
{
	speed = FASTEST;
	lent = place(at, STICK_MEM, RING_BITS, sizeof(struct side));
}
uint8_t *stick_spare(void) { places(); return side->spare; }

static bool listen(void)
{
	channel = dma_claim_unused_channel(false);
	if (channel < 0) return false;
	places();
	memset(rx, 0, sizeof *rx);
	rx->ring = ring;
	rx->mask = (1u << bits) - 1;
	uart_init(uart0, speed * 100000u);
	dma_channel_config c = dma_channel_get_default_config((uint)channel);
	channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
	channel_config_set_read_increment(&c, false);
	channel_config_set_write_increment(&c, true);
	channel_config_set_ring(&c, true, bits);
	channel_config_set_dreq(&c, uart_get_dreq(uart0, false));
	dma_channel_configure((uint)channel, &c, ring, &uart_get_hw(uart0)->dr, dma_encode_endless_transfer_count(), true);
	return true;
}

static void queue(void)
{
	const uint32_t now = time_us_32();

	if ((int32_t)(now - q_due) > 0) q_due = now;
	for (uint32_t k = 0; q_at < q_n && k < Q_MOST; k++, q_at++) {
		if (!sid_bus_queue(q_due, SID_BUS_CMD | (q_at ? SFILE_MORE : SFILE_BEGIN), side->q[q_at])) break;
		if (q_n > Q_MOST) q_due += 8;   /* (not 5 ms of them in one go) */
	}
	if (q_at == q_n) asked = now;
}

static void ask(void)
{
	uint8_t reg, val;
	uint32_t due = time_us_32(), before;

	rx->ask.number = ++number;
	if (!rx->ask.write && !rx->ask.song) rx->ask.from = rx->got;
	rx->result = SFILE_OK;
	/* behind what is queued: the end of a song */
	if (sid_bus_queued()) {
		sid_bus_look(sid_bus_queued() - 1, &before, &reg, &val);
		if ((int32_t)(before - due) > 0 && before - due < 100000) due = before;
	}
	sid_bus_queue(due, SID_BUS_CMD | 0x1B, 0);      /* to the SNES' sound chip (slink.h): what follows belongs nowhere in its RAM */
	q_n = sfile_request(side->q, &rx->ask);
	q_at = 0;
	q_due = due;
	queue();
	asks++;
}

static void begin(const char *name, uint8_t *to, uint32_t max, struct sfile_ask a)
{
	stick_stop();
	has_not = no_stick = false;
	size = got = wr = asks = first = had = 0;
	dest = to;
	room = max;
	if (!*name || strlen(name) > SFILE_NAME) { fail("too long a name"); return; }
	if (!listen()) { fail("no DMA for the stick"); return; }
	rx->ask = a;
	rx->ask.speed = speed;
	strcpy(rx->ask.name, name);
	began = moved = looked = time_us_32();
	longest = ris = 0;
	state = STICK_BUSY;
	ask();
}

void stick_get(const char *name, uint8_t *to, uint32_t max) { begin(name, to, max, (struct sfile_ask){0}); }
void stick_put(const char *name, uint32_t at, const uint8_t *data, uint32_t n, uint32_t made)
{
	if (!n || n > SFILE_BYTES) { fail("too much at once"); return; }
	begin(name, NULL, 0, (struct sfile_ask){.write = true, .from = at, .data = data, .n = n, .size = made});
}

void stick_fill(uint8_t what, const char *name, uint32_t at, const uint8_t *data, uint32_t n, uint32_t all)
{
	if (!n || n > SFILE_BYTES) { fail("too much at once"); return; }
	begin(name, NULL, 0, (struct sfile_ask){.write = true, .fill = what, .from = at, .data = data, .n = n, .size = all});
}

static void take(uint32_t at, const uint8_t *d, uint32_t n) { if (dest && at + n <= room) memcpy(dest + at, d, n); }

enum stick_state stick_poll(void)
{
	static const char *const why[] = { [SFILE_WAIT] = "no USB stick", [SFILE_NO_DISK] = "the stick doesn't answer", [SFILE_NO_FAT] = "no FAT on the stick (FAT32, MBR)",
		[SFILE_NO_FILE] = "not on the stick", [SFILE_BROKEN] = "the stick stopped while reading", [SFILE_NOT_WRITTEN] = "the stick doesn't take it (full, or locked?)" };

	if (state != STICK_BUSY) return state;
	const uint32_t at = (uint32_t)(dma_channel_hw_addr((uint)channel)->write_addr - (uintptr_t)ring);

	wr += (at - wr) & rx->mask;
	const bool again = sfile_take(rx, wr, take);
	const uint32_t now = time_us_32();
	if (now - looked > longest) longest = now - looked;
	looked = now;
	ris |= uart_get_hw(uart0)->ris;
	got = rx->got;
	if (rx->known && !first) {
		first = moved = now;
		size = rx->size;
		if (dest && size > room) { fail("too large a file"); return state; }
	}
	if (got != had) { had = got; moved = now; }
	if (rx->known && (rx->ask.write || got >= size)) {
		last = now;
		stick_stop();
		return state = STICK_DONE;
	}
	if (rx->result > SFILE_WAIT && rx->result != SFILE_STARTS && rx->result <= SFILE_NOT_WRITTEN) {
		has_not = rx->result == SFILE_NO_FILE;
		no_stick = rx->result <= SFILE_NO_FAT;
		fail(why[rx->result]);
		return state;
	}
	if (q_at < q_n) {
		queue();
		if (now - began > GIVE_UP_US) fail("the SID's bus is busy");
		return state;
	}
	const bool waits = rx->result == SFILE_WAIT || rx->result == SFILE_STARTS;
	static bool heard, starts;
	if (asks == 1) heard = starts = false;
	heard |= waits;
	starts |= rx->result == SFILE_STARTS;
	const bool write = rx->ask.write;
	if (rx->known ? now - moved > GIVE_UP_US : now - began > (starts ? SLOW_US : write ? GIVE_UP_US : heard ? NONE_US : DEAF_US)) {
		no_stick = !rx->known && !write;
		fail(rx->known || write ? "the stick stopped" : starts ? "the stick doesn't start" : heard ? why[SFILE_WAIT] : "the SIDKick knows no stick (make update in firmware/sidkick)");
		return state;
	}
	if (again || (now - asked > (waits ? WAIT_US : write ? rx->ask.fill ? PART_US : WRITE_US : STILL_US) && (!rx->known || now - moved > STILL_US))) ask();
	return state;
}

/* ---- A song */
static void song_told(const uint8_t *d, uint32_t n) { if (told_read(telling, d, n)) new_told = true; }

enum stick_state stick_song(const char *name, uint8_t which, uint8_t volume, uint8_t how, struct told *t, bool *news)
{
	const uint32_t sounds = sfile_sounds(which, volume, how), now = time_us_32();

	*news = new_told = false;
	telling = t;
	if (!singing) {
		if (speed > 10) speed = 10;     /* 43 KB/s at most: the ring is never full */
		begin(name, NULL, 0, (struct sfile_ask){.song = true, .from = sounds});
		if (state != STICK_BUSY) return state;
		rx->song = song_told;
		singing = true;
		sang = false;
		told_us = now;
		return state;
	}
	const uint32_t at = (uint32_t)(dma_channel_hw_addr((uint)channel)->write_addr - (uintptr_t)ring);
	wr += (at - wr) & rx->mask;
	if (q_at == q_n && (rx->ask.from != sounds || strcmp(rx->ask.name, name))) {    /* first: what is here already is about the song before */
		rx->ask.from = sounds;
		snprintf(rx->ask.name, sizeof rx->ask.name, "%s", name);
		ask();
		told_us = now;
	}
	sfile_take(rx, wr, NULL);
	if (new_told && rx->ask.from != sounds) new_told = false;
	if (new_told) { sang = true; told_us = now; }
	*news = new_told;
	if (q_at < q_n) { queue(); return state; }
	if (now - told_us > (sang ? GIVE_UP_US : DEAF_US)) fail(sang ? "the SIDKick says nothing any more" : "the SIDKick plays no songs (make update in firmware/sidkick)");
	else if (now - asked > STILL_US && now - told_us > STILL_US) ask();
	return state;
}

uint32_t stick_got(void) { return got; }
uint32_t stick_size(void) { return size; }
const char *stick_error(void) { return error; }
bool stick_has_not(void) { return has_not; }
bool stick_none(void) { return no_stick; }

/* ---- @stick */
#define START_US 4000000u       /* so long the SIDKick may start */
#define KEEP_US 4000000u

static enum { OFF, STARTS, RUNS, KEEPS } phase;
static uint32_t told;           /* us: the command, or the last file's end */
static char file[SFILE_NAME + 1];

bool stick_command_busy(void) { return phase != OFF; }

void stick_command_leave(void)
{
	if (phase == OFF) return;
	stick_stop();
	stick_memory(NULL, 0);
	sid_bus_snes(false);
	sound_resume();
	phase = OFF;
}

bool stick_command(const char *args, uint8_t *ram, uint32_t n)
{
	char *end;
	const unsigned long baud = strtoul(args, &end, 10);
	const bool given = end != args && *end == ' ';
	const uint8_t s = (uint8_t)(given && baud <= SFILE_FASTEST * 100000ul ? baud / 100000 : given ? 0 : FASTEST);

	if (!sid_bus_wired()) { printf("stick: not with this build: a SIDKick in the SID board's socket (SID=SIDKICK) and its wire back\n"); return false; }
	if (given) args = end + 1;
	if (!s || !*args || strlen(args) > SFILE_NAME) { printf("? @stick [BAUD] NAME, 100000 to %d, %d unless said\n", SFILE_FASTEST * 100000, FASTEST * 100000); return false; }
	speed = s;
	strcpy(file, args);
	stick_stop();
	lent = place(ram, n, RING_BITS + 1, sizeof(struct side));       /* larger than else, for the faster ones: 32 KB, the most the DMA goes round in */
	if (phase == OFF) {
		sound_pause();
		sid_bus_snes(true);
	}
	phase = STARTS;
	told = time_us_32();
	return true;
}

void stick_command_poll(void)
{
	const uint32_t now = time_us_32();

	if (phase == STARTS) {
		if (sid_bus_up()) {
			stick_get(file, NULL, 0);
			phase = RUNS;
		} else if (now - told > START_US) {
			printf("stick: failed, the SIDKick doesn't start\n");
			stick_command_leave();
		}
	} else if (phase == RUNS) {
		const enum stick_state s = stick_poll();
		if (s == STICK_BUSY) return;
		if (s == STICK_FAILED) printf("stick: failed, %s\n", error);
		else {
			const uint32_t us = last - first;
			printf("stick: %s, %lu bytes, crc32 %08lx, %lu KB/s at %u baud: begins after %lu ms, %lu ms on its way; asked %lu times, %lu packets broken, %lu gaps\n", file,
			       (unsigned long)size, (unsigned long)rx->crc, (unsigned long)((uint64_t)size * 1000 / (us ? us : 1)), speed * 100000u, (unsigned long)((first - told) / 1000),
			       (unsigned long)(us / 1000), (unsigned long)asks, (unsigned long)rx->bad, (unsigned long)rx->gaps);
		}
		printf("stick: the ring of %u KB was looked at after %lu ms at the latest; the UART: %s%s\n", 1u << (bits - 10), (unsigned long)(longest / 1000),
		       ris & (UART_UARTRIS_FERIS_BITS | UART_UARTRIS_BERIS_BITS) ? "wrong stop bits " : "", ris & UART_UARTRIS_OERIS_BITS ? "overrun" : ris & (UART_UARTRIS_FERIS_BITS | UART_UARTRIS_BERIS_BITS) ? "" : "fine");
		stick_stop();
		speed = FASTEST;
		told = now;
		phase = KEEPS;
	} else if (phase == KEEPS && now - told > KEEP_US) stick_command_leave();
}
