/* See load.h. The stick first (stick.c), else the gamepad or the server over Wi-Fi. Core 0 only (core 1 has the picture, show.c), no interrupts of ours: lwIP and the radio run in idle(), and wait while the flash is written */
#include "load.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "lwip/dns.h"
#include "lwip/tcp.h"
#include "pico/cyw43_arch.h"
#include "pico/sha256.h"
#include "pico/stdlib.h"

#include "settings.h"
#include "show.h"
#include "stick.h"

#define PORT "8766"
#define LOOK_MS 45000                /* so long for the Wi-Fi and the list, then back */
#define GAME_MS 90000                /* a game: so long from the first byte on, then the clock */
#define TURN_MS 15000                /* no Wi-Fi: the stick again */
#define QUIET_MS 6000                /* the server says nothing */
#define RING 0x20000u                /* what came and isn't in the flash yet */
#define BLOCK 0x10000u               /* erased and written at once */
#ifndef LOG
#define LOG(...) ((void)0)
#endif

static const uint8_t *flash(uint32_t at) { return (const uint8_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + at); }

/* ---- The LED */
static enum { LOOKS, LOADS, AGAIN } led;
static uint32_t ms(void) { return to_ms_since_boot(get_absolute_time()); }
static void blink(void)
{
	static int last = -1;
	const uint32_t t = ms();
	const int on = led == LOOKS ? t % 1000 < 500 : led == LOADS ? t % 200 < 100 : t % 1500 < 80 || (t % 1500 >= 230 && t % 1500 < 310);

	if (on == last) return;      /* over SPI: only a change */
	last = on;
	cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on);
}
static void idle(void)
{
	watchdog_update();
	cyw43_arch_poll();
	blink();
}
static void loads(void) { led = LOADS; show(SHOW_LOADS); }
static void rest(uint32_t t) { for (const uint32_t from = ms(); ms() - from < t;) { idle(); sleep_us(200); } }

/* ---- The Wi-Fi. The first try after a start often fails (controller/README.md) */
static bool online(void) { return cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP; }
static void join(void)
{
	if (!settings.ssid[0]) return;

	static uint32_t asked;
	static bool once;
	const int s = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);

	if (s == CYW43_LINK_UP || (once && ms() - asked < (s < 0 ? 2000u : 15000u))) return;
	once = true;
	asked = ms();
	LOG("wifi: status %d, joining\n", s);
	cyw43_arch_disable_sta_mode();
	cyw43_arch_enable_sta_mode();
	cyw43_arch_wifi_connect_async(settings.ssid, settings.pass[0] ? settings.pass : NULL, settings.pass[0] ? CYW43_AUTH_WPA2_MIXED_PSK : CYW43_AUTH_OPEN);
}


/* ---- A file over HTTP into the ring; the server may only go on when there is room */
static uint8_t __attribute__((aligned(4))) ring[RING];
static struct {
	struct tcp_pcb *pcb;
	enum { IDLE, NAME, OPEN, OVER, BROKEN } state;
	ip_addr_t ip;
	uint32_t size, got, used, owed, heard;       /* used: taken out of the ring */
	int eol;                                     /* line ends in a row: two end the header */
	char head[512];
	uint32_t hlen;
	bool body;
	const char *path;
} web;

/* Who has the files: the USB stick on the SIDKick (stick.h), which needs no Wi-Fi; the gamepad, if the clock left its
 * address (it serves the same as the server: ../../common/pad); the server. In this order, and when one fails, the next */
