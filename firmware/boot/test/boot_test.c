/* The boot loader, main.c and load.c as they are: a flash that only a sector's erase sets back to ones, a server and a
 * gamepad that come and go and whose lines break, notes by name and the old numbers, crashes, and power cuts between any
 * two writes. What starts is always whole; with the server there and nothing in the way it is what was wanted. Each start
 * is a process of its own, as nothing but the flash and the registers outlasts one */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "boot.h"
#include "settings.h"
#include "show.h"
#include "load.h"
#include "stick.h"
#include "sdk.h"

#ifndef ROUNDS
#define ROUNDS 150
#endif

#define CHECK(c, ...) do { if (!(c)) { printf("boot_test: line %d, round %d: ", __LINE__, round_no); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)
#define FLASH 0x400000u
#define PATIENCE 600            /* seconds: a loader that never gives up */

int loader(void);               /* main.c's main() */

uint8_t __attribute__((aligned(0x4000))) fake_flash[FLASH];     /* a page of an Apple Silicon Mac, for mmap(); its linker takes 32 KB at most */
struct fake_powman *powman_hw;
static struct shared { struct fake_powman regs; uint32_t at, wrote; char title[24]; } *shared;
uint64_t fake_us;
struct settings settings = {.ssid = "home", .server = "mac:8766"};
int cyw43_state;
static int round_no, cut_in;
static bool wifi, on[2];        /* the server, the gamepad */
static enum { NO_SIDKICK, NO_STICK, EMPTY, FULL } stick; /* FULL: a stick with all the server has */
static int breaks;              /* one connection in so many breaks */
enum { STARTED = 10, USB, AGAIN, CUT, STUCK };

/* ---- What the server has: programs as the SDK makes them, some in a second version */
struct image { const char *name, *title; uint32_t size; bool there; uint8_t *d; int version; } images[] = {
	{"CLOCK", "", 700000, true, 0, 0}, {"KART", "MARIO KART", 1900000, true, 0, 0}, {"JACK", "JACK IN THE DARK", 0x1F8000, true, 0, 0},
	{"NEWGAME8", "", 5000, true, 0, 0}, {"DOOM", "DOOM", 3818664, true, 0, 0}, {"HUGE", "", 2064385, true, 0, 0}, {"TOOLARGE", "", 0x3A7001, true, 0, 0},
};
#define N ((int)(sizeof images / sizeof *images))
static void put(uint8_t *d, uint32_t at, uint32_t v) { memcpy(d + at, &v, 4); }
static void make(struct image *m)
{
	uint8_t *d = m->d = realloc(m->d, m->size);
	uint32_t x = 1 + (uint32_t)rand();
	for (uint32_t i = 0; i < m->size; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; d[i] = (uint8_t)x; }
	put(d, 0, 0x20082000);
	put(d, 4, 0x10000101);
	static const uint32_t at[] = {0x124, 0x7188EBF2, 0x10000400, 0x10000408, 0, 0xE71AA390};
	for (int i = 0; i < 5; i++) put(d, at[0] + 4 * (uint32_t)i, at[1 + i]);
	put(d, 0x400, 0x10000410); put(d, 0x404, 0x10000420);
	put(d, 0x410, 0x50520006); put(d, 0x414, 0xB6A07C19); put(d, 0x418, 0x10000440);
	put(d, 0x420, 0x50520006); put(d, 0x424, 0x02031C86); put(d, 0x428, 0x10000430);
	char s[16] = "scope_";
	for (int i = 0; m->name[i]; i++) s[6 + i] = (char)(m->name[i] >= 'A' ? m->name[i] + 32 : m->name[i]);
	memcpy(d + 0x430, s, 16);
	memcpy(d + 0x440, m->title, strlen(m->title) + 1);
	m->version++;
}
static struct image *find(const char *name) { for (int i = 0; i < N; i++) if (!strcmp(images[i].name, name)) return &images[i]; return NULL; }
static bool fits(const struct image *m) { return m->size <= BOOT_KART_END - BOOT_KART_AT; }

