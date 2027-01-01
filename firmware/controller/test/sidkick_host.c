/* For test/sidkick_test.py: the clock's end of an update as it is (sidkick.c, sid_bus.c), on a simulated bus, wire and USB,
 * and a SIDKick: its own firmware's restart, the loader's word, the updater's own code (../sidkick/src/update.c) with the
 * times its flash takes. */
#define SID_KICK
#define SID_BUS_PARALLEL        /* its pins are the easiest to read; the rest is the same */
#define SID_BUS_WIRE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char said[1 << 20];
static int said_n;
static int say(const char *f, ...)
{
	va_list a;
	va_start(a, f);
	const int n = vsnprintf(said + said_n, sizeof said - (size_t)said_n, f, a);
	va_end(a);
	said_n += n;
	return n;
}
#include "../src/sound/sid_bus.c"
#define printf say
int getchar_timeout_us(uint32_t us);
#define listen sidkick_listen
#define last sidkick_last
#include "../src/sound/sidkick.c"
#undef last
#include "../src/sound/sidkick_server.c"
#undef printf
#include "../../sidkick/src/update.h"

uint64_t fake_us = 1000;
static uint32_t cycles, pins, seed = 1;
static void (*alarm_f)(uint);
static uint64_t alarm_at;

/* ---- the SIDKick */
static enum { SIDS, LOADS, STARTS, UPDATER_ON, BOOTS_SID, SNES_ON } is;
static uint64_t from_us, deaf;                    /* deaf: it writes its flash until then */
static uint8_t __attribute__((aligned(4))) flash_[SLOAD_FLASH];
static uint8_t was1f;
static struct update up;
static uint32_t word, lose, lost, heard_sid;
static uint8_t wire[4096];
static uint64_t wire_at[4096];
static uint32_t wire_n, wire_from;
static int cut, ops;
static uint32_t rnd(void) { seed = seed * 1664525 + 1013904223; return seed >> 8; }
static bool dead(void) { return cut && ops >= cut; }
static void f_erase(uint32_t at) { ops++; if (dead()) return; memset(flash_ + at, 0xFF, SLOAD_SECTOR); deaf += 45000; }
static void f_program(uint32_t at, const uint8_t *p) { ops++; if (dead()) return; for (int i = 0; i < 256; i++) flash_[at + (uint32_t)i] &= p[i]; deaf += 400; }
static void f_say(const uint8_t *b, uint32_t k)
{
	if (dead()) return;
	uint64_t t = deaf > fake_us ? deaf : fake_us;
	for (uint32_t i = 0; i < k; i++) if (wire_n < sizeof wire) { wire[wire_n] = b[i]; wire_at[wire_n++] = t += 10; }
}
static const struct update_chip chip_ = { flash_, f_erase, f_program, f_say };
static void restarts(void) { is = LOADS; from_us = fake_us + 3000; word = 0; }
static void kick_time(void)
{
	if (is == LOADS && fake_us > from_us + 60000) { is = flash_[SLOAD_AT_UPDATER] == 0xFF || sload_whole((const struct sload_note *)(const void *)(flash_ + SLOAD_AT_NOTES)) ? BOOTS_SID : STARTS; from_us = fake_us; }
	if (is == BOOTS_SID && fake_us > from_us + 380000) is = SIDS;
	if (is == STARTS && fake_us > from_us + 25000) { is = UPDATER_ON; update_start(&up, &chip_); }
	if (is == UPDATER_ON && up.leave && fake_us > from_us) restarts();
}
static void hears(uint8_t a, uint8_t d)
{
	kick_time();
	const bool again = was1f == 0xFF && a == 0x1F && d == 0xFB;
	if (a == 0x1F) was1f = d;
	switch (is) {
	case SIDS: case SNES_ON: if (again) restarts(); else if (a < 0x19) heard_sid++; break;
	case LOADS: if (fake_us >= from_us && flash_[SLOAD_AT_UPDATER] != 0xFF && slink_said(SLINK_UPDATER, &word, a, d)) { is = STARTS; from_us = fake_us; } break;
	case UPDATER_ON:
		if (fake_us < deaf || up.leave) break;
		if (lose && rnd() % lose == 0) { lost++; break; }
		deaf = fake_us;         /* (f_erase, f_program add to it) */
		const bool was = update_heard(&up, a, d);
		if (was && (up.in[0] == SLOAD_SUMS)) for (uint32_t i = wire_from; i < wire_n; i++) wire_at[i] += 60000;  /* (64 sectors' sums) */
		if (up.leave) from_us = fake_us + (up.leave == LEAVE && up.light == PULSE_DONE ? 700000 : 0);
		break;
	default: break;
	}
}