static enum { STICK, PAD, SERVER, PLACES } from;
static bool stick_up, missing;   /* the SIDKick can be asked for it; it has one, without that file */
static bool has(int p) { return p == STICK ? stick_up : p == PAD ? BOOT_FROM != 0 : settings.server[0] != 0; }
static bool ready(void) { return has(from) && (from == STICK || online()); }
static void swap(void)
{
	stick_off();
	for (int i = 0; i < PLACES; i++) {
		from = (from + 1) % PLACES;
		/* its turn again: the SIDKick may have been without power, or the stick out */
		if (from == STICK) stick_up = stick_start();
		if (has(from)) return;
	}
}
static void looks(void) { show(from == STICK && stick_up ? SHOW_STICK : online() ? SHOW_SERVER : SHOW_WIFI); }
static void again(void) { led = AGAIN; looks(); }
/* Can one be asked? Call again and again. Without a Wi-Fi for a while: the stick once more */
static bool waits(void)
{
	static uint32_t since;

	join();
	idle();
	if (!since || ready()) since = ms();
	if (ready()) return true;
	if (ms() - since > TURN_MS) { from = SERVER; swap(); since = ms(); }
	looks();
	return false;
}
static void take(uint32_t at, const uint8_t *d, uint32_t n)
{
	(void)at;                    /* they come in turn */
	for (uint32_t k = 0; k < n; k++) ring[(web.got + k) % RING] = d[k];
	web.got += n;
	web.heard = ms();
}
static void pump(void)
{
	if (from != STICK || web.state != OPEN) return;
	const enum stick_look s = stick_look(RING - (web.got - web.used), take);
	if (s != STICK_COMES) {
		if (s == STICK_NO_STICK) stick_up = false;       /* not until its next turn */
		missing = s == STICK_NOT_THERE;
		web.state = BROKEN;
		return;
	}
	if (!web.body && stick_size()) {
		web.size = stick_size();
		web.body = true;
	}
	if (!web.body) web.heard = ms();   /* (until then stick.c says when it is too long) */
	if (web.body && web.got == web.size) web.state = OVER;
}

