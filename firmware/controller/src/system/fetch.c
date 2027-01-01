/* A file from the server into RAM, see fetch.h. The callbacks run in lwIP's context (the CYW43 driver's background);
 * the main loop touches the state only between cyw43_arch_lwip_begin and _end. */
#include "fetch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "app.h"
#include "crc32.h"
#include "digi_play.h"
#include "files.h"
#include "hardware/watchdog.h"
#include "keep.h"
#include "lwip/dns.h"
#include "lwip/tcp.h"
#include "mode.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "sid_bus.h"
#include "sidtest.h"
#include "sound.h"
#include "stick.h"
#include "timesync.h"

#define QUIET_MS 5000

static volatile enum fetch_state state = FETCH_IDLE;
static char host[64], path[96], error[48];
static u16_t port;
static struct tcp_pcb *pcb;
static uintptr_t turn;          /* which fetch: an old one's DNS answer may still come */
static uint8_t *dest;
static const uint8_t *body;     /* a PUT's */
static uint32_t body_len;
static uint32_t room, size;
static volatile uint32_t got;
static bool ring;                /* fetch_stream: dest goes round */
static uint32_t used, owed;      /* of the ring: free again; not yet given back to TCP's window */
static volatile uint32_t heard_at;
static char hline[128];         /* a header line; a longer one is cut */
static uint32_t hlen;
static int code;                /* the status; 0: its line is still to come */
static bool in_body, has_size;
static bool at_stick, at_keep;   /* the stick reads it, no connection; what is kept there */
static enum { GIVEN, FILES, PAD, STICK, KEEP } where;   /* the url names a server, or files.h's */
static bool finding, no_pad, at_pad;       /* still to be connected; this one not from the pad; it is */

static uint32_t ms_now(void) { return to_ms_since_boot(get_absolute_time()); }

/* True: it had to be aborted, and a callback of this connection must return ERR_ABRT */
static bool drop(void)
{
	struct tcp_pcb *p = pcb;

	pcb = NULL;
	if (!p) return false;
	tcp_arg(p, NULL);
	tcp_recv(p, NULL);
	tcp_err(p, NULL);
	if (tcp_close(p) == ERR_OK) return false;
	tcp_abort(p);
	return true;
}

static bool fail(const char *why)
{
	/* The pad hasn't got it: the server may. Else it broke off: not from the pad for a while */
	if (at_pad) {
		const bool has_not = code / 100 == 4;
		at_pad = false;
		if (!has_not) files_pad_failed(why);
		if (where == FILES && !got && settings.server[0]) {
			finding = no_pad = true;
			return drop();
		}
	}
	snprintf(error, sizeof error, "%s", why);
	state = FETCH_FAILED;
	return drop();
}

/* A number of digits only, at most 32 bits */
static bool number(const char *s, uint32_t *v)
{
	uint64_t n = 0;

	if (*s < '0' || *s > '9') return false;
	for (; *s >= '0' && *s <= '9'; s++)
		if ((n = n * 10 + (uint64_t)(*s - '0')) > UINT32_MAX) return false;
	while (*s == ' ') s++;
	*v = (uint32_t)n;
	return !*s;
}

/* One header line. NULL: fine; else why it failed */
static const char *header_line(void)
{
	static char what[40];

	hline[hlen] = 0;
	if (!code) {   /* "HTTP/1.0 200 OK" */
		const char *sp = strchr(hline, ' ');
		code = sp && !strncmp(hline, "HTTP/", 5) ? atoi(sp + 1) : 0;
		if (body && code / 100 == 2) {   /* stored: no need to hear the rest */
			in_body = true;
			return NULL;
		}
		if (code == 200) return NULL;
		if (code) snprintf(what, sizeof what, "the server answered %d", code);
		return code ? what : "that isn't a web server";
	}
	if (!hlen) {
		if (!has_size) return "the server doesn't say the length";
		in_body = true;
	} else if (!strncasecmp(hline, "content-length:", 15)) {
		const char *v = hline + 15;
		while (*v == ' ') v++;
		if (!number(v, &size)) return "an odd length";
		if (size > room && !ring) {
			snprintf(what, sizeof what, "%lu bytes, too large", (unsigned long)size);
			return what;
		}
		has_size = true;
	} else if (!strncasecmp(hline, "transfer-encoding:", 18)) {
		return "sent in chunks";
	}
	return NULL;
}

