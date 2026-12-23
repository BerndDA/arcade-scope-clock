/* The whole way on the Mac: `player rom.sfc theirs.bin FRAMES [out.pcm]`: the game in our console, the clock's end
 * (../kart/src/sound_snes.c), the bus with its times, player.c; beside it the sound chip told directly.
 * In the middle the clock is silent for 5 s and tells all again; near the end the player is held up for 50 ms; then
 * the clock stops, and somebody plays a SID */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "game.h"
#include "player.h"
#include "sound.h"

#define FRAME_US 16639u
#define CLOCK_LEAD 20000u
#define QUEUE 2048              /* the clock's */

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
static struct console con;
static struct player player;
static uint8_t far_ram[0x10000], direct_ram[0x10000];
static struct schip direct;
static struct { uint32_t due; uint8_t adr, val; } q[QUEUE];
static uint32_t head, tail, most_queued, dropped, bus_free, late_most, now, seen_to, backwards, last_due;
static uint32_t frame_us, frame_t, jumps, samples, last_at, silent_from;
static bool playing, begun;
static int16_t *a, *b;
static uint32_t total;

static uint32_t seed = 7;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static uint32_t sample(uint32_t us) { return (uint32_t)((uint64_t)us * 32 / 1000); }

static void queue(uint32_t us, uint8_t adr, uint8_t val)
{
	if ((int32_t)(us - last_due) < 0) backwards++;
	last_due = us;
	if (tail - head >= QUEUE) { dropped++; return; }
	q[tail % QUEUE].due = us; q[tail % QUEUE].adr = adr; q[tail % QUEUE].val = val;
	tail++;
	if (tail - head > most_queued) most_queued = tail - head;
}
/* The bus: a write takes 5 us */
static bool take(struct bus_write *w)
{
	if (head == tail) return false;
	const uint32_t due = q[head % QUEUE].due, at = (int32_t)(due - bus_free) > 0 ? due : bus_free;
	if ((int32_t)(at - seen_to) > 0) return false;
	if (at - due > late_most) late_most = at - due;
	*w = (struct bus_write){ at, q[head % QUEUE].adr, q[head % QUEUE].val };
	bus_free = at + 5;
	head++;
	return true;
}
static void put(uint32_t at, int16_t l, int16_t r)
{
	if (begun && at != last_at + 1) jumps++;
	begun = true;
	last_at = at;
	samples++;
	if (at < total) { b[2 * at] = l; b[2 * at + 1] = r; }
}

static uint32_t direct_n;
static void direct_to(uint32_t s)
{
	if (s <= direct_n || s > total) return;
	schip_run(&direct, a + 2 * direct_n, (int)(s - direct_n));
	if (!playing) memset(a + 2 * direct_n, 0, 4 * (s - direct_n));
	direct_n = s;
}
static void (*snes)(struct console *, uint32_t, uint8_t, uint8_t);
static void written(struct console *c, uint32_t t, uint8_t adr, uint8_t val)
{
	const uint32_t us = frame_us + CLOCK_LEAD + (uint32_t)((int32_t)(t - frame_t) * (int32_t)FRAME_US / 534);
	direct_to(sample(us) + PLAYER_LEAD);
	schip_write(&direct, adr, val);
	snes(c, t, adr, val);
}