static void hang_up(void)
{
	struct tcp_pcb *p = web.pcb;

	stick_off();

	web.pcb = NULL;
	if (!p) return;
	tcp_arg(p, NULL);
	tcp_recv(p, NULL);
	tcp_err(p, NULL);
	tcp_abort(p);
}
static void room(void)       /* what is owed to the window, once a whole window fits again */
{
	if (!web.pcb || !web.owed || RING - (web.got - web.used) < TCP_WND + web.owed) return;
	tcp_recved(web.pcb, (u16_t)web.owed);
	web.owed = 0;
}
static bool header(void)
{
	web.head[web.hlen] = 0;
	const char *sp = strchr(web.head, ' ');
	if (strncmp(web.head, "HTTP/", 5) || !sp || atoi(sp + 1) != 200) return false;
	for (char *c = web.head; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c + 32);
	const char *l = strstr(web.head, "\ncontent-length:");
	return l && (web.size = strtoul(l + 16, NULL, 10)) != 0;
}
static err_t on_recv(void *arg, struct tcp_pcb *p, struct pbuf *b, err_t e)
{
	(void)arg; (void)p; (void)e;
	web.heard = ms();
	if (!b) {                    /* it hung up */
		if (web.state == OPEN) web.state = web.body && web.got == web.size ? OVER : BROKEN;
		return ERR_OK;
	}
	for (struct pbuf *q = b; q; q = q->next) {
		const uint8_t *d = q->payload;
		uint32_t n = q->len;
		while (n && !web.body) {
			const char c = (char)*d++;
			n--;
			if (web.hlen < sizeof web.head - 1) web.head[web.hlen++] = c;
			web.eol = c == '\n' ? web.eol + 1 : c == '\r' ? web.eol : 0;
			if (web.eol == 2) {
				web.body = true;
				if (!header()) { web.state = BROKEN; web.size = 0; }
			}
		}
		if (n > web.size - web.got) n = web.size - web.got;
		for (uint32_t k = 0; k < n;) {
			const uint32_t at = (web.got + k) % RING, m = n - k < RING - at ? n - k : RING - at;
			memcpy(ring + at, d + k, m);
			k += m;
		}
		web.got += n;
	}
	web.owed += b->tot_len;
	pbuf_free(b);
	if (web.state == OPEN && web.body && web.got == web.size) web.state = OVER;
	room();
	return ERR_OK;
}
static void on_err(void *arg, err_t e) { (void)arg; (void)e; web.pcb = NULL; if (web.state != OVER) web.state = BROKEN; }
static err_t on_connected(void *arg, struct tcp_pcb *p, err_t e)
{
	static char req[160];

	(void)arg; (void)e;
	const int n = snprintf(req, sizeof req, "GET %s HTTP/1.0\r\nUser-Agent: ScopeClock/1.0\r\nConnection: close\r\n\r\n", web.path);
	tcp_write(p, req, (u16_t)n, TCP_WRITE_FLAG_COPY);
	tcp_output(p);
	return ERR_OK;
}
static void on_dns(const char *name, const ip_addr_t *ip, void *arg)
{
	(void)name; (void)arg;
	if (web.state != NAME) return;
	if (ip) { web.ip = *ip; web.state = OPEN; }
	else web.state = BROKEN;
}
/* Asks; then get() until it says no */
static void ask(const char *path)
{
	static char host[sizeof settings.server];
	const bool pad = from == PAD;

	hang_up();
	memset(&web, 0, sizeof web);
	web.path = path;
	web.heard = ms();
	if (from == STICK) {
		web.state = OPEN;
		missing = false;
		stick_ask(path);
		return;
	}
	web.state = NAME;
	strcpy(host, pad ? "" : settings.server);
	char *colon = strchr(host, ':');
	if (colon) *colon = 0;
	err_t e = ERR_OK;
	if (pad) ip_addr_set_ip4_u32(&web.ip, BOOT_FROM);
	else e = dns_gethostbyname(host, &web.ip, on_dns, NULL);
	if (e == ERR_OK) web.state = OPEN;
	else if (e != ERR_INPROGRESS) web.state = BROKEN;
	while (web.state == NAME && ms() - web.heard < QUIET_MS) idle();
	if (web.state != OPEN) { web.state = BROKEN; return; }
	web.pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
	tcp_recv(web.pcb, on_recv);
	tcp_err(web.pcb, on_err);
	if (tcp_connect(web.pcb, &web.ip, (u16_t)atoi(colon ? colon + 1 : PORT), on_connected) != ERR_OK) web.state = BROKEN;
}
/* Waits for n bytes in the ring, or the file's rest; false: it broke off */
static bool wait_for(uint32_t n)
{
	for (;;) {
		idle();
		room();
		pump();
		if (web.state == BROKEN) return false;
		if (web.body && web.got - web.used >= (n < web.size - web.used ? n : web.size - web.used)) return true;
		if (web.state == OVER || ms() - web.heard > QUIET_MS) return false;
	}
}

/* ---- The list: of the server's programs the one that is wanted, and whether the clock is there */
static struct { const char *name; char title[BOOT_TITLE]; uint32_t at, end, size; char path[24]; uint8_t sum[32]; bool there; } file;
static bool clock_there;

/* A line: bytes, crc32, "firmware/NAME", the SHA-256, and the title for people */
static void line(char *l)
{
	char *size = strtok(l, " "), *crc = strtok(NULL, " "), *name = strtok(NULL, " "), *sum = strtok(NULL, " "), *title = strtok(NULL, "");

	if (!sum || strlen(sum) != 64 || strlen(crc) != 8 || strncmp(name, "firmware/", 9)) return;
	if (!strcmp(name + 9, "CLOCK")) clock_there = true;
	if (strcmp(name + 9, file.name)) return;
	file.size = strtoul(size, NULL, 10);
	snprintf(file.path, sizeof file.path, "/games/%s", crc);
	snprintf(file.title, sizeof file.title, "%s", title ? title : file.name);
	for (int k = 0; k < 32; k++) {
		const char two[3] = {sum[2 * k], sum[2 * k + 1], 0};
		file.sum[k] = (uint8_t)strtoul(two, NULL, 16);
	}
	file.there = true;
}
/* Is it there, and does it fit? Where it goes: the clock and games have their places, what is larger takes both */
static enum boot_failed list(void)
{
	static char text[16384];