/* TCP's window opened again; a ring's only while a whole one fits */
static void give_back(struct tcp_pcb *p)
{
	if (!owed || (ring && room - (got - used) < TCP_WND)) return;
	tcp_recved(p, (u16_t)owed);
	owed = 0;
}

static err_t on_recv(void *arg, struct tcp_pcb *p, struct pbuf *b, err_t err)
{
	const char *why = NULL;

	(void)arg;
	(void)err;
	if (!b) return fail("the server hung up") ? ERR_ABRT : ERR_OK;
	heard_at = ms_now();
	for (struct pbuf *q = b; q && !why; q = q->next) {
		const uint8_t *d = q->payload;
		uint32_t n = q->len, k = 0;
		while (!in_body && k < n && !why) {
			const char c = (char)d[k++];
			if (c == '\n') {
				why = header_line();
				hlen = 0;
			} else if (c != '\r' && hlen < sizeof hline - 1) {
				hline[hlen++] = c;
			}
		}
		if (why || !in_body) continue;
		n -= k;
		if (n > size - got) n = size - got;
		while (n) {
			const uint32_t to = ring ? got % room : got, m = ring && n > room - to ? room - to : n;
			memcpy(dest + to, d + k, m);
			got += m;
			k += m;
			n -= m;
		}
	}
	owed += b->tot_len;
	give_back(p);
	pbuf_free(b);
	if (why) return fail(why) ? ERR_ABRT : ERR_OK;
	if (in_body && got == size) {
		state = FETCH_DONE;
		return drop() ? ERR_ABRT : ERR_OK;
	}
	return ERR_OK;
}

static void on_err(void *arg, err_t err)
{
	char why[40];

	(void)arg;
	pcb = NULL;   /* lwIP has freed it */
	snprintf(why, sizeof why, "no connection (%d)", err);
	fail(why);
}

static err_t on_connected(void *arg, struct tcp_pcb *p, err_t err)
{
	char req[sizeof path + sizeof host + 110], len[40] = "";

	(void)arg;
	(void)err;   /* always ERR_OK: a failure goes to on_err */
	heard_at = ms_now();
	if (body) snprintf(len, sizeof len, "Content-Length: %lu\r\n", (unsigned long)body_len);
	const int n = snprintf(req, sizeof req, "%s %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: ScopeClock/1.0\r\n%sConnection: close\r\n\r\n",
	                       body ? "PUT" : "GET", path, host, len);
	if (tcp_write(p, req, (u16_t)n, TCP_WRITE_FLAG_COPY) != ERR_OK ||
	    (body && tcp_write(p, body, (u16_t)body_len, TCP_WRITE_FLAG_COPY) != ERR_OK)) return fail("no memory to ask") ? ERR_ABRT : ERR_OK;
	tcp_output(p);
	return ERR_OK;
}

static void connect_to(const ip_addr_t *addr)
{
	pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
	if (!pcb) {
		fail("no memory for a connection");
		return;
	}
	tcp_recv(pcb, on_recv);
	tcp_err(pcb, on_err);
	if (tcp_connect(pcb, addr, port, on_connected) != ERR_OK) fail("could not connect");
}

static void on_dns(const char *name, const ip_addr_t *addr, void *arg)
{
	(void)name;
	if ((uintptr_t)arg != turn || state != FETCH_BUSY) return;
	if (addr) connect_to(addr);
	else fail("no such server");
}

