/* See stick.h */
#include "stick.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/dma.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include "sfile.h"
#include "sid_bus.h"

#define BUS_US 3000000u         /* so long the SIDKick may still be starting */
#define WORD_US 100000u         /* the loader listens for 60 ms, after a few to start */
#define ASK_US 500000u          /* nothing came: once more */
#define STILL_US 300000u        /* the same in the middle of a file */
#define WAIT_US 50000u          /* the stick isn't read yet */
#define GIVE_UP_US 8000000u     /* nothing new for so long */
#define KEEP_US 4000000u        /* so long after a file the SIDKick isn't the SID again: the next one begins at once */
#define RING 32768u             /* (the DMA's largest) */

/* In the modes' RAM (link/modes.incl), which is free: the ring, and what belongs to it behind */
extern uint8_t __modes_start[], __modes_end[];
static uint8_t *ring;
static struct sfile_rx *rx;

static enum { OFF, TAKE, CALLS, RUNS, KEEPS } phase;
static bool taken;
static int channel = -1;
static uint32_t wr, asks, began, asked, moved, had, first;      /* us: the command, the last request, the last news; its bytes then; the first answer */
static uint8_t speed;
static char name[SFILE_NAME + 1];

bool stick_busy(void) { return phase != OFF; }

/* The DMA away, the wire as it was */
static void deaf(void)
{
	if (channel < 0) return;
	dma_channel_abort((uint)channel);
	dma_channel_unclaim((uint)channel);
	channel = -1;
	uart_init(uart0, SBACK_BAUD);   /* as sid_bus.c has it */
}
void stick_leave(void)
{
	deaf();
	if (taken) sid_bus_give();
	taken = false;
	phase = OFF;
}
/* The SIDKick stays as it is, for the next file */
static void keep(void)
{
	deaf();
	moved = time_us_32();
	phase = KEEPS;
}
static void fail(const char *why)
{
	printf("stick: failed, %s\n", why);
	stick_leave();
}

static bool listen(void);
static void ask(void);
static void begin(void)
{
	if (!listen()) { fail("no room for what comes"); return; }
	moved = time_us_32();
	ask();
	phase = RUNS;
}

bool stick_enter(const char *args)
{
	char *end;
	const unsigned long baud = strtoul(args, &end, 10);
	const bool given = end != args && *end == ' ';

	const bool there = phase == KEEPS;
	if (!there) stick_leave();
	if (!sid_bus_wired()) { printf("stick: not with this build: a SIDKick in the SID board's socket (SID=SIDKICK) and its wire back\n"); return false; }
	if (given) args = end + 1;
	speed = (uint8_t)(given && baud <= 3000000 ? baud / 100000 : given ? 0 : 30);
	if (!speed || !*args || strlen(args) > SFILE_NAME) { printf("? @stick [BAUD] NAME, 100000 to 3000000, that unless said\n"); return false; }
	strcpy(name, args);
	began = time_us_32();
	phase = TAKE;
	if (there) begin();
	return true;
}

/* As sid_bus.c calls the SNES' sound chip */
static void call(void)
{
	const uint32_t t0 = time_us_32();
	bool too = false;

	sid_bus_raw(0x1F, 0xFF);
	sid_bus_raw(0x1F, 0xFB);
	for (uint32_t i = 0; time_us_32() - t0 < WORD_US; i++) {
		busy_wait_us(500);
		if (!too && time_us_32() - t0 > 5000) {         /* ours, should it run already */
			too = true;
			sid_bus_raw(0x1F, 0xFC);
			sid_bus_raw(0x1F, 0xF9);
		}
		sid_bus_raw((uint8_t)(0x19 + i % 4), (uint8_t)"SNES"[i % 4]);
	}
}