	file.there = clock_there = false;
	ask("/games.txt");
	if (!wait_for(sizeof text)) return from == STICK && missing ? BOOT_NO_FILE : BOOT_NO_SERVER;
	if (web.size >= sizeof text) return BOOT_NO_FILE;
	memcpy(text, ring, web.size);
	text[web.size] = 0;
	hang_up();
	for (char *l = text, *next; *l; l = next) {
		next = strchr(l, '\n');
		if (next) *next++ = 0;
		else next = l + strlen(l);
		line(l);
	}
	const bool clock = !strcmp(file.name, "CLOCK"), game = !clock && file.size <= BOOT_KART_END - BOOT_KART_AT;
	if (!file.there || !(game || clock_there)) return BOOT_NO_FILE;     /* (without the clock there would be no way back) */
	file.at = game ? BOOT_KART_AT : BOOT_CLOCK_AT;
	file.end = clock ? BOOT_KART_AT : BOOT_KART_END;
	return file.size < 4096 || file.size > file.end - file.at ? BOOT_TOO_LARGE : BOOT_OK;
}
static bool is_game(void) { return file.at == BOOT_KART_AT; }
static enum boot_failed look(void)
{
	const enum boot_failed e = list();
	if (e) swap();
	return e;
}

/* ---- The flash. Nobody else reads it: we run from RAM, core 1, too */
static void erase(uint32_t at, uint32_t n)
{
	const uint32_t irq = save_and_disable_interrupts();
	flash_range_erase(at, n);
	restore_interrupts(irq);
	watchdog_update();
}
static void program(uint32_t at, const uint8_t *d, uint32_t n)
{
	const uint32_t irq = save_and_disable_interrupts();
	flash_range_program(at, d, n);
	restore_interrupts(irq);
	watchdog_update();
}
static uint8_t page[FLASH_PAGE_SIZE];

static uint8_t first[FLASH_SECTOR_SIZE];

/* last: its first sector is written when all else is there and right */
static bool fetch(bool last)
{
	uint32_t at = file.at, blocks = 0;

	ask(file.path);
	if (!wait_for(1) || web.size != file.size) return false;
	const uint32_t from = time_us_32();
	while (at < file.at + file.size) {
		uint32_t n = BLOCK - at % BLOCK;             /* to the next block's border: erasing a whole one is quickest */
		if (n > file.at + file.size - at) n = file.at + file.size - at;
		show_mark(at - file.at, at - file.at + n, file.size, blocks ? (time_us_32() - from) / blocks : 300000);
		blocks++;
		if (!wait_for(n)) return false;
		erase(at, (n + FLASH_SECTOR_SIZE - 1) & ~(FLASH_SECTOR_SIZE - 1));
		for (uint32_t k = 0; k < n; k += FLASH_PAGE_SIZE) {      /* a page at a time: the radio is served in between */
			const uint32_t m = n - k < FLASH_PAGE_SIZE ? n - k : FLASH_PAGE_SIZE;
			memset(page, 0xFF, sizeof page);
			for (uint32_t i = 0; i < m; i++) page[i] = ring[(web.used + i) % RING];
			if (last && at + k - file.at < sizeof first) memcpy(first + (at + k - file.at), page, sizeof page);
			else program(at + k, page, FLASH_PAGE_SIZE);
			web.used += m;
			room();
			if (k % 4096 == 0) { idle(); pump(); }
		}
		at += n;
	}
	hang_up();
	/* what is in the flash now, against the list */
	pico_sha256_state_t s;
	sha256_result_t r;
	if (pico_sha256_try_start(&s, SHA256_BIG_ENDIAN, false)) return false;
	for (uint32_t k = 0; k < file.size; k += FLASH_PAGE_SIZE) {
		const uint32_t m = file.size - k < FLASH_PAGE_SIZE ? file.size - k : FLASH_PAGE_SIZE;
		memcpy(page, last && k < sizeof first ? first + k : flash(file.at + k), m);
		pico_sha256_update_blocking(&s, page, m);
		if (k % 65536 == 0) idle();
	}
	pico_sha256_finish(&s, &r);
	if (memcmp(r.bytes, file.sum, 32)) return false;
	if (last) {
		/* the vectors in the very first page: the last of all */
		for (int k = (int)sizeof first - FLASH_PAGE_SIZE; k >= 0; k -= FLASH_PAGE_SIZE) program(file.at + (uint32_t)k, first + k, FLASH_PAGE_SIZE);
		if (memcmp(flash(file.at), first, sizeof first)) { erase(file.at, sizeof first); return false; }
	}
	return true;
}

