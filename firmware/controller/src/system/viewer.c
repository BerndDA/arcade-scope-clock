/*
 * The Mac viewer, see viewer.h. Everything goes out from the main loop
 * through stdio (no CR/LF translation), so a packet never lands inside a
 * log line. A frame of 300 shapes is 4.8 KB, 240 KB/s at 50 Hz: the USB
 * transmit buffer is 16 KB for it, its transfers 4 KB (CMakeLists.txt).
 *
 * A packet goes out only when it fits into that buffer whole. Otherwise
 * stdio would wait for the page, give up after 500 ms and cut the packet
 * (the page then reads its rest as text). When the page falls behind, a
 * frame is skipped, and the SID writes wait for the next one.
 *
 * No 0xFF goes out: Chrome opens the port with PARMRK, and then macOS
 * doubles every 0xFF (Chrome should undo it, and doesn't reliably). So
 * packets start with 0xFE, and inside them 0xFD..0xFF are escaped.
 */
#include "viewer.h"

#include <stdio.h>
#include <string.h>

#include "pico/stdio.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "tusb.h"

#define SID_MAX    2048   /* writes per frame (a digi tune: about 300) */
#define VIEW_MAX   1024   /* shapes sent per frame: a frame within its 625 orbits has fewer */
#define SLOW_US    200000 /* a frame that takes longer to send: nobody reads, stop */
#define PAY_MAX    (8 + VIEW_MAX * sizeof(struct scope_orbit) + 1)

static bool on;
static uint8_t pay[PAY_MAX];                /* a packet's payload */
static uint8_t out[512];                    /* the escaped packet on its way out, a piece at a time */
static uint32_t nout;

#define SNES 0x80            /* in reg: a write to the SNES' sound chip */

static struct { uint32_t due; uint8_t reg, val; } sid[SID_MAX];
static int nsid;
static uint32_t sid_clock = 985248;
static bool sid_reset;
static uint8_t shadow[25];   /* the SID's registers as last written: the page's SID starts from them */
static uint32_t shadow_clock = 985248;
static uint32_t skipped, sid_dropped, began;

bool viewer_on(void) { return on; }
uint32_t viewer_began(void) { return began; }

static void set(bool v)
{
	if (!v && !on) return;
	on = v;
	if (v) began++;
	nsid = 0;
	skipped = sid_dropped = 0;
	sid_reset = v;   /* the page's SID: reset, then the registers as they are (a theme may be playing) */
	if (v) {
		uint32_t now = time_us_32();
		for (int r = 0; r < 25; r++) {
			sid[nsid].due = now;
			sid[nsid].reg = (uint8_t)r;
			sid[nsid++].val = shadow[r];
		}
		sid_clock = shadow_clock;
	}
	printf("viewer %s\n", on ? "on: packets follow" : "off");
}

bool viewer_key(int c)
{
	if (c == 0x02) set(true);
	else if (c == 0x03) set(false);
	else return false;
	return true;
}

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v); put16(p + 2, v >> 16); }

static void flush_out(void)
{
	if (nout) stdio_put_string((const char *)out, (int)nout, false, false);
	nout = 0;
}

static void raw(uint8_t b)
{
	if (nout == sizeof out) flush_out();
	out[nout++] = b;
}

/* One byte of the packet's body: 0xFD..0xFF as 0xFD and 0..2 */
static void esc(uint8_t b)
{
	if (b >= 0xFD) {
		raw(0xFD);
		raw((uint8_t)(b - 0xFD));
	} else {
		raw(b);
	}
}

static uint32_t esc_len(uint8_t b) { return b >= 0xFD ? 2 : 1; }

/* Send the payload in pay[0..len) as a packet, if it fits into the USB
 * transmit buffer whole (one bigger than the whole buffer waits for it to be
 * empty); false if not */
