/*
 * Host check of the C64 layer: loads .sid files, runs init and 500 play calls
 * (10 s at 50 Hz) and reports what came out on the SID bus.
 *   sid_test file.sid ...      one line per file
 *   sid_test -v file.sid       also dump the first frames' writes
 */
#include "../src/c64.h"

#include <stdio.h>
#include <string.h>

static uint8_t buf[0x7c + 2 + 0x10000];
static unsigned writes, gate_on, max_cycle, verbose;
static uint8_t vol;

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle)
{
	writes++;
	if (cycle > max_cycle) {
		max_cycle = cycle;
	}
	if ((reg == 4 || reg == 11 || reg == 18) && (val & 1)) {
		gate_on++;
	}
	if (reg == 0x18) {
		vol = val & 15;
	}
	if (verbose) {
		printf("  @%5u $D4%02X = $%02X\n", cycle, reg, val);
	}
}

int main(int argc, char **argv)
{
	int i = 1, bad = 0;

	if (argc > 1 && strcmp(argv[1], "-v") == 0) {
		verbose = 1;
		i++;
	}
	for (; i < argc; i++) {
		struct sid_tune t;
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
		writes = gate_on = max_cycle = 0;
		vol = 0;
		memcpy(c64_reset() + t.load, buf + t.data_offset, t.data_len);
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
		int ok = !err && !play_err && gate_on > 0 && vol > 0;
		bad += !ok;
		printf("%s %s: %s %s by %s, $%04X-$%04X init $%04X play $%04X, %s, period %u, "
		       "init %d (%u w), %u writes, %u gates, vol %u, play err %d, max cycle %u\n",
		       ok ? "OK  " : "BAD ", argv[i], t.rsid ? "RSID" : "PSID", t.name, t.author,
		       t.load, t.load + t.data_len - 1, t.init, t.play, c64_mode_name(),
		       c64_period_cycles(), err, init_writes, writes, gate_on, vol, play_err,
		       max_cycle);
	}
	return bad ? 1 : 0;
}