/* ---- the Pico */
uint64_t time_us_64(void) { return fake_us; }
void busy_wait_at_least_cycles(uint32_t k) { cycles += k; fake_us += cycles / 150; cycles %= 150; }
void busy_wait_us(uint64_t us) { fake_us += us; kick_time(); }
void gpio_put_masked(uint32_t mask, uint32_t val) { pins = (pins & ~mask) | val; }
void gpio_put(uint pin, bool on)
{
	if (pin != 21 || on) return;
	uint8_t a = 0, d = 0;
	for (int i = 0; i < 5; i++) a |= (uint8_t)((pins >> PIN_A[i] & 1) << i);
	for (int i = 0; i < 8; i++) d |= (uint8_t)((pins >> PIN_D[i] & 1) << i);
	hears(a, d);
}
uint32_t spin_lock_blocking(spin_lock_t *l) { if (*l) abort(); *l = 1; return 0; }
void spin_unlock(spin_lock_t *l, uint32_t s) { (void)s; *l = 0; }
int hardware_alarm_claim_unused(bool r) { (void)r; return 1; }
void hardware_alarm_set_callback(uint k, void (*f)(uint)) { (void)k; alarm_f = f; }
bool hardware_alarm_set_target(uint k, absolute_time_t at) { (void)k; if (at <= fake_us) { alarm_at = 0; return true; } alarm_at = at; return false; }
void hardware_alarm_cancel(uint k) { (void)k; alarm_at = 0; }
void beam_core1_call(void (*f)(void)) { f(); }

/* The UART: 32 bytes, what comes on top is lost */
static uint8_t fifo[32];
static uint32_t fifo_n, overrun;
static void fill(void)
{
	for (; wire_from < wire_n && wire_at[wire_from] <= fake_us; wire_from++) {
		if (fifo_n < sizeof fifo) fifo[fifo_n++] = wire[wire_from];
		else overrun++;
	}
	if (wire_from == wire_n) wire_from = wire_n = 0;
}
bool uart_is_readable(int k) { (void)k; fill(); return fifo_n; }
struct fake_uart *uart_get_hw(int k)
{
	static struct fake_uart f;
	(void)k;
	f.dr = fifo[0];
	memmove(fifo, fifo + 1, --fifo_n);
	return &f;
}

/* USB: what the Mac sent, 1 us a byte */
static uint8_t usb[1 << 16];
static uint32_t usb_n, usb_at;
int getchar_timeout_us(uint32_t us)
{
	fake_us += 1;
	if (usb_at < usb_n) return usb[usb_at++];
	usb_at = usb_n = 0;
	fake_us += us;
	return -1;
}

/* ---- The server: 1 MB/s, in the background, as far as there is room */
struct settings settings = { .server = "mac:8766" };
static char list_[128];
static uint8_t file_[SECTORS * SLOAD_SECTOR];
static uint32_t file_n, came, used, breaks, room_, turns_;
static uint64_t net_us;
static const uint8_t *from_;
static uint32_t from_n;
static uint8_t *dest;
static bool goes_round;
static int broken;                      /* how many fetches of the file break off, at a third of it; -1: all, after as many as good_ */
static int good_;
static enum fetch_state fs;
static uint64_t wifi_at;
static bool wifi_off;
static int mute;                        /* so many fetches of the list stay without an answer */
const char *timesync_state(void) { return wifi_off ? "OFF" : fake_us < wifi_at ? "CONNECTING" : "CONNECTED"; }
void t_wifi(double in, int off, int quiet) { wifi_at = fake_us + (uint64_t)(in * 1e6); wifi_off = off; mute = quiet; }
static void begin(const char *url, uint8_t *to, uint32_t k, bool r)
{
	char name[64];
	snprintf(name, sizeof name, "http://mac:8766/sidkick/%08x", crc32(file_, file_n));
	from_ = !strcmp(url, "http://mac:8766/sidkick.txt") && *list_ ? (const uint8_t *)list_ : !strcmp(url, name) || r ? file_ : NULL;
	from_n = from_ == file_ ? file_n : (uint32_t)strlen(list_);
	dest = to; room_ = k; goes_round = r; came = used = 0;
	breaks = UINT32_MAX;
	if (strcmp(timesync_state(), "CONNECTED")) abort();
	if (from_ == (const uint8_t *)list_ && mute) { mute--; breaks = 0; }
	if (r) { turns_++; if (good_) good_--; else if (broken) { breaks = broken < 0 ? 0 : file_n / 3; if (broken > 0) broken--; } }
	net_us = fake_us + 5000;
	fs = FETCH_BUSY;
}
static void net(void)
{
	while (fs == FETCH_BUSY && fake_us >= net_us) {
		if (!from_ || came >= breaks) {         /* it notices only after a while */
			if (fake_us > net_us + (from_ ? 5000000 : 0)) fs = FETCH_FAILED;
			return;
		}
		if (goes_round && came - used >= room_) { net_us = fake_us; return; }
		dest[goes_round ? came % room_ : came] = from_[came];
		if (++came == from_n) fs = FETCH_DONE;
		net_us++;
	}
}
void fetch_start(const char *url, uint8_t *to, uint32_t k) { begin(url, to, k, false); }
void fetch_stream(const char *url, uint8_t *to, uint32_t k) { begin(url, to, k, true); }
void fetch_used(uint32_t k) { used += k; if (used > came) abort(); }
void fetch_stop(void) { fs = FETCH_IDLE; }
uint32_t fetch_got(void) { net(); return came; }
uint32_t fetch_size(void) { return came ? from_n : 0; }
const char *fetch_error(void) { return from_ ? "the server doesn't answer" : "the server answered 404"; }
enum fetch_state fetch_poll(void) { net(); return fs; }
/* (remote.c's two) */
bool remote_index(const char **p)
{
	if (strncmp(*p, "SCOPE1 ", 7)) return false;
	*p += strcspn(*p, "\n");
	*p += **p == '\n';
	return true;
}
bool remote_next(const char **p, struct remote_line *l)
{
	char *end;
	l->size = (uint32_t)strtoul(*p, &end, 10);
	if (end == *p || *end != ' ') return false;
	l->crc = (uint32_t)strtoul(end + 1, &end, 16);
	return true;
}

