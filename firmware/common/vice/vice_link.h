/*
 * The VICE link: the C64 emulator's SID writes over USB (../../vice, its SID
 * bridge engine: src/sid/sidbridge.c), played at their time.
 *
 * The stream: eight bytes 0xFF, "SIDB", then records of 4 bytes, little
 * endian:
 *   register 0x00-0x18, value, cycles since the last record (16 bits)
 *   command 0x40-0x47 (VL_*), argument (24 bits)
 * Anything else ends the session (that's what the 0xFF are for: they end one
 * whose sender is gone, wherever in a record it stopped); outside a session
 * all bytes but a start are ignored, so keys in `make monitor` do no harm.
 *
 * Time: VICE emulates in bursts (its audio buffer, its display), a few to
 * some tens of ms ahead of real time or behind. So a record isn't played when
 * it comes: the first is due `latency` after its arrival, each later one its
 * cycles after the one before. VICE sends a record every ms; how far ahead
 * they come is measured, and the due times are moved by at most 1 us per
 * record (0.1 %, not audible) to keep half the latency in hand. That also
 * takes up the difference between the two clocks. Only if a record comes too
 * late, or far too early, do they jump.
 *
 * Used by the clock (firmware/controller, src/sound/vice.c) and its stand-in for
 * tests (firmware/vice, make fake). Plain C without the Pico SDK:
 * vice_link_test.c runs it on the host.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define VL_PROTOCOL 1

enum {
	VL_HELLO = 0x40, /* protocol version */
	VL_WAIT,         /* cycles since the last record, nothing written */
	VL_CLOCK,        /* the SID's clock in Hz: pitch and time */
	VL_RATE,         /* cycles per second of real time, when VICE's speed isn't 100 % */
	VL_LATENCY,      /* us */
	VL_MODEL,        /* 0: 6581, 1: 8580 */
	VL_RESET,        /* all registers 0, the time starts again with the next record */
	VL_END           /* silence, the session is over */
};

/* What the firmware does for it. Times are in us, as `now`. */
struct vl_ops {
	void (*write)(uint32_t due, uint8_t reg, uint8_t val);  /* due times never go backwards by more than 1 us */
	void (*reset)(void);                                    /* drop what is queued, all registers 0 */
	void (*model)(bool is8580);                             /* at once; the SID may need 10 ms for it */
	void (*say)(const char *text);                          /* a line for VICE's log */
};

/* The writes wait in memory of the caller's: n of them, a power of two. 8192 are 186 ms of 44.1 kHz
 * digis, 64 KB */
struct vl_write {
	uint32_t due;
	uint8_t reg, val;
};
/* out_clock_hz: the SID's PHI2 here. lead_us: a write is handed out this long before it is due; more
 * than vl_poll() is ever late, less than half the latency */
void vl_init(const struct vl_ops *ops, uint32_t out_clock_hz, uint32_t lead_us, struct vl_write *queue, uint32_t n);
/* How many bytes vl_rx() takes now: less than it could get is fine, USB holds VICE back */
int vl_room(void);
void vl_rx(const uint8_t *buf, int n, uint32_t now);
/* Often (every ms or so): hands out what is due soon; mutes when nothing comes */
void vl_poll(uint32_t now);
/* The port was closed */
void vl_disconnect(void);
bool vl_active(void);

struct vl_stats {
	uint32_t writes;
	uint32_t late;       /* jumps: a record came after its time */
	uint32_t early;      /* jumps: more than 200 ms too soon */
	int32_t margin_min;  /* the least time in hand since the last call (us); INT32_MAX: no record came */
	int32_t margin_max;
};
void vl_get_stats(struct vl_stats *st, bool reset);