static bool send(char type, uint32_t len)
{
	uint8_t sum = 0, lo = (uint8_t)len, hi = (uint8_t)(len >> 8);
	uint32_t n = 3 + esc_len(lo) + esc_len(hi), room = tud_cdc_write_available();

	for (uint32_t i = 0; i < len; i++) {   /* its size first */
		sum += pay[i];
		n += esc_len(pay[i]);
	}
	n += esc_len(sum);
	if (room < n && room < CFG_TUD_CDC_TX_BUFSIZE) return false;

	raw(0xFE);
	raw('V');
	raw((uint8_t)type);
	esc(lo);
	esc(hi);
	for (uint32_t i = 0; i < len; i++) esc(pay[i]);
	esc(sum);
	flush_out();
	return true;
}

/* The writes collected, each kind in packets of its own, in their order; what doesn't fit waits for the next frame */
static void send_writes(uint32_t t0)
{
	int from = 0;

	while (from < nsid) {
		const bool snes = sid[from].reg & SNES;
		int to = from;
		uint8_t *p = pay;

		while (to < nsid && !(sid[to].reg & SNES) == !snes) to++;
		put32(p, t0);
		p += 4;
		if (!snes) {
			put32(p, sid_clock);
			p += 4;
		}
		put16(p, (uint32_t)(to - from));
		p += 2;
		for (int i = from; i < to; i++) {
			if (snes) {
				int32_t after = (int32_t)(sid[i].due - t0) / 4;
				if (after > 32767) after = 32767;
				if (after < -32768) after = -32768;
				put16(p, (uint32_t)after);
				p += 2;
			} else {
				put32(p, sid[i].due);
				p += 4;
			}
			*p++ = sid[i].reg & (uint8_t)~SNES;
			*p++ = sid[i].val;
		}
		if (!send(snes ? 'N' : 'S', (uint32_t)(p - pay))) break;
		from = to;
	}
	if (from) memmove(sid, sid + from, (size_t)(nsid - from) * sizeof sid[0]);
	nsid -= from;
}

void viewer_frame(const struct scope_dl *dl, uint8_t flags)
{
	if (!on) return;
	if (!stdio_usb_connected()) {   /* the page closed the port */
		on = false;
		return;
	}
	uint32_t t0 = time_us_32();

	stdio_flush();
	if (sid_reset) {
		if (!send('R', 0)) { skipped++; return; }
		sid_reset = false;
	}
	send_writes(t0);
	if (!dl) return;
	int n = dl->n < VIEW_MAX ? dl->n : VIEW_MAX;
	put32(pay, t0);
	put16(pay + 4, (uint32_t)n);
	put16(pay + 6, (uint32_t)scope_dl_orbits(dl));
	memcpy(pay + 8, dl->items, (size_t)n * sizeof dl->items[0]);   /* little-endian, as the page reads it */
	uint32_t len = 8 + (uint32_t)n * sizeof dl->items[0];
	pay[len++] = flags;
	if (!send('F', len)) skipped++;

	if (time_us_32() - t0 > SLOW_US) {
		on = false;
		printf("viewer off: nobody reads the packets\n");
	}
}

static void collect(uint32_t due_us, uint8_t reg, uint8_t val)
{
	if (nsid < SID_MAX) {
		sid[nsid].due = due_us;
		sid[nsid].reg = reg;
		sid[nsid++].val = val;
	} else {
		sid_dropped++;
	}
}

void viewer_sid(uint32_t due_us, uint8_t reg, uint8_t val, uint32_t clock_hz)
{
	if (reg < 25) shadow[reg] = val;
	shadow_clock = clock_hz;
	if (!on) return;
	sid_clock = clock_hz;
	collect(due_us, reg & 0x1F, val);
}

void viewer_snes(uint32_t due_us, uint8_t adr, uint8_t val)
{
	if (on) collect(due_us, SNES | adr, val);
}

void viewer_sid_reset(void)
{
	memset(shadow, 0, sizeof shadow);
	if (!on) return;
	nsid = 0;
	sid_reset = true;
}

void viewer_stats(uint32_t *frames_skipped, uint32_t *sid_lost)
{
	*frames_skipped = skipped;
	*sid_lost = sid_dropped;
}
