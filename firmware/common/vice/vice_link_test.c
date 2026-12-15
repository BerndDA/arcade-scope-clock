/* Host test of the VICE link (make check): VICE's stream with made-up time, as VICE sends it */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vice_link.h"

#define OUT_HZ 986842u

struct ev {
	uint32_t due, out;   /* when it is to be played, when it was handed out */
	uint8_t reg, val;
};
static struct ev evs[500000];
static int n_ev, resets, models, last_model;
static char said[128];
static uint32_t now;

static void o_write(uint32_t due, uint8_t reg, uint8_t val) { evs[n_ev++] = (struct ev){due, now, reg, val}; }
static void o_reset(void) { resets++; }
static void o_model(bool m) { models++; last_model = m; }
static void o_say(const char *t) { snprintf(said, sizeof said, "%s", t); }
static const struct vl_ops ops = {o_write, o_reset, o_model, o_say};

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void rec(uint8_t op, uint32_t arg)
{
	uint8_t b[4] = {op, (uint8_t)arg, (uint8_t)(arg >> 8), (uint8_t)(arg >> 16)};
	vl_rx(b, 4, now);
}
static void wr(uint8_t reg, uint8_t val, uint32_t dt) { rec(reg, val | dt << 8); }

static void hello(uint32_t hz)
{
	uint8_t ff[8];
	memset(ff, 0xFF, sizeof ff);
	vl_rx(ff, 8, now);
	vl_rx((const uint8_t *)"SIDB", 4, now);
	rec(VL_HELLO, VL_PROTOCOL);
	rec(VL_RESET, 0);
	rec(VL_CLOCK, hz);
	rec(VL_LATENCY, 40000);
	rec(VL_MODEL, 1);
}

static void begin(uint32_t start)
{
	static struct vl_write queue[8192];
	vl_init(&ops, OUT_HZ, 5000, queue, 8192);
	n_ev = resets = models = 0;
	now = start;
}

/* VICE for `seconds`: a write to $D418 every `every` cycles, a record every ms, all in bursts of
 * burst_us; its clock ppm fast. Returns the jumps after the first second. */
static uint32_t run(int seconds, uint32_t every, int burst_us, double ppm, uint32_t hz)
{
	double cyc_per_us = hz * (1 + ppm * 1e-6) / 1e6;
	uint64_t cyc = 0, next_w = 0, next_t = 0, last = 0, t = 0;
	uint32_t jumps = 0;
	struct vl_stats st;

	vl_get_stats(&st, true);
	for (int us = 0; us < seconds * 1000000; us += 250) {
		if (us % burst_us == 0) {
			cyc = (uint64_t)((us + burst_us) * cyc_per_us);
			while ((t = next_w < next_t ? next_w : next_t) < cyc) {
				if (next_w <= next_t) {
					wr(0x18, (uint8_t)(next_w / every & 15), (uint32_t)(t - last));
					next_w += every;
				} else {
					rec(VL_WAIT, (uint32_t)(t - last));
					next_t += hz / 1000;
				}
				last = t;
			}
		}
		vl_poll(now);
		now += 250;
		if (us == 1000000) vl_get_stats(&st, true);
	}
	vl_get_stats(&st, true);
	jumps = st.late + st.early;
	return jumps;
}

/* The writes' spacing from event `from`: the worst error against `us` */
static double spacing(int from, double us)
{
	double worst = 0;
	for (int i = from + 1; i < n_ev; i++) {
		double e = (double)(int32_t)(evs[i].due - evs[i - 1].due) - us;
		if (e < 0) e = -e;
		if (e > worst) worst = e;
	}
	return worst;
}