static bool parse(const char *u)
{
	if (strncmp(u, "http://", 7)) return false;
	u += 7;
	const size_t hl = strcspn(u, ":/");
	const char *p = u + hl;
	uint32_t n = 80;
	if (!hl || hl >= sizeof host) return false;
	memcpy(host, u, hl);
	host[hl] = 0;
	if (*p == ':') {
		char digits[6];
		const size_t dl = strcspn(++p, "/");
		if (dl >= sizeof digits) return false;
		memcpy(digits, p, dl);
		digits[dl] = 0;
		if (!number(digits, &n) || !n || n > 65535) return false;
		p += dl;
	}
	port = (u16_t)n;
	if (strlen(p) >= sizeof path || strchr(p, ' ')) return false;
	strcpy(path, *p ? p : "/");
	return true;
}

/* "http://files/...", "http://pad/...": from where. The pad may first have to join the Wi-Fi */
static void find(void)
{
	char h[sizeof host + 8], u[sizeof h + sizeof path + 8], p[sizeof path];
	ip_addr_t addr;

	heard_at = ms_now();
	if (where == STICK) {
		if (files_stick()) {
			if (!sid_bus_up()) return;      /* it starts */
			snprintf(u, sizeof u, FILES_STICK_FOLDER "%s", path);
			stick_get(u, dest, room);
			finding = false;
			at_stick = true;
			return;
		}
		where = FILES;
	}
	const enum files_find f = no_pad ? FILES_NOWHERE : files_pad_find(h, sizeof h);
	if (f == FILES_WAIT) return;
	finding = false;
	if (f == FILES_NOWHERE && (where == PAD || !settings.server[0])) {
		fail(where == PAD || files_any() ? "nothing from the gamepad" : "no server");
		return;
	}
	at_pad = f == FILES_AT;
	files_came_from(at_pad ? FROM_PAD : FROM_SERVER);
	hlen = owed = 0;
	code = 0;
	in_body = has_size = false;
	size = 0;
	strcpy(p, path);
	snprintf(u, sizeof u, "http://%s%s", at_pad ? h : settings.server, p);
	if (!parse(u)) {
		fail("an odd server");
		return;
	}
	const err_t e = dns_gethostbyname(host, &addr, on_dns, (void *)turn);
	if (e == ERR_OK) connect_to(&addr);
	else if (e != ERR_INPROGRESS) fail("can't look up the server");
}

static void stick_off(void)
{
	if (at_stick) stick_stop();
	if (at_keep) keep_stop();
	at_stick = at_keep = false;
}

static void begin(const char *url, uint8_t *to, uint32_t max, bool round, const uint8_t *data, uint32_t n)
{
	ip_addr_t addr;

	cyw43_arch_lwip_begin();
	drop();
	stick_off();
	turn++;
	dest = to;
	body = data;
	body_len = n;
	room = max;
	ring = round;
	got = size = hlen = used = owed = 0;
	code = 0;
	in_body = has_size = false;
	finding = no_pad = at_pad = false;
	where = GIVEN;
	heard_at = ms_now();
	state = FETCH_BUSY;
	if (!parse(url)) {
		fail("not an address like http://server:8766/file");
	} else if (!strcmp(host, "keep")) {
		where = KEEP;
		if (!keep_open()) fail("the stick isn't there now");
		else {
			at_keep = true;
			if (data) keep_put(path, data, n);
			else keep_get(path, to, max);
		}
	} else if (!strcmp(host, "files") || !strcmp(host, "pad") || !strcmp(host, "stick")) {
		where = host[0] == 'f' ? FILES : host[0] == 'p' ? PAD : STICK;
		finding = true;
		find();
	} else {
		const err_t e = dns_gethostbyname(host, &addr, on_dns, (void *)turn);
		if (e == ERR_OK) connect_to(&addr);
		else if (e != ERR_INPROGRESS) fail("can't look up the server");
	}
	cyw43_arch_lwip_end();
}

void fetch_start(const char *url, uint8_t *to, uint32_t max) { begin(url, to, max, false, NULL, 0); }
void fetch_stream(const char *url, uint8_t *to, uint32_t n) { begin(url, to, n, true, NULL, 0); }
void fetch_put(const char *url, const uint8_t *data, uint32_t n) { begin(url, NULL, 0, false, data, n); }
uint32_t fetch_turn(void) { return (uint32_t)turn; }

