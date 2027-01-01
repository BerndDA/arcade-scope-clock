/*
 * The SIDKick pico as all the clock wants: the SID (sidplay.c) and the SNES' sound chip, songs and samples (player.c). It is one
 * of the two at a time, and changes when the clock says what starts the other firmware with two of them (#33): SNES to
 * $19-$1C, $FC, $F9 to $1F. It begins as the SID: the clock says the word again and again. Core 0 takes the bus' writes and the keys over USB, core 1 calculates the
 * sound (player.c). From the flash its USB is a host, for a stick with files for the clock (stick/stick.h). From the RAM
 * (make run) it has keys over USB instead: s how it goes since the last s, m one side or two, + and - the volume, b the
 * boot mode for picotool, ? who it is. From the flash it also plays trackers' songs from the stick by itself (tracker.h), and samples that
 * the clock sends (SFILE_DAC in ../../common/snes/sfile.h).
 */
#include <stdio.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

#include "back.h"
#include "bus.h"
#include "dac.h"
#include "fast.h"
#include "glow.h"
#include "led.h"
#include "pins.h"
#include "player.h"
#include "sidplay.h"
#ifdef FROM_RAM
#include "pico/unique_id.h"
#else
#include "stick.h"
#include "tracker.h"
#endif

static struct player player;
static struct sidplay sid;
static volatile bool is_sid = true;
static volatile uint32_t since;         /* when it became that; us */
static volatile uint32_t changes;
#define HANGS_MS 8000
#define WORD_MORE 8000                  /* us: the clock's $FC, $F9 so soon after the word are meant for a firmware from before it (sid_bus.c) */
#ifdef FROM_RAM
static uint8_t __attribute__((aligned(4))) ram[0x10000];
#else
/* The SNES' sound RAM is the end of the trackers' room: a song and the SNES never sound together. What one leaves there
 * the other doesn't read: the SNES begins with SLINK_RESET, which empties it, a song with a chip that is still (player.still) */
#define ram (tracker_room() + TRACKER_ROOM - 0x10000)
#endif
static volatile enum slink_event wanted;
static volatile uint32_t busy, most;    /* us */
static volatile uint32_t beats;          /* core 1 is at it */
static volatile bool begun;             /* core 1 takes the writes */
static volatile int loudest;            /* since the LED last looked */

static void __not_in_flash_func(put)(uint32_t at, int16_t left, int16_t right)
{
	static int32_t rest[2];
	const int l = glow_from_rest(&rest[0], left), r = glow_from_rest(&rest[1], right), m = l > r ? l : r;

	if (m > loudest) loudest = m;
	dac_put(at, left, right);
}

#ifdef FROM_RAM
static bool __not_in_flash_func(take)(struct bus_write *w) { return bus_take(w); }
#else
static volatile bool dac_dark;
/* The clock sends samples from now on, 0: no longer (core 1, or core 0 before a song) */
static void __not_in_flash_func(samples)(uint32_t rate, bool dark)
{
	dac_dark = dark;
	if (rate && rate != player.dac) tracker_stop();
	if (!rate && !get_core_num()) player.still = true;
	player.dac = rate;
}
static void loud(uint8_t v) { if (v <= SLINK_LOUDEST) player.rx.volume = v; }
static bool __not_in_flash_func(take)(struct bus_write *w)
{
	if (!bus_take(w)) return false;
	stick_hears(w->adr, w->val);
	return true;
}
#endif

static void as_snes(void)
{
	const uint8_t volume = sid.volume;

	dac_rate(PLAYER_RATE, 0);
	player_start(&player, ram, take, put, dac_played());
	player.rx.volume = volume;
#ifndef FROM_RAM
	player.rate = dac_rate;
	player.other = tracker_samples;
	player.other_on = tracker_on;
#endif
}
static void as_sid(void)
{
	sid.volume = player.rx.volume;
	dac_rate(SIDPLAY_RATE, 0);
	sidplay_start(&sid, time_us_32(), dac_played(), dac_hz256(SIDPLAY_RATE));
}
static void change(bool to_sid)
{
	for (uint32_t i = 0; i < DAC_RING; i++) dac_put(i, 0, 0);
	if (to_sid) as_sid();
	else as_snes();
	is_sid = to_sid;
	since = time_us_32();
	changes++;
}

static void sound(void)
{
	dac_start();
	sid.take = bus_take;            /* (no requests for the stick: a tune writes to their addresses) */
	sid.put = put;
	sid.volume = player.rx.volume = SLINK_LOUDEST;
	if (is_sid) as_sid();
	else as_snes();
	since = time_us_32();
	begun = true;
	for (;;) {
		enum slink_event e = SLINK_NONE;
		enum sidplay_event f = SIDPLAY_NONE;
		beats++;
		const uint32_t a = time_us_32();
		if (is_sid ? !sidplay_run(&sid, a, dac_played(), &f) : !player_run(&player, a, dac_played(), &e)) continue;
		const uint32_t took = time_us_32() - a;
		busy += took;
		if (took > most) most = took;
		if (e == SLINK_TO_BOOT) wanted = e;
		if (e == SLINK_TO_SID && a - since > WORD_MORE) change(true);
		if (f == SIDPLAY_TO_SNES) change(false);
		if (f == SIDPLAY_ANEW) wanted = SLINK_TO_SID;     /* the chip anew: the loader hears the rest of it */
	}
}