/* A game into its place; the record stays: the clock is whole */
static enum boot_failed load_game(void)
{
	const uint32_t start = ms();
	enum boot_failed e = BOOT_OK;

	for (;;) {
		if (!e && is_game() && fetch(true)) { BOOT_TOOK = ms() - start; return BOOT_OK; }
		hang_up();
		if (!e) swap();
		again();
		if (ms() - start > GAME_MS) return e ? e : BOOT_NO_SERVER;
		rest(2000);
		join();
		e = BOOT_NO_WIFI;
		if (ready()) e = look();         /* the list may have changed */
		else swap();
		if (!e) loads();
	}
}

enum boot_failed load(const char *name, bool stay)
{
	file.name = name;
	stdio_init_all();                                /* with TALK=1 */
	settings_load();
	show_start(name);
	watchdog_enable(8000, true);
	from = STICK;
	stick_up = stick_start();
	if (!stick_up) { swap(); looks(); }
	if (cyw43_arch_init()) return BOOT_NO_WIFI;      /* (stay: started again, it tries once more) */
	cyw43_arch_enable_sta_mode();
	const uint32_t start = ms();
	enum boot_failed why = BOOT_NO_WIFI;
	unsigned no = 0;                                 /* a bit for each that answered, and hasn't got it */
	for (;;) {
		if (!stay && ms() - start > LOOK_MS) return why;
		if (!waits()) continue;
		const int p = from;
		const enum boot_failed e = look();
		LOG("list: %d, from %d\n", e, p);
		if (!e) break;
		if (e == BOOT_NO_FILE || e == BOOT_TOO_LARGE) no |= 1u << p;
		if (p != STICK || no & 1u << STICK) why = e;     /* (no stick at all: that isn't why) */
		bool all = no != 0;
		for (int q = 0; q < PLACES; q++) all &= !has(q) || no >> q & 1;
		if (all && !stay) return why;
		if (stay) led = AGAIN;
		looks();
		if (p != STICK) rest(2000);
	}
	show_name(file.title);
	loads();
	if (is_game()) return load_game();
	const uint32_t t = ms(), place = file.at;
	memset(page, 0xFF, sizeof page);
	*(uint32_t *)page = BOOT_MAGIC | (strcmp(name, "CLOCK") ? BOOT_WHOLE : BOOT_CLOCK);
	strncpy((char *)page + 4, name, 8);
	/* from here on what was there is gone. Begun before: the record stays, without it what is half there would count */
	if (memcmp(flash(BOOT_RECORD_AT), page, 12) || !flash(BOOT_RECORD_AT)[FLASH_PAGE_SIZE]) {
		erase(BOOT_RECORD_AT, FLASH_SECTOR_SIZE);
		program(BOOT_RECORD_AT, page, sizeof page);
	}
	erase(BOOT_KART_AT, FLASH_SECTOR_SIZE);          /* the game, too */
	while (file.at != place || !fetch(false)) {
		LOG("%s: failed at %lu of %lu, state %d\n", name, (unsigned long)web.got, (unsigned long)file.size, web.state);
		hang_up();
		swap();
		again();
		rest(2000);
		while (!waits()) {}
		if (list()) swap();                      /* it may have changed */
		loads();
	}
	LOG("%s: %lu bytes, %lu ms\n", name, (unsigned long)file.size, (unsigned long)(ms() - t));
	memset(page, 0, sizeof page);
	program(BOOT_RECORD_AT + FLASH_PAGE_SIZE, page, sizeof page);
	BOOT_TOOK = ms() - t;
	return BOOT_OK;
}
