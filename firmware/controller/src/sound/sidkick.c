/* See sidkick.h */
#include "sidkick.h"

#include <stdio.h>
#include <string.h>

#include "fetch.h"
#include "pico/stdlib.h"
#include "sid_bus.h"
#include "sidkick_server.h"
#include "slink.h"
#include "sload.h"

#define BUS_US 3000000u         /* so long the SIDKick may still be starting */
#define WORD_US 100000u         /* the loader listens for 60 ms, after a few to start */
#define UP_US 500000u           /* the updater is up by then, counted from the word's beginning */
#define GAP_US 50000u           /* between two bytes from the Mac */
#define ASKED_US 400000u        /* an answer that is read, not worked for: waited for at once, the UART keeps only 32 bytes */
#define IDLE_US 8000000u        /* without a packet: before the updater itself gives up (SLOAD_IDLE_US) */
#define GREEN_US 1000000u       /* after SLOAD_LEAVE its LED is green for 0.7 s, and then it starts */
#define SHOWN_US 4000000u
#define WHY_US 12000000u

static struct sidkick_view v;
static bool taken;              /* the bus is ours */
static uint8_t tries;
static uint32_t since, last;    /* the phase's beginning; the last packet */
static bool waiting, quiet;     /* for an answer; it is for us, not for the Mac */
static uint8_t command, number;
static uint32_t asked;
static uint8_t in[5 + 1 + 256 + 4];     /* an answer: 64 sums or 256 bytes at most */
static uint32_t n, n_told;      /* of it; what it tells behind its result */
static struct sload_info info;
static struct { uint8_t head[12]; uint32_t nhead; const uint8_t *data; uint32_t n; int tries; bool on; } own;    /* sidkick_ask's */
#define TRIES 10

const struct sidkick_view *sidkick_look(void) { return &v; }
bool sidkick_busy(void) { return v.phase == SIDKICK_CALLS || v.phase == SIDKICK_WRITES || (v.self && v.phase == SIDKICK_READY); }
bool sidkick_over(void)
{
	return (v.phase == SIDKICK_DONE && !taken && time_us_32() - since > SHOWN_US) || (v.phase == SIDKICK_FAILED && time_us_32() - since > WHY_US);
}

static void phase(enum sidkick_phase p) { v.phase = p; since = time_us_32(); }
static void give(void)
{
	if (taken) sid_bus_give();
	if (v.self && v.phase != SIDKICK_OFF) fetch_stop();
	taken = waiting = own.on = false;
}
static void fail(const char *why)
{
	snprintf(v.text, sizeof v.text, "%s", why);
	printf("sidkick: failed, %s\n", v.text);
	give();
	phase(SIDKICK_FAILED);
}

static bool enter(bool self)
{
	if (!sid_bus_wired()) {
		printf("sidkick: failed, not with this build: a SIDKick in the SID board's socket (SID=SIDKICK) and its wire back\n");
		return false;
	}
	give();
	v = (struct sidkick_view){ 0 };
	v.self = self;
	tries = 3;
	phase(self ? SIDKICK_FETCHES : SIDKICK_CALLS);
	return true;
}
bool sidkick_enter(void) { return enter(false); }
bool sidkick_enter_self(void) { return enter(true); }
void sidkick_calls(void) { phase(SIDKICK_CALLS); }
void sidkick_leave(void)
{
	give();
	v.phase = SIDKICK_OFF;
}

static void answered(void)
{
	const bool ok = in[5] == SLOAD_OK;

	waiting = false;
	if (v.phase == SIDKICK_CALLS) {
		if (ok && command == SLOAD_INFO && n == 6 + sizeof info + 4) { memcpy(&info, in + 6, sizeof info); v.whole = info.whole; }
		return;
	}
	if (ok && command == SLOAD_OPEN && v.phase == SIDKICK_READY) phase(SIDKICK_WRITES);
	if (ok && command == SLOAD_WRITE) v.done++;
	if (ok && command == SLOAD_LEAVE) phase(SIDKICK_DONE);
	if (quiet) {
		own.on = false;
		if (!ok) fail(in[5] == SLOAD_BROKEN ? "ITS FLASH IS BROKEN" : "IT REFUSES THAT");
		return;
	}
	printf("sidkick> ");
	for (uint32_t i = 0; i < n; i++) printf("%02x", in[i]);
	printf("\n");
}