/* ---- The machine */
static void leave(int how) { fflush(stdout); _exit(how); }
uint64_t time_us_64(void) { return fake_us; }
void sleep_us(uint64_t us) { fake_us += us; }
uint32_t save_and_disable_interrupts(void) { return 0; }
void restore_interrupts(uint32_t s) { (void)s; }
void watchdog_update(void) { fake_us += 50; if (fake_us > PATIENCE * 1000000ull) leave(STUCK); }
void watchdog_reboot(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; leave(AGAIN); }
void gpio_put(uint p, bool v) { (void)p; (void)v; }
int rom_chain_image(uint8_t *w, size_t n, uint32_t base, uint32_t size)
{
	(void)w; (void)n;
	CHECK(base - XIP_BASE + size <= BOOT_KART_END, "starts %x, %x", base, size);
	shared->at = base - XIP_BASE;
	leave(STARTED);
	return 0;
}
void rom_reset_usb_boot(uint32_t a, uint32_t b) { (void)a; (void)b; leave(USB); }
static void maybe_cut(void) { shared->wrote++; if (cut_in && !--cut_in) leave(CUT); }
static void mine(uint32_t at, uint32_t n) { CHECK((at >= BOOT_CLOCK_AT && at + n <= BOOT_KART_END) || (at >= BOOT_RECORD_AT && at + n <= BOOT_RECORD_AT + 0x1000), "writes at %x", at); }
void flash_range_erase(uint32_t at, uint32_t n)
{
	mine(at, n);
	CHECK(!(at % FLASH_SECTOR_SIZE) && !(n % FLASH_SECTOR_SIZE), "erases %x, %x", at, n);
	for (uint32_t k = 0; k < n; k += FLASH_SECTOR_SIZE) { maybe_cut(); memset(fake_flash + at + k, 0xFF, FLASH_SECTOR_SIZE); }
}
void flash_range_program(uint32_t at, const uint8_t *d, uint32_t n)
{
	mine(at, n);
	CHECK(!(at % FLASH_PAGE_SIZE) && n == FLASH_PAGE_SIZE, "writes %x, %x", at, n);
	maybe_cut();
	for (uint32_t k = 0; k < n; k++) fake_flash[at + k] &= d[k];
}
bool settings_load(void) { return true; }
void show_start(const char *name) { snprintf(shared->title, sizeof shared->title, "%s", name); }
void show_name(const char *name) { snprintf(shared->title, sizeof shared->title, "%s", name); }
void show(enum show what) { (void)what; }
void show_mark(uint32_t done, uint32_t next, uint32_t of, uint32_t us) { (void)us; CHECK(done < next && next <= of, "the bar"); }
void show_end(void) {}

/* ---- The network */
static uint64_t joined;
int cyw43_arch_init(void) { return 0; }
void cyw43_arch_wifi_connect_async(const char *ssid, const char *pass, int auth) { (void)ssid; (void)pass; (void)auth; joined = fake_us + 3000000; }
int cyw43_tcpip_link_status(int *s, int itf) { (void)s; (void)itf; return wifi && joined && fake_us > joined ? CYW43_LINK_UP : 0; }