/* The stick's answer. Hasn't it got the file, or is there none: the others */
static void poll_stick(void)
{
	const enum stick_state s = stick_poll();

	got = stick_got();
	size = stick_size();
	if (s == STICK_BUSY) return;
	at_stick = false;
	if (s == STICK_IDLE) {          /* keep.c ended it */
		fail("the session with the stick is over");
		return;
	}
	if (s == STICK_DONE) {
		files_came_from(FROM_STICK);
		keep_again();
		state = FETCH_DONE;
		return;
	}
	stick_stop();
	if (stick_none()) keep_none();
	if (!stick_has_not()) files_stick_failed(stick_error());
	got = size = 0;
	where = FILES;
	if (!files_ready()) fail(stick_error());
	else finding = true;
}

static void poll_keep(void)
{
	const enum stick_state s = keep_look();

	if (s == STICK_BUSY) return;
	at_keep = false;
	if (s == STICK_DONE) {
		got = size = keep_size();
		state = FETCH_DONE;
	} else fail(s == STICK_FAILED ? keep_error() : "the session with the stick is over");
}

enum fetch_state fetch_poll(void)
{
	cyw43_arch_lwip_begin();
	if (state == FETCH_BUSY && at_keep) {
		poll_keep();
		cyw43_arch_lwip_end();
		return state;
	}
	if (state == FETCH_BUSY && at_stick) {
		poll_stick();
		cyw43_arch_lwip_end();
		return state;
	}
	if (state == FETCH_BUSY && finding) find();
	else if (state == FETCH_BUSY && ms_now() - heard_at > QUIET_MS) fail("the server doesn't answer");
	const enum fetch_state s = state;
	if (at_pad && (s == FETCH_DONE || got)) files_pad_used();
	cyw43_arch_lwip_end();
	return s;
}

void fetch_stop(void)
{
	cyw43_arch_lwip_begin();
	drop();
	stick_off();
	turn++;
	state = FETCH_IDLE;
	cyw43_arch_lwip_end();
}

void fetch_used(uint32_t n)
{
	cyw43_arch_lwip_begin();
	used += n;
	heard_at = ms_now();        /* it may have waited for us */
	if (pcb) give_back(pcb);
	cyw43_arch_lwip_end();
}

uint32_t fetch_got(void) { return got; }
uint32_t fetch_size(void) { return size; }
const char *fetch_error(void) { return error; }

/* As VICE takes the SID (main.c): no scene that needs the shared RAM */
void fetch_command(const char *url)
{
	if (strcmp(timesync_state(), "CONNECTED")) {
		printf("fetch: no Wi-Fi (%s; @wifi)\n", timesync_state());
		return;
	}
	const enum scene was = app_scene();
	size_t max;

	app_set_scene(SCENE_DIGITAL, true);
	sidtest_stop();
	digi_stop();
	sound_pause();
	uint8_t *to = mode_ram_rest(0, &max);
	const uint32_t t = time_us_32();
	uint32_t first = 0;
	enum fetch_state s;
	fetch_start(url, to, (uint32_t)max);
	while ((s = fetch_poll()) == FETCH_BUSY) {
		if (!first && fetch_got()) first = time_us_32() - t;
		watchdog_update();
		sleep_us(100);
	}
	const uint32_t us = time_us_32() - t;
	if (s == FETCH_DONE)
		printf("fetch: %lu bytes in %lu ms (the first after %lu), %lu KB/s, crc32 %08lx, room for %lu\n", (unsigned long)fetch_size(),
		       (unsigned long)(us / 1000), (unsigned long)((first ? first : us) / 1000), (unsigned long)((uint64_t)fetch_size() * 1000000u / 1024u / (us ? us : 1)),
		       (unsigned long)crc32(to, fetch_size()), (unsigned long)max);
	else
		printf("fetch: %s\n", fetch_error());
	fetch_stop();
	sound_resume();
	app_set_scene(was == SCENE_VIDEO || was == SCENE_TRAILER ? SCENE_DIGITAL : was, true);
}