/* What has come over the wire */
static void listen(void)
{
	int c;

	while (waiting && (c = sid_bus_heard()) >= 0) {
		if (!n && c != SLOAD_HEAD) continue;
		in[n++] = (uint8_t)c;
		if (n < 5) continue;
		const uint32_t len = in[3] | (uint32_t)in[4] << 8;
		if (!len || 5 + len + 4 > sizeof in) { n = 0; continue; }
		if (n < 5 + len + 4) continue;
		const uint32_t crc = sload_crc(0, in + 1, 4 + len);
		const uint8_t *const s = in + 5 + len;
		n_told = len - 1;
		if (in[1] == command && in[2] == number && crc == (s[0] | (uint32_t)s[1] << 8 | (uint32_t)s[2] << 16 | (uint32_t)s[3] << 24)) answered();
		n = 0;
	}
}
static bool listen_for(uint32_t us)
{
	while (waiting && time_us_32() - asked < us) {
		listen();
		busy_wait_us(20);
	}
	return !waiting;
}
/* A packet is out: its answer is awaited, what came before isn't one */
static void begins(uint8_t c, uint8_t k, bool ours)
{
	while (sid_bus_heard() >= 0) {}
	n = 0;
	command = c;
	number = k;
	quiet = ours;
}
static void sent(void)
{
	waiting = true;
	asked = last = time_us_32();
	if (v.phase != SIDKICK_CALLS && (command == SLOAD_INFO || command == SLOAD_SUMS || command == SLOAD_READ)) listen_for(ASKED_US);
}

/* ---- Without the Mac */
static void says_own(void)
{
	const uint32_t len = own.nhead + own.n;
	uint8_t *const h = own.head;

	h[1]++;
	h[2] = (uint8_t)len;
	h[3] = (uint8_t)(len >> 8);
	const uint32_t c = sload_crc(sload_crc(0, h, 4 + own.nhead), own.data, own.n);
	begins(h[0], h[1], true);
	sid_bus_raw(SLOAD_BEGIN, h[0]);
	for (uint32_t i = 1; i < 4 + own.nhead; i++) sid_bus_raw(SLOAD_MORE, h[i]);
	for (uint32_t i = 0; i < own.n; i++) sid_bus_raw(SLOAD_MORE, own.data[i]);
	for (int i = 0; i < 4; i++) sid_bus_raw(SLOAD_MORE, (uint8_t)(c >> 8 * i));
	sent();
}
void sidkick_ask(uint8_t c, const uint8_t *head, uint32_t nhead, const uint8_t *data, uint32_t many)
{
	own.head[0] = c;
	for (uint32_t i = 0; i < nhead; i++) own.head[4 + i] = head[i];
	own.nhead = nhead;
	own.data = data;
	own.n = many;
	own.tries = 1;
	own.on = true;
	says_own();
}
bool sidkick_told(void)
{
	if (own.on && waiting) listen();
	if (own.on && time_us_32() - asked > SLOAD_WAIT_US) {
		if (++own.tries > TRIES) fail("IT IS SILENT");
		else says_own();
	}
	return !own.on && v.phase != SIDKICK_FAILED;
}
const uint8_t *sidkick_answer(uint32_t *k) { *k = n_told; return in + 6; }
const struct sload_info *sidkick_info(void) { return &info; }
void sidkick_sends(int sectors, const char *what)
{
	v.total = (uint16_t)sectors;
	v.done = 0;
	snprintf(v.text, sizeof v.text, "%s", what);
}
void sidkick_fails(const char *why) { fail(why); }