static struct tcp_pcb { bool used; } the_pcb;
static err_t (*recv_f)(void *, struct tcp_pcb *, struct pbuf *, err_t);
static err_t (*connected_f)(void *, struct tcp_pcb *, err_t);
static void (*err_f)(void *, err_t);
static int host;
static char head[256], list_text[2048];
static const uint8_t *body;
static uint32_t head_n, body_n, given, window, stops_at;
void pbuf_free(struct pbuf *b) { (void)b; }
struct tcp_pcb *tcp_new_ip_type(int t) { (void)t; CHECK(!the_pcb.used, "two connections"); the_pcb.used = true; body = NULL; head_n = given = 0; connected_f = NULL; window = TCP_WND; return &the_pcb; }
void tcp_arg(struct tcp_pcb *p, void *a) { (void)p; (void)a; }
void tcp_recv(struct tcp_pcb *p, err_t (*f)(void *, struct tcp_pcb *, struct pbuf *, err_t)) { (void)p; recv_f = f; }
void tcp_err(struct tcp_pcb *p, void (*f)(void *, err_t)) { (void)p; err_f = f; }
void tcp_abort(struct tcp_pcb *p) { p->used = false; }
void tcp_recved(struct tcp_pcb *p, u16_t n) { (void)p; window += n; CHECK(window <= TCP_WND, "the window"); }
void tcp_output(struct tcp_pcb *p) { (void)p; }
err_t tcp_connect(struct tcp_pcb *p, const ip_addr_t *ip, u16_t port, err_t (*f)(void *, struct tcp_pcb *, err_t)) { (void)p; CHECK(port == 8766, "port"); host = (int)ip->addr - 1; connected_f = f; return ERR_OK; }
err_t dns_gethostbyname(const char *h, ip_addr_t *ip, void (*f)(const char *, const ip_addr_t *, void *), void *arg) { (void)f; (void)arg; CHECK(!strcmp(h, "mac"), "%s", h); ip->addr = 1; return ERR_OK; }
static void serve(const char *path)
{
	list_text[0] = 0;
	if (!strcmp(path, "/games.txt")) {
		int k = sprintf(list_text, "SCOPE1 9\n66692 00000001 c64/GIANA\n");
		for (int i = 0; i < N; i++) {
			if (!images[i].there) continue;
			pico_sha256_state_t s;
			sha256_result_t r;
			pico_sha256_try_start(&s, 0, false);
			pico_sha256_update_blocking(&s, images[i].d, images[i].size);
			pico_sha256_finish(&s, &r);
			k += sprintf(list_text + k, "%u %04x%04x firmware/%s ", images[i].size, i, images[i].version, images[i].name);
			for (int b = 0; b < 32; b++) k += sprintf(list_text + k, "%02x", r.bytes[b]);
			k += sprintf(list_text + k, "%s%s\n", *images[i].title ? " " : "", images[i].title);
		}
		body = (const uint8_t *)list_text;
		body_n = (uint32_t)k;
	} else {
		unsigned i, v;
		CHECK(sscanf(path, "/games/%4x%4x", &i, &v) == 2 && i < (unsigned)N, "%s", path);
		body = images[i].d;
		body_n = images[i].size;
	}
	head_n = (uint32_t)sprintf(head, "HTTP/1.0 200 OK\r\nContent-Length: %u\r\n\r\n", body_n);
	stops_at = breaks && !(rand() % breaks) ? (uint32_t)rand() % body_n : ~0u;
}
err_t tcp_write(struct tcp_pcb *p, const void *d, u16_t n, int flags)
{
	(void)p; (void)n; (void)flags;
	char path[64] = "";
	sscanf(d, "GET %63s", path);
	serve(path);
	return ERR_OK;
}

/* The stick: what comes while nobody looks for 0.4 s is lost, and asked for anew */
static uint64_t seen;
static uint32_t stick_got;
static bool stick_open;
bool stick_start(void) { stick_open = false; fake_us += stick == NO_SIDKICK ? 1300000 : 100000; return stick != NO_SIDKICK; }
void stick_off(void) { stick_open = false; }
void stick_ask(const char *path)
{
	CHECK(stick != NO_SIDKICK, "asks the stick without a SIDKick");
	if (stick == FULL) serve(path);
	stick_open = true;
	stick_got = 0;
	seen = fake_us + 2500000;
}
uint32_t stick_size(void) { return stick == FULL && fake_us >= seen - 20000 && stick_got ? body_n : 0; }
enum stick_look stick_look(uint32_t most, void (*take)(uint32_t at, const uint8_t *d, uint32_t n))
{
	CHECK(stick_open, "looks without having asked");
	if (fake_us < seen) return STICK_COMES;
	if (stick != FULL) return stick == EMPTY ? STICK_NOT_THERE : STICK_NO_STICK;
	if (stick_got >= stops_at) return STICK_NO_STICK;
	uint32_t n = (uint32_t)((fake_us - seen) * 290 / 1000);
	seen = fake_us;
	if (n > 0x20000) return STICK_COMES;
	if (n > most) n = most;
	if (n > body_n - stick_got) n = body_n - stick_got;
	if (n) take(stick_got, body + stick_got, n);
	stick_got += n;
	return STICK_COMES;
}
void cyw43_arch_poll(void)
{
	static uint8_t some[1460];
	fake_us += 100;
	if (!the_pcb.used || !connected_f) return;
	if (!on[host] || (body && given >= stops_at)) { the_pcb.used = false; connected_f = NULL; err_f(NULL, ERR_CONN); return; }
	if (!body) { connected_f(NULL, &the_pcb, ERR_OK); return; }
	struct pbuf b = {NULL, some, 0, 0};
	if (head_n) {
		memcpy(some, head, head_n);
		b.len = (u16_t)head_n;
		head_n = 0;
	} else {
		uint32_t n = body_n - given;
		if (!n) { recv_f(NULL, &the_pcb, NULL, ERR_OK); return; }
		if (n > sizeof some) n = sizeof some;
		if (n > window) return;
		memcpy(some, body + given, n);
		given += n;
		b.len = (u16_t)n;
	}
	b.tot_len = b.len;
	window -= b.len;
	recv_f(NULL, &the_pcb, &b, ERR_OK);
}

