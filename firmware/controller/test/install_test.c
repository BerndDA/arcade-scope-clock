/* A game from the server into the flash (src/system/install.c): the flash as a model that only a sector's erase sets back
 * to ones, a server whose connection breaks, damaged files, and power cuts at every kind of write. There is always the old
 * game, the new one, or none: never a part of one that would start */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "beam.h"
#include "boot.h"
#include "crc32.h"
#include "fetch.h"
#include "install.h"
#include "hardware/structs/qmi.h"

#define CHECK(c, ...) do { if (!(c)) { printf("install_test: line %d, round %d: ", __LINE__, round_no); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)
#define WINDOW 11680u
#define MOST (BOOT_KART_END - BOOT_KART_AT)

uint8_t fake_flash[0x400000];
static struct fake_qmi qmi = {{{1, 2, 3}, {0, 0, 0}}};
struct fake_qmi *qmi_hw = &qmi;
static struct fake_powman powman;
struct fake_powman *powman_hw = &powman;
uint64_t fake_us;
static int round_no, cut_in;
static bool holding;
static jmp_buf power;

uint64_t time_us_64(void) { return fake_us; }
uint32_t save_and_disable_interrupts(void) { return 0; }
void restore_interrupts(uint32_t s) { (void)s; }
void watchdog_update(void) {}
void watchdog_reboot(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; }
void beam_hold(void) { CHECK(!holding, "held twice"); holding = true; }
void beam_hold_end(void) { holding = false; }

/* ---- the flash, a sector or a page at a time: the power may go between any two */
static void maybe_cut(void) { if (cut_in && !--cut_in) longjmp(power, 1); }
static void mine(uint32_t at, uint32_t n) { CHECK(holding && at >= BOOT_KART_AT && at + n <= BOOT_KART_END, "writes at %x", at); qmi.m[0].timing = 9; }
void flash_range_erase(uint32_t at, uint32_t n)
{
	mine(at, n);
	CHECK(!(at % FLASH_SECTOR_SIZE) && !(n % FLASH_SECTOR_SIZE), "erases %x, %x", at, n);
	for (uint32_t k = 0; k < n; k += FLASH_SECTOR_SIZE) { maybe_cut(); memset(fake_flash + at + k, 0xFF, FLASH_SECTOR_SIZE); }
}
void flash_range_program(uint32_t at, const uint8_t *d, uint32_t n)
{
	mine(at, n);
	CHECK(!(at % FLASH_PAGE_SIZE) && !(n % FLASH_PAGE_SIZE), "writes %x, %x", at, n);
	for (uint32_t k = 0; k < n; k++) { if (k % FLASH_PAGE_SIZE == 0) maybe_cut(); fake_flash[at + k] &= d[k]; }
}

/* ---- the server */
static uint8_t file[MOST];
static uint32_t file_n, says_n, breaks_at, given, used, ring_n;
static uint8_t *ring;
static enum fetch_state fs;
void fetch_stream(const char *url, uint8_t *to, uint32_t n) { (void)url; ring = to; ring_n = n; given = used = 0; fs = FETCH_BUSY; }
void fetch_used(uint32_t n) { used += n; CHECK(used <= given, "gives back too much"); }
uint32_t fetch_got(void) { return given; }
uint32_t fetch_size(void) { return given ? says_n : 0; }
const char *fetch_error(void) { return "it broke off"; }
void fetch_stop(void) { fs = FETCH_IDLE; }
enum fetch_state fetch_poll(void)
{
	if (fs != FETCH_BUSY) return fs;
	if (given >= breaks_at) return fs = FETCH_FAILED;
	uint32_t n = 1 + (uint32_t)rand() % WINDOW;
	if (ring_n - (given - used) < WINDOW) return fs;      /* the window is shut */
	if (n > file_n - given) n = file_n - given;
	for (; n; n--, given++) ring[given % ring_n] = file[given];
	if (given == file_n) fs = FETCH_DONE;
	return fs;
}
void busy_wait_us(uint64_t us) { fake_us += us; }
void sleep_us(uint64_t us) { fake_us += us; }

static uint32_t last_step, steps;
static void step(uint32_t done, uint32_t of)
{
	CHECK(!holding && of == file_n && (steps ? done > last_step : !done), "step %u after %u of %u", done, last_step, of);
	last_step = done;
	steps++;
}

static void make(uint8_t *f, uint32_t n)
{
	for (uint32_t i = 0; i < n; i++) f[i] = (uint8_t)(rand() >> 7);
	const uint32_t v[2] = {0x20082000, 0x10000101};
	memcpy(f, v, sizeof v);
}
int main(void)
{
	static uint8_t old[MOST], ram[INSTALL_RAM + 64];
	static int whole, none, kept, cuts;
	for (round_no = 0; round_no < 400; round_no++) {
		const uint32_t old_n = 0x120000 + (uint32_t)rand() % 0xC0000;
		make(old, old_n);
		memset(fake_flash, 0x55, sizeof fake_flash);
		memset(fake_flash + BOOT_KART_AT, 0xFF, MOST);
		memcpy(fake_flash + BOOT_KART_AT, old, old_n);
		file_n = says_n = round_no % 50 == 1 ? MOST : round_no % 50 == 2 ? 4096 + (uint32_t)rand() % 300 : 0x10000 + (uint32_t)rand() % (MOST - 0x10000);
		make(file, file_n);
		uint32_t crc = crc32(file, file_n);
		const int trouble = rand() % 5;      /* 0, 1: none; 2: it breaks off; 3: another file; 4: a power cut */
		breaks_at = trouble == 2 ? (uint32_t)rand() % file_n : ~0u;
		if (trouble == 3) { if (rand() & 1) crc ^= 1; else says_n++; }
		cut_in = trouble == 4 ? 1 + rand() % (rand() & 1 ? 40 : 8500) : 0;
		steps = 0;
		holding = false;
		memset(ram + INSTALL_RAM, 0xA5, 64);
		volatile int done = -1;
		if (!setjmp(power)) done = install_game("http://x/games/1", file_n, crc, ram, step);
		else cuts++;
		cut_in = 0;
		for (int i = 0; i < 64; i++) CHECK(ram[INSTALL_RAM + i] == 0xA5, "writes behind its memory");
		if (done >= 0) CHECK(qmi.m[0].timing == 1 || !steps, "the flash's timing");
		qmi.m[0].timing = 1;
		const uint8_t *g = fake_flash + BOOT_KART_AT;
		const bool new_there = !memcmp(g, file, file_n), old_there = !memcmp(g, old, old_n);
		if (trouble < 2) CHECK(done == 1 && new_there, "it doesn't come");
		if (done == 1) CHECK(new_there, "not what was sent");
		if (done == 1 && trouble != 4) CHECK(last_step == file_n, "the last step");
		if (boot_has(BOOT_KART_AT)) CHECK(new_there || old_there, "a part of a game would start");
		if (new_there) whole++; else if (old_there) kept++; else none++;
		for (uint32_t i = 0; i < sizeof fake_flash; i++) if ((i < BOOT_KART_AT || i >= BOOT_KART_END) && fake_flash[i] != 0x55) CHECK(false, "elsewhere, %x", i);
	}
	CHECK(whole > 120 && none > 60 && kept > 5 && cuts > 30, "%d whole, %d none, %d kept, %d cuts: too few of a kind", whole, none, kept, cuts);
	printf("install_test: ok (%d games whole, %d times none, %d times the old one, %d power cuts)\n", whole, none, kept, cuts);
	return 0;
}
