/*
 * Host check of the C64 layer: loads .sid files, runs init and 500 play calls
 * (10 s at 50 Hz) and reports what came out on the SID bus.
 *   sid_test file.sid ...      one line per file
 *   sid_test -v file.sid       also dump the first frames' writes
 * Built with -DC64_PAGED it runs the paged RAM (pages from malloc, no limit)
 * and also prints how many pages a tune used. The hash covers every write
 * with its cycle, so the two builds can be compared tune by tune.
 */
#include "../c64.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *current_file;

/* A stuck emulation must not stall a sweep: report it and go on */
static void on_alarm(int sig)
{
	char msg[600];
	int n = snprintf(msg, sizeof(msg), "HANG %s: still running after 20 s\n", current_file);

	(void)sig;
	write(1, msg, n > 0 && n < (int)sizeof(msg) ? n : 0);
	_exit(3);
}

static uint8_t buf[0x7c + 2 + 0x10000];
static unsigned writes, gate_on, max_cycle, verbose, vol_writes;
static uint8_t vol;
static uint32_t hash;

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle)
{
	uint32_t w = (uint32_t)reg << 24 ^ (uint32_t)val << 16 ^ cycle;

	for (int i = 0; i < 4; i++) {   /* FNV-1a */
		hash = (hash ^ (w >> (8 * i) & 0xff)) * 16777619u;
	}
	writes++;
	if (cycle > max_cycle) {
		max_cycle = cycle;
	}
	if ((reg == 4 || reg == 11 || reg == 18) && (val & 1)) {
		gate_on++;
	}
	if (reg == 0x18) {
		vol_writes++;
		vol = val & 15;
	}
	if (verbose) {
		printf("  @%5u $D4%02X = $%02X\n", cycle, reg, val);
	}
}

#ifdef C64_PAGED
static uint8_t *page_alloc(void)
{
	return malloc(256);
}

static void page_release(uint8_t *p)
{
	free(p);
}
#endif

int main(int argc, char **argv)
{
	int i = 1, bad = 0;

	if (argc > 1 && strcmp(argv[1], "-v") == 0) {
		verbose = 1;
		i++;
	}
#ifdef C64_PAGED
	c64_set_pager(page_alloc, page_release);
#endif
	signal(SIGALRM, on_alarm);
	setvbuf(stdout, NULL, _IOLBF, 0);
	for (; i < argc; i++) {
		struct sid_tune t;

		current_file = argv[i];
		alarm(20);
		FILE *f = fopen(argv[i], "rb");
		size_t n = f ? fread(buf, 1, sizeof(buf), f) : 0;
		int err, play_err = 0, frames;

		if (f) {
			fclose(f);
		}
		err = sid_parse(buf, n, n, &t);
		if (err) {
			printf("SKIP %s: %s\n", argv[i], sid_strerror(err));
			continue;
		}
		writes = gate_on = max_cycle = vol_writes = 0;
		vol = 0;
		hash = 2166136261u;
		c64_reset();
		c64_load(t.load, buf + t.data_offset, t.data_len);
		err = c64_start(&t, t.start_song);
		unsigned init_writes = writes;
		for (frames = 0; frames < 500; frames++) {
			if (verbose && frames == 3) {
				verbose = 0;
			}
			if (c64_play()) {
				play_err++;
			}
		}
		/* Sound: gates with some volume, or samples through the volume register */
		int ok = !err && !play_err && ((gate_on > 0 && vol > 0) || vol_writes > 5000);
		bad += !ok;
		printf("%s %s: %s %s by %s, $%04X-$%04X init $%04X play $%04X, %s, period %u, "
		       "init %d (%u w), %u writes, %u gates, vol %u (%u writes), play err %d, max cycle %u, hash %08x",
		       ok ? "OK  " : "BAD ", argv[i], t.rsid ? "RSID" : "PSID", t.name, t.author,
		       t.load, t.load + t.data_len - 1, t.init, t.play, c64_mode_name(),
		       c64_period_cycles(), err, init_writes, writes, gate_on, vol, vol_writes, play_err,
		       max_cycle, hash);
#ifdef C64_PAGED
		printf(", pages %d%s", c64_pages_used(), c64_pages_short() ? " SHORT" : "");
#endif
		printf("\n");
	}
	return bad ? 1 : 0;
}