static bool listen(void)
{
	channel = dma_claim_unused_channel(false);
	if (channel < 0) return false;
	ring = (uint8_t *)(((uintptr_t)__modes_start + RING - 1) & ~(uintptr_t)(RING - 1));
	rx = (struct sfile_rx *)(void *)(ring + RING);
	if ((uint8_t *)(rx + 1) > __modes_end) return false;
	*rx = (struct sfile_rx){ .ring = ring, .mask = RING - 1 };
	rx->ask.speed = speed;
	strcpy(rx->ask.name, name);
	wr = asks = first = had = 0;
	uart_init(uart0, speed * 100000u);
	dma_channel_config c = dma_channel_get_default_config((uint)channel);
	channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
	channel_config_set_read_increment(&c, false);
	channel_config_set_write_increment(&c, true);
	channel_config_set_ring(&c, true, 15);
	channel_config_set_dreq(&c, uart_get_dreq(uart0, false));
	dma_channel_configure((uint)channel, &c, ring, &uart_get_hw(uart0)->dr, dma_encode_endless_transfer_count(), true);
	return true;
}

static void ask(void)
{
	uint8_t q[16 + SFILE_NAME];

	rx->ask.number++;
	rx->ask.from = rx->got;
	rx->result = SFILE_OK;
	sid_bus_raw(0x1B, 0);           /* to the SNES' sound chip (slink.h): what follows belongs nowhere in its RAM */
	const uint32_t n = sfile_request(q, &rx->ask);
	for (uint32_t i = 0; i < n; i++) sid_bus_raw(i ? SFILE_MORE : SFILE_BEGIN, q[i]);
	asks++;
	asked = time_us_32();
}

static void runs(void)
{
	static const char *const why[] = { [SFILE_WAIT] = "no stick", [SFILE_NO_DISK] = "the stick doesn't answer", [SFILE_NO_FAT] = "no FAT on the stick (FAT32, MBR)",
		[SFILE_NO_FILE] = "no such file", [SFILE_BROKEN] = "the stick stopped while reading" };
	const uint32_t at = (uint32_t)(dma_channel_hw_addr((uint)channel)->write_addr - (uintptr_t)ring);

	wr += (at - wr) & (RING - 1);
	const bool again = sfile_take(rx, wr, NULL);
	const uint32_t now = time_us_32();
	if (rx->known && !first) { first = now; moved = now; }
	if (rx->got != had) { had = rx->got; moved = now; }
	if (rx->known && rx->got >= rx->size) {
		const uint32_t us = now - first;
		printf("stick: %s, %lu bytes, crc32 %08lx, %lu KB/s at %u baud: begins after %lu ms, %lu ms on its way; asked %lu times, %lu packets broken, %lu gaps\n", name,
		       (unsigned long)rx->size, (unsigned long)rx->crc, (unsigned long)((uint64_t)rx->size * 1000 / (us ? us : 1)), speed * 100000u, (unsigned long)((first - began) / 1000),
		       (unsigned long)(us / 1000), (unsigned long)asks, (unsigned long)rx->bad, (unsigned long)rx->gaps);
		keep();
		return;
	}
	if (rx->result > SFILE_WAIT && rx->result <= SFILE_BROKEN) { fail(why[rx->result]); return; }
	if (now - moved > GIVE_UP_US) { fail(rx->known ? "nothing more came" : rx->result == SFILE_WAIT ? why[SFILE_WAIT] : "the SIDKick doesn't answer (make update in firmware/sidkick?)"); return; }
	const bool still = rx->known ? now - moved > STILL_US && now - asked > STILL_US : now - asked > (rx->result == SFILE_WAIT ? WAIT_US : ASK_US);
	if (again || still) ask();
}

void stick_poll(void)
{
	switch (phase) {
	case TAKE:
		taken = sid_bus_take();
		if (taken) phase = CALLS;
		else if (time_us_32() - began > BUS_US) fail("the SIDKick doesn't start");
		break;
	case CALLS:
		call();
		begin();
		break;
	case RUNS: runs(); break;
	case KEEPS:
		if (time_us_32() - moved > KEEP_US) stick_leave();
		break;
	default: break;
	}
}