static uint32_t events, stall_at;
static void player_to(uint32_t us)
{
	while ((int32_t)(us - now) > 0) {
		enum slink_event e;
		now += 20 + rnd() % 300;
		if (stall_at && now > stall_at) { now += 50000; stall_at = 0; }
		seen_to = now + rnd() % 20;     /* a write may come while we look */
		player_run(&player, now, sample(now), &e);
		events += e != SLINK_NONE;
	}
}

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb"), *g = fopen(argv[2], "rb");
	const int n = atoi(argv[3]), off = n / 2, on = off + 300;
	if (!f || !g || fread(rom, 1, 0x80000, f) != 0x80000 || fread(ipl, 1, 64, g) != 64) return 2;
	total = (uint32_t)(n + 400) * 534;
	a = calloc(total, 4); b = calloc(total, 4);
	con.rom = rom; con.ram = ram; con.vram = vram; con.aram = aram;
	now = 1000;
	player_start(&player, far_ram, take, put, sample(now));
	player.stereo = true;
	schip_reset(&direct, direct_ram);
	con_reset(&con, ipl);
	sound_start(&con, queue);
	snes = con_dsp;
	con_dsp = written;
	frame_us = 5000;
	int fail = 0;
	static uint8_t had[0x10000];
	for (int i = 1; i <= n; i++) {
		const bool play = i < off || i >= on;
		frame_t = con_dsp_time(&con);
		sound_frame(&con, frame_us + CLOCK_LEAD, play);
		if (play != playing) { direct_to(sample(frame_us + CLOCK_LEAD) + PLAYER_LEAD); playing = play; }
		if (i == n - 400) stall_at = frame_us;
		con_frame(&con, keys(i));
		sound_end(&con);
		for (uint32_t k = 0; k < 0x10000; k++) if ((k & 0xFFC0) != 0xFFC0 && had[k] != aram[k]) direct_ram[k] = had[k] = aram[k];   /* (its echo writes there, too) */
		frame_us += FRAME_US;
		player_to(frame_us);
	}
	direct_to(sample(frame_us + CLOCK_LEAD) + PLAYER_LEAD);
	/* as loud, 20 ms by 20 ms; and the same wave: how alike without and with a shift */
	const uint32_t end = sample(frame_us);
	int blocks = 0, differ = 0, after = 0;
	double ab[7] = { 0 }, aa = 0, bb = 0;
	const uint32_t back = sample(5000 + CLOCK_LEAD + (uint32_t)on * FRAME_US);
	uint32_t healed = back;
	for (uint32_t s = 16; s + 656 < end; s += 640) {
		double p = 0, r = 0;
		for (uint32_t k = 2 * s; k < 2 * (s + 640); k++) {
			p += a[k] * (double)a[k]; r += b[k] * (double)b[k];
			for (int d = -3; d <= 3; d++) ab[d + 3] += a[k] * (double)b[(int)k + 2 * d];
		}
		aa += p; bb += r;
		p = sqrt(p / 1280); r = sqrt(r / 1280);
		if (p < 30 && r < 30) continue;
		blocks++;
		if (fabs(p - r) > 60 && (p > 1.25 * r || r > 1.25 * p)) { differ++; if (s > back) { healed = s; after += s > back + 48000; } }
	}
	int best = 0;
	for (int d = 1; d < 7; d++) if (ab[d] > ab[best]) best = d;
	const double alike = ab[best] / sqrt(aa * bb + 1);
	printf("player: %u samples, %d of %d parts louder or quieter (from 1.5 s after the silence %d, the last %.1f s after it), the same wave to %.3f, %d samples late; "
		"queue %u at most, %u dropped, bus %u us late at most; %u jumps, %u late\n",
		samples, differ, blocks, after, (healed - back) / 32000.0, alike, best - 3, most_queued, dropped, late_most, jumps, player.late);
#define MUST(x) do { if (!(x)) { printf("  wrong: %s\n", #x); fail = 1; } } while (0)
	MUST(blocks > 1000); MUST(after * 25 <= blocks);    /* (loops struck again stand differently to each other) */
	MUST(differ * 25 <= blocks); MUST(alike > 0.8); MUST(best >= 2 && best <= 4);
	MUST(!dropped); MUST(!backwards); MUST(player.rx.gaps == 1); MUST(player.late == 1 && jumps == 1);
	MUST(player.on && !events);
	if (argc > 4) { FILE *o = fopen(argv[4], "wb"); fwrite(b, 4, end, o); fclose(o); }

	/* the clock is gone: silent after 0.4 s. All it said has arrived */
	player_to(frame_us + CLOCK_LEAD + 450000);
	for (int k = 0; k < 128; k++) MUST(k == 0x4C || k == 0x7C || player.chip.reg[k] == con.dsp[k]);
	silent_from = last_at + 1;
	player_to(now + 500000);
	int32_t loudest = 0;
	for (uint32_t k = 2 * silent_from; k < 2 * last_at; k++) if (abs(b[k]) > loudest) loudest = abs(b[k]);
	MUST(loudest == 0); MUST(player.fade == 0);
	/* a SID is played: its registers in order and at random; never ours */
	last_due = now; head = tail;
	bool was_on = false;
	silent_from = last_at + 1;
	for (int i = 0; i < 100; i++) {
		for (uint32_t k = 0; k < 25; k++) queue(now + 100 + k * 10, i & 1 ? (uint8_t)k : rnd() % 25, (uint8_t)rnd());
		player_to(now + 20000);
		if (i > 3) was_on |= player.on;
	}
	loudest = 0;
	for (uint32_t k = 2 * (silent_from + 6400); k < 2 * last_at && k < 2 * total; k++) if (abs(b[k]) > loudest) loudest = abs(b[k]);
	MUST(!was_on); MUST(loudest == 0); MUST(!events);
	/* and the word that leads back to it */
	queue(now + 100, 0x1F, 0xFC); queue(now + 110, 0x1F, 0xF9);
	player_to(now + 5000);
	MUST(events == 1);
	return fail;
}