/* ---- One start of the Pico, restarts and all: what runs then ("" the USB drive, NULL it still tries) */
static int cuts;
static const char *power_on(bool cut)
{
	for (int i = 0; i < 12; i++) {
		int how;
		cut_in = cut && !(rand() % 2) ? 1 + rand() % (rand() % 2 ? 20 : 9000) : 0;
		const unsigned luck = (unsigned)rand();
		fflush(stdout);
		const pid_t p = fork();
		if (!p) { srand(luck); loader(); leave(1); }
		waitpid(p, &how, 0);
		CHECK(WIFEXITED(how) && WEXITSTATUS(how) >= STARTED, "it crashed");
		switch (WEXITSTATUS(how)) {
		case AGAIN: continue;
		case CUT: memset(powman_hw, 0, sizeof *powman_hw); cuts++; continue;
		case USB: return "";
		case STUCK: memset(powman_hw, 0, sizeof *powman_hw); return NULL;
		}
		for (int k = 0; k < N; k++) if (!memcmp(fake_flash + shared->at, images[k].d, images[k].size)) {
			CHECK((shared->at == BOOT_KART_AT) == (strcmp(images[k].name, "CLOCK") && fits(&images[k])), "%s at %x", images[k].name, shared->at);
			return images[k].name;
		}
		CHECK(false, "a part of a program starts, at %x", shared->at);
	}
	CHECK(cut, "it restarts for ever");
	return NULL;
}
static void usb(const char *name)               /* as make load: the record erased */
{
	const struct image *m = find(name);
	memset(fake_flash + BOOT_RECORD_AT, 0xFF, 0x1000);
	memcpy(fake_flash + (strcmp(name, "CLOCK") ? BOOT_KART_AT : BOOT_CLOCK_AT), m->d, m->size);
}
static void note(const char *name)              /* boot_into_name() without its restart */
{
	char n[8] = "";
	memcpy(n, name, strlen(name));
	boot_note(BOOT_GAME);
	memcpy(&BOOT_CALLED(0), n, 4);
	memcpy(&BOOT_CALLED(1), n + 4, 4);
}
#define RUNS(name) do { const char *r = power_on(false); CHECK(r && !strcmp(r, name), "%s runs, not %s", r ? *r ? r : "the USB drive" : "nothing", name); } while (0)