int main(void)
{
	/* Nothing without a start; a log reader's keys don't matter */
	begin(5);
	vl_rx((const uint8_t *)"\x03qSISID", 7, now);
	CHECK(!vl_active(), "active on junk");
	vl_rx((const uint8_t *)"SSIDB", 5, now);
	CHECK(vl_active(), "no start found");

	/* A new start in the middle of a record */
	for (int cut = 0; cut < 4; cut++) {
		begin(1000);
		hello(985248);
		vl_rx((const uint8_t *)"\x05\x10\x00", cut, now);
		said[0] = 0;
		hello(985248);
		CHECK(vl_active() && strstr(said, "hello"), "restart after %d bytes", cut);
		CHECK(models == 2 && last_model == 1, "model %d %d", models, last_model);
	}
	rec(VL_END, 0);
	CHECK(!vl_active(), "active after the end");
	begin(0);
	vl_rx((const uint8_t *)"SIDB", 4, now);
	rec(VL_HELLO, 99);
	CHECK(!vl_active() && strstr(said, "protocol"), "a wrong protocol was taken");

	/* The time of each write, also across the 32-bit us wrap */
	begin(0xFFFFF000u);
	hello(1000000);
	wr(0x04, 0x41, 0);
	wr(0x05, 0x22, 4);
	rec(VL_WAIT, 30000);
	wr(0x06, 0x33, 100);
	now += 39000;
	vl_poll(now);
	CHECK(n_ev == 2 && evs[0].due == 0xFFFFF000u + 40000 && evs[1].due == evs[0].due + 4, "first writes: %d", n_ev);
	now += 30000;
	vl_poll(now);
	CHECK(n_ev == 3 && evs[2].due == evs[1].due + 30100, "after a wait");

	/* Frequencies scaled, both halves in step; NTSC is 3.6 % off */
	begin(0);
	hello(1022730);
	wr(0x07, 0x00, 0);
	wr(0x08, 0x20, 4);
	wr(0x07, 0xFF, 4);
	wr(0x0F, 0xFF, 4);
	wr(0x0E, 0xFF, 4);
	now += 60000;
	vl_poll(now);
	uint8_t r[32] = {0};
	for (int i = 0; i < n_ev; i++) r[evs[i].reg] = evs[i].val;
	uint32_t f2 = r[7] | r[8] << 8, want = (uint32_t)(0x20FF * 1022730.0 / OUT_HZ + 0.5);
	CHECK(f2 == want, "frequency %04x, not %04x", f2, want);
	CHECK(r[14] == 0xFF && r[15] == 0xFF, "the highest frequency isn't held: %02x%02x", r[15], r[14]);

	/* Bursts as VICE's audio buffers make them, its clock off either way: no jumps, even spacing */
	static const struct { int burst; double ppm; uint32_t every, hz; int seconds; } cases[] = {
		{1000, 0, 125, 985248, 30}, {12000, 200, 123, 985248, 30}, {20000, -200, 123, 985248, 30},
		{23000, 50, 23, 985248, 6}, {20000, 0, 100, 1022730, 30},
		{10000, -700, 985, 985248, 120}, {10000, 700, 985, 985248, 400},   /* more than the latency in all */
	};
	for (unsigned k = 0; k < sizeof cases / sizeof *cases; k++) {
		begin(1u << 31);
		hello(cases[k].hz);
		uint32_t jumps = run(cases[k].seconds, cases[k].every, cases[k].burst, cases[k].ppm, cases[k].hz);
		double us = cases[k].every * 1e6 / cases[k].hz, worst = spacing(n_ev / 4, us);
		CHECK(jumps == 0, "burst %d us, %g ppm: %u jumps", cases[k].burst, cases[k].ppm, jumps);
		CHECK(worst < 4, "burst %d us, %g ppm: spacing off by %.1f us", cases[k].burst, cases[k].ppm, worst);
		for (int i = 0; i < n_ev; i++) {
			if ((int32_t)(evs[i].due - evs[i].out) < 0) {
				CHECK(0, "handed out too late");
				break;
			}
		}
	}

	/* A pause: silent after 0.5 s, then on as if nothing had been, and not counted as late */
	begin(0);
	hello(985248);
	run(2, 985, 10000, 0, 985248);
	now += 60000;
	vl_poll(now);
	int before = n_ev;
	struct vl_stats st;
	vl_get_stats(&st, true);
	for (int i = 0; i < 1000; i++, now += 1000) vl_poll(now);
	CHECK(n_ev == before + 1 && evs[before].reg == 0x18 && evs[before].val == 0, "not muted: %d", n_ev - before);
	rec(VL_WAIT, 985);
	CHECK(n_ev == before + 2 && evs[before + 1].val == evs[before - 1].val, "the volume isn't back");
	wr(0x18, 7, 100);
	vl_get_stats(&st, true);
	CHECK(st.late == 0, "a pause counts as late");

	/* Far ahead (VICE faster than time): the queue moves too and stays in order */
	begin(0);
	hello(985248);
	for (int i = 0; i < 400; i++) wr(0x18, (uint8_t)(i & 15), 985);
	vl_get_stats(&st, false);
	CHECK(st.early >= 1, "no jump back");
	for (int i = 0; i < 500; i++, now += 1000) vl_poll(now);
	CHECK(n_ev == 400, "lost writes: %d", n_ev);
	for (int i = 1; i < n_ev; i++)
		if ((int32_t)(evs[i].due - evs[i - 1].due) < 0) { CHECK(0, "out of order"); break; }

	/* Full: no room for more, nothing lost */
	begin(0);
	hello(985248);
	int sent = 0;
	while (vl_room() >= 4) { wr(0x18, (uint8_t)sent, 0); sent++; }
	CHECK(sent > 4000, "room for %d writes only", sent);
	now += 100000;
	vl_poll(now);
	CHECK(n_ev == sent, "%d of %d writes", n_ev, sent);

	vl_disconnect();
	CHECK(!vl_active(), "active without a port");
	printf(fails ? "%d failures\n" : "vice_link: all checks passed\n", fails);
	return fails != 0;
}