#ifdef FROM_RAM
static void stats(void)
{
	static uint32_t from, was_busy;
	const uint32_t now = time_us_32(), b = busy, part = (uint32_t)((uint64_t)(b - was_busy) * 1000 / (now - from + 1));
	const struct bus_stats s = bus_stats();

	if (is_sid) {
		printf("SID %s, volume %d%s%s | %u writes, lost %u, FIFO full %u | core 1 busy %u.%u %%, at once %u us at most, late %u | loudest %d\n", sid.is8580 ? "8580" : "6581", sid.volume,
			sid.samples ? ", samples" : "", sid.dark ? ", dark" : "", (unsigned)s.writes, (unsigned)s.lost, (unsigned)s.late, (unsigned)(part / 10), (unsigned)(part % 10), (unsigned)most, (unsigned)sid.late, (int)sid.peak);
		sid.peak = 0;
	} else printf("%s, volume %d, %s | %u writes, gaps %u, doubled %u, lost %u, FIFO full %u | core 1 busy %u.%u %%, at once %u us at most, late %u | loudest %d\n",
		player.on ? "SNES" : "silent", (int)player.volume, player.stereo ? "stereo" : "mono", (unsigned)s.writes, (unsigned)player.rx.gaps,
		(unsigned)player.rx.doubled, (unsigned)s.lost, (unsigned)s.late, (unsigned)(part / 10), (unsigned)(part % 10), (unsigned)most, (unsigned)player.late, (int)player.peak);
	from = now;
	was_busy = b;
	most = 0;
	player.peak = 0;
}
#endif

/* To the clock, for as long as it is there (../../common/snes/sback.h) */
static void tell(void)
{
	static uint32_t last, from, was_busy;
	static struct sback s;
	const uint32_t now = time_us_32(), b = busy;

	if (now - from >= 500000) {
		s.busy = (uint8_t)((uint64_t)(b - was_busy) * 100 / (now - from));
		from = now;
		was_busy = b;
	}
#ifndef FROM_RAM
	stick_load(s.busy, (uint8_t)player.late);
	if (stick_has_wire()) return;
#endif
	if (is_sid || !begun || now - last < SBACK_EVERY_US || !back_ready()) return;  /* (as the SID's own firmware, it says nothing as that) */
	last = now;
	const struct bus_stats bus = bus_stats();
	s.on = player.on;
	s.volume = player.rx.volume + 1;
#ifndef FROM_RAM
	s.more = s.fills = true;
	s.dac = player.dac != 0;
#endif
	s.up_ms = (now - since) / 1000;
	s.gaps = (uint16_t)player.rx.gaps;
	s.lost = (uint16_t)(bus.lost + bus.late);
	s.late = (uint16_t)player.late;
	back_send(&s);
}

static void glows(void)
{
	static struct glow glow;
	static uint32_t lit;
	uint32_t c;

	if (time_us_32() - lit < 1000000 / GLOW_HZ) return;
	const int m = loudest;
	loudest = 0;
	lit = time_us_32();
	c = glow_next(&glow, m);
	if (is_sid && sid.dark) c = 0;
#ifndef FROM_RAM
	else if (is_sid) {}
	else if (player.dac ? dac_dark : stick_dark()) c = 0;
	else stick_colour(&c);
#endif
	led_set(c);
}

static void __attribute__((noreturn)) to_boot(void)
{
	sleep_us(500);
	led_set(0);
	back_off();
	sleep_us(500);
	watchdog_disable();
	reset_usb_boot(0, 0);
	for (;;) tight_loop_contents();
}

#ifndef FROM_RAM
/* What can't wait for a file to end */
static void beside(void)
{
	static uint32_t last, resets, were, beat;

	if (beats != beat) { beat = beats; watchdog_update(); }
	glows();
	if (player.resets != resets || changes != were) { resets = player.resets; were = changes; stick_song_ends(); }
	if (wanted == SLINK_TO_BOOT) to_boot();
	if (wanted == SLINK_TO_SID) watchdog_reboot(0, 0, 0);
	wanted = SLINK_NONE;
	if (time_us_32() - last < 1000) return;
	last = time_us_32();
	tell();
}
#endif

int main(void)
{
	fast_start();
	/* what isn't ours stays an input */
	for (uint p = 0; p < 30; p++) { gpio_init(p); gpio_disable_pulls(p); }
	led_start();
#ifdef FROM_RAM
	stdio_init_all();
#endif
	bus_start();
	multicore_launch_core1(sound);
#ifndef FROM_RAM
	/* one of the cores hangs for so long: the loader starts the SIDKick's own firmware */
	watchdog_enable(HANGS_MS, false);
	stick_start(beside, samples, loud);
	for (;;) {
		stick_run();
		beside();
	}
#else
	for (;;) {
		const int c = getchar_timeout_us(1000);
		tell();
		glows();
		if (c == 's') stats();
		if (c == 'm') player.stereo = !player.stereo;
		if (c == '+' && player.volume < 1024) player.volume += player.volume / 4;
		if (c == '-' && player.volume > 16) player.volume -= player.volume / 4;
		if (c == '?') {
			char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
			pico_get_unique_board_id_string(id, sizeof id);
			printf("SIDKick, the SID and the SNES' sound chip, %s, %u MHz\n", id, (unsigned)(clock_get_hz(clk_sys) / 1000000));
		}
		if (c == 'b' || wanted == SLINK_TO_BOOT) to_boot();
		wanted = SLINK_NONE;    /* (no restart: from the RAM it would be gone) */
	}
#endif
}