/* ---- For the test */
void t_server(const char *l, const uint8_t *d, uint32_t k, int good, int breaking) { snprintf(list_, sizeof list_, "%s", l); memcpy(file_, d, file_n = k); good_ = good; broken = breaking; turns_ = 0; }
static uint8_t __attribute__((aligned(8))) ram_[183136];
int t_from_server(void) { memset(ram_, 0xA5, sizeof ram_); return sidkick_server_enter(ram_, sizeof ram_); }
void t_leave(void) { sidkick_leave(); }
static uint32_t keys, effects;
void t_start(const uint8_t *image, int cut_at, uint32_t lose_one_of, int running)
{
	memcpy(flash_, image, sizeof flash_);
	cut = cut_at; ops = 0; lose = lose_one_of; lost = 0; seed = 27; keys = 0; overrun = 0; heard_sid = 0;
	is = running ? SNES_ON : SIDS;
	sid_bus_init();
}
void t_usb(const uint8_t *b, uint32_t k) { if (usb_n + k > sizeof usb) abort(); memcpy(usb + usb_n, b, k); usb_n += k; }
/* A pass of the main loop: 20 ms */
void t_frame(void)
{
	const uint64_t next = fake_us + 20000;
	int c;
	static char line[64];
	static int k;
	while ((c = getchar_timeout_us(0)) >= 0) {
		if (sidkick_byte(c)) continue;
		keys++;
		if (c == '\r') { line[k] = 0; k = 0; if (!strcmp(line, "@sidkick")) sidkick_enter(); }
		else if (k < 63 && c >= ' ') line[k++] = (char)c;
	}
	sidkick_poll();
	sid_bus_queue(time_us_32() + 1000, (uint8_t)(effects++ % 0x19), 0x55);   /* the clock's own sounds go on: they mustn't get in between */
	while (alarm_at && alarm_at <= next) { if (alarm_at > fake_us) fake_us = alarm_at; alarm_at = 0; alarm_f(1); }
	if (fake_us < next) fake_us = next;
	kick_time();
}
int t_said(char *to, int max) { const int k = said_n < max ? said_n : max; memcpy(to, said, (size_t)k); said_n = 0; return k; }
void t_flash(uint8_t *to) { memcpy(to, flash_, sizeof flash_); }
double t_now(void) { return (double)fake_us / 1e6; }
int t_look(int what)
{
	switch (what) {
	case 0: return (int)v.phase;
	case 1: return v.done;
	case 2: return v.total;
	case 3: return (int)is;
	case 4: return (int)keys;
	case 5: return (int)overrun;
	case 6: return (int)lost;
	case 7: return sid_bus_up();
	case 8: return sidkick_over();
	case 10: return sidkick_busy();
	case 11: return fs == FETCH_BUSY;
	case 12: return (int)turns_;
	default: return (int)heard_sid;
	}
}