int main(int argc, char **argv)
{
	int ran = 0, came = 0, waits = 0;

	srand(argc > 1 ? (unsigned)atoi(argv[1]) : 1);
	mmap(fake_flash, FLASH, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	shared = mmap(NULL, sizeof *shared, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	powman_hw = &shared->regs;
	for (int i = 0; i < N; i++) make(&images[i]);
	memset(fake_flash, 0xFF, FLASH);
	char name[BOOT_NAME], title[BOOT_TITLE];
	for (int i = 0; i < N; i++) {
		program_name(images[i].d, images[i].size, name);
		program_title(images[i].d, images[i].size, title);
		CHECK(!strcmp(name, images[i].name) && !strcmp(title, images[i].title), "%s is called %s, %s", images[i].name, name, title);
	}

	/* the plain ways, each once */
	RUNS("");                                                       /* an empty flash */
	usb("CLOCK");
	RUNS("CLOCK");
	boot_note(BOOT_GAME); RUNS("CLOCK");                            /* no game there */
	usb("KART");
	RUNS("CLOCK");
	note("KART"); RUNS("KART");
	RUNS("CLOCK");                                                  /* the note counts once */
	boot_note(BOOT_GAME); RUNS("KART");                             /* it crashed */
	for (unsigned old = 1; old <= 6; old++) { if (old == 2) continue; boot_note(old); RUNS("KART"); }        /* by a game built before */
	boot_note(BOOT_CLOCK); RUNS("CLOCK");
	note("CLOCK"); RUNS("CLOCK");
	note("JACK"); RUNS("CLOCK");                                    /* no server */
	CHECK(BOOT_FAILED == BOOT_NO_WIFI, "why: %u", BOOT_FAILED);
	wifi = true;
	note("JACK"); RUNS("CLOCK");
	CHECK(BOOT_FAILED == BOOT_NO_SERVER, "why: %u", BOOT_FAILED);
	on[0] = true;
	note("NOTHERE"); RUNS("CLOCK");
	CHECK(BOOT_FAILED == BOOT_NO_FILE, "why: %u", BOOT_FAILED);
	note("TOOLARGE"); RUNS("CLOCK");
	CHECK(BOOT_FAILED == BOOT_TOO_LARGE, "why: %u", BOOT_FAILED);
	note("JACK"); RUNS("JACK");                                     /* the largest that fits */
	CHECK(!strcmp(shared->title, "JACK IN THE DARK"), "%s", shared->title);
	note("NEWGAME8"); RUNS("NEWGAME8");                             /* eight letters, nobody has heard of it */
	CHECK(!strcmp(shared->title, "NEWGAME8"), "%s", shared->title);
	find("CLOCK")->there = false;
	note("DOOM"); RUNS("CLOCK");                                    /* no way back */
	find("CLOCK")->there = true;
	note("HUGE"); RUNS("HUGE");                                     /* one byte more than fits */
	RUNS("HUGE");                                                   /* it stays */
	boot_note(BOOT_CLOCK); RUNS("CLOCK");
	boot_note(BOOT_GAME); RUNS("CLOCK");                            /* the game went with it */
	boot_note(BOOT_WHOLE); RUNS("DOOM");                            /* by a clock built before */
	put(fake_flash, BOOT_RECORD_AT + 4, ~0u); put(fake_flash, BOOT_RECORD_AT + 8, ~0u);     /* and its loader's record */
	RUNS("DOOM");
	boot_note(BOOT_WHOLE); RUNS("DOOM");
	note("KART"); RUNS("KART");                                     /* by way of the clock */
	RUNS("CLOCK");

	/* the stick: alone, and before the others */
	wifi = false;
	stick = FULL;
	note("DOOM"); RUNS("DOOM");
	note("CLOCK"); RUNS("CLOCK");
	note("JACK"); RUNS("JACK");
	note("NOTHERE"); RUNS("CLOCK");
	CHECK(BOOT_FAILED == BOOT_NO_WIFI || BOOT_FAILED == BOOT_NO_FILE, "why: %u", BOOT_FAILED);
	wifi = true;
	stick = EMPTY;
	note("KART"); RUNS("KART");
	stick = NO_STICK;
	note("DOOM"); RUNS("DOOM");
	stick = FULL;
	settings.server[0] = 0;                                         /* nobody else */
	note("CLOCK"); RUNS("CLOCK");
	note("NOTHERE"); RUNS("CLOCK");
	CHECK(BOOT_FAILED == BOOT_NO_FILE, "why: %u", BOOT_FAILED);
	strcpy(settings.server, "mac:8766");

	/* and all of it at random */
	for (round_no = 1; round_no <= ROUNDS; round_no++) {
		const char *const want = images[rand() % (N - 1)].name;
		const bool calm = !(rand() % 3);
		if (!(rand() % 8)) { usb("CLOCK"); if (rand() % 2) usb("KART"); }
		stick = rand() % 4;
		wifi = (calm && stick != FULL) || rand() % 6;
		on[0] = (calm && stick != FULL) || rand() % 3;
		on[1] = rand() % 2;
		breaks = calm ? 0 : rand() % 3 ? 1 + rand() % 6 : 0;
		memset(powman_hw, 0, sizeof *powman_hw);
		note(want);
		if (on[1]) BOOT_FROM = 2;
		const char *r = power_on(!calm);
		if (calm) {
			const bool begun = !r || strcmp(r, want);
			if (begun) { note(want); r = power_on(false); }         /* it went on with what was begun first */
			CHECK(r && !strcmp(r, want), "%s runs, not %s", r ? r : "nothing", want);
			came++;
		} else if (!r) waits++;
		else ran++;
		CHECK(!r || *r, "nothing left but the USB drive");
	}
	printf("boot loader: %d times what was wanted, %d times it or the one before, %d times still trying, %d power cuts: ok\n", came, ran, waits, cuts);
	return 0;
}