/* The updater, called as the SNES' sound chip is (sid_bus.c), and asked until it answers */
static bool call(void)
{
	const uint32_t t0 = time_us_32();
	bool too = false;
	uint8_t k = 0;

	sid_bus_raw(0x1F, 0xFF);
	sid_bus_raw(0x1F, 0xFB);
	for (uint32_t i = 0; time_us_32() - t0 < WORD_US; i++) {
		busy_wait_us(500);
		if (!too && time_us_32() - t0 > 5000) {         /* the SNES' chip or the updater itself, should it run already */
			too = true;
			sid_bus_raw(0x1F, 0xFC);
			sid_bus_raw(0x1F, 0xF9);
		}
		sid_bus_raw((uint8_t)(0x19 + i % 4), (uint8_t)SLINK_UPDATER[i % 4]);
	}
	while (time_us_32() - t0 < UP_US) {
		uint8_t p[8] = { SLOAD_INFO, ++k };
		const uint32_t crc = sload_crc(0, p, 4);
		for (int i = 0; i < 4; i++) p[4 + i] = (uint8_t)(crc >> 8 * i);
		begins(p[0], p[1], true);
		sid_bus_raw(SLOAD_BEGIN, p[0]);
		for (int i = 1; i < 8; i++) sid_bus_raw(SLOAD_MORE, p[i]);
		sent();
		if (listen_for(20000)) return true;
	}
	waiting = false;
	return false;
}

/* The one for the clock */
static void says(const uint8_t head[4], uint32_t len)
{
	uint8_t b[2 + sizeof v.text + 4];

	if (len < 2 || len + 4 > sizeof b) return;
	for (uint32_t i = 0; i < len + 4; i++) {
		const int c = getchar_timeout_us(GAP_US);
		if (c < 0) return;
		b[i] = (uint8_t)c;
	}
	const uint8_t *const s = b + len;
	if (sload_crc(sload_crc(0, head, 4), b, len) != (s[0] | (uint32_t)s[1] << 8 | (uint32_t)s[2] << 16 | (uint32_t)s[3] << 24)) return;
	if (v.phase != SIDKICK_READY && v.phase != SIDKICK_WRITES) return;
	const uint32_t total = b[0] | (uint32_t)b[1] << 8;
	char text[sizeof v.text];
	snprintf(text, sizeof text, "%.*s", (int)(len - 2), (const char *)b + 2);
	last = time_us_32();
	if (total == 0xFFFF) { fail(text); return; }
	memcpy(v.text, text, sizeof text);
	v.total = (uint16_t)total;
	v.done = 0;
}

bool sidkick_byte(int c)
{
	uint8_t head[4];
	const bool on = !v.self && (v.phase == SIDKICK_READY || v.phase == SIDKICK_WRITES);

	if (c != SLOAD_BEGIN) return false;
	for (int i = 0; i < 4; i++) {
		if ((c = getchar_timeout_us(GAP_US)) < 0) return true;
		head[i] = (uint8_t)c;
	}
	const uint32_t len = head[2] | (uint32_t)head[3] << 8;
	if (len > SLOAD_MOST) return true;
	if (on && head[0] == SIDKICK_SAYS) { says(head, len); return true; }
	if (on) {
		begins(head[0], head[1], false);
		sid_bus_raw(SLOAD_BEGIN, head[0]);
		for (int i = 1; i < 4; i++) sid_bus_raw(SLOAD_MORE, head[i]);
	}
	for (uint32_t i = 0; i < len + 4; i++) {
		if ((c = getchar_timeout_us(GAP_US)) < 0) return true;  /* (the updater waits for its rest until the next begins) */
		if (on) sid_bus_raw(SLOAD_MORE, (uint8_t)c);
	}
	if (!on) return true;
	sent();
	return true;
}

void sidkick_poll(void)
{
	const uint32_t now = time_us_32();

	switch (v.phase) {
	case SIDKICK_CALLS:
		if (!taken) {
			taken = sid_bus_take();
			if (!taken && now - since > BUS_US) fail("IT DOESN'T START");
		} else if (call()) {
			printf("sidkick: ready, %s, %s\n", v.whole & 1 ? "the SID is whole" : "no whole SID", v.whole & 2 ? "the SNES is whole" : "no whole SNES");
			phase(SIDKICK_READY);
		} else if (!--tries) {
			fail("NO ANSWER");
		}
		break;
	case SIDKICK_FETCHES: sidkick_server_poll(); break;
	case SIDKICK_READY:
	case SIDKICK_WRITES:
		if (v.self) { sidkick_server_poll(); break; }
		listen();
		if (waiting && now - asked > SLOAD_WAIT_US) {
			waiting = false;
			printf("sidkick> none\n");
		}
		if (!waiting && now - last > IDLE_US) fail(v.phase == SIDKICK_READY ? "NOTHING WAS SENT" : "THE MAC STOPPED");
		break;
	case SIDKICK_DONE:
		if (now - since > GREEN_US) give();
		break;
	default: break;
	}
}
