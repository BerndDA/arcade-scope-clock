/*
 * The SIDKick pico as the SNES' sound chip: core 0 takes the bus' writes and the keys over USB, core 1 calculates the
 * sound (player.c). Keys: s how it goes since the last s, m one side or two, + and - the volume, b the boot mode for
 * picotool, ? who it is.
 */
#include <stdio.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"

#include "back.h"
#include "bus.h"
#include "dac.h"
#include "glow.h"
#include "led.h"
#include "pins.h"
#include "player.h"

static struct player player;
static uint8_t __attribute__((aligned(4))) ram[0x10000];
static volatile enum slink_event wanted;
static volatile uint32_t busy, most;    /* us */
static volatile bool begun;             /* core 1 takes the writes */
static volatile int loudest;            /* since the LED last looked */

static void __not_in_flash_func(put)(uint32_t at, int16_t left, int16_t right)
{
	const int l = left < 0 ? -left : left, r = right < 0 ? -right : right, m = l > r ? l : r;

	if (m > loudest) loudest = m;
	dac_put(at, left, right);
}

static void sound(void)
{
	dac_start();
	player_start(&player, ram, bus_take, put, dac_played());
	begun = true;
	for (;;) {
		enum slink_event e;
		const uint32_t a = time_us_32();
		if (!player_run(&player, a, dac_played(), &e)) continue;
		const uint32_t took = time_us_32() - a;
		busy += took;
		if (took > most) most = took;
		if (e != SLINK_NONE) wanted = e;
	}
}

static void stats(void)
{
	static uint32_t from, was_busy;
	const uint32_t now = time_us_32(), b = busy, part = (uint32_t)((uint64_t)(b - was_busy) * 1000 / (now - from + 1));
	const struct bus_stats s = bus_stats();

	printf("%s, volume %d, %s | %u writes, gaps %u, doubled %u, lost %u, FIFO full %u | core 1 busy %u.%u %%, at once %u us at most, late %u | loudest %d\n",
		player.on ? "SNES" : "silent", (int)player.volume, player.stereo ? "stereo" : "mono", (unsigned)s.writes, (unsigned)player.rx.gaps,
		(unsigned)player.rx.doubled, (unsigned)s.lost, (unsigned)s.late, (unsigned)(part / 10), (unsigned)(part % 10), (unsigned)most, (unsigned)player.late, (int)player.peak);
	from = now;
	was_busy = b;
	most = 0;
	player.peak = 0;
}

/* To the clock, for as long as it is there (../../common/snes/sback.h) */
static void tell(void)
{
	static uint32_t last, from, was_busy;
	static struct sback s;
	const uint32_t now = time_us_32(), b = busy;

	if (!back_ready() || !begun || now - last < SBACK_EVERY_US) return;
	last = now;
	if (now - from >= 500000) {
		s.busy = (uint8_t)((uint64_t)(b - was_busy) * 100 / (now - from));
		from = now;
		was_busy = b;
	}
	const struct bus_stats bus = bus_stats();
	s.on = player.on;
	s.up_ms = (uint32_t)(time_us_64() / 1000);
	s.gaps = (uint16_t)player.rx.gaps;
	s.lost = (uint16_t)(bus.lost + bus.late);
	s.late = (uint16_t)player.late;
	back_send(&s);
}

int main(void)
{
	/* what isn't ours stays an input */
	for (uint p = 0; p < 30; p++) { gpio_init(p); gpio_disable_pulls(p); }
	led_start();
	stdio_init_all();
	bus_start();
	multicore_launch_core1(sound);
	static struct glow glow;
	uint32_t lit = time_us_32();
	for (;;) {
		const int c = getchar_timeout_us(1000);
		tell();
		if (time_us_32() - lit >= 1000000 / GLOW_HZ) {
			const int m = loudest;
			loudest = 0;
			lit += 1000000 / GLOW_HZ;
			led_set(glow_next(&glow, m));
		}
		if (c == 's') stats();
		if (c == 'm') player.stereo = !player.stereo;
		if (c == '+' && player.volume < 1024) player.volume += player.volume / 4;
		if (c == '-' && player.volume > 16) player.volume -= player.volume / 4;
		if (c == '?') {
			char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
			pico_get_unique_board_id_string(id, sizeof id);
			printf("SIDKick as the SNES' sound chip, %s, %u MHz\n", id, (unsigned)(clock_get_hz(clk_sys) / 1000000));
		}
		if (c == 'b' || wanted == SLINK_TO_BOOT) {
			sleep_us(500);
			led_set(0);
			back_off();
			sleep_us(500);
			reset_usb_boot(0, 0);
		}
#ifndef FROM_RAM        /* (there it would be gone, and the clock says this whenever it starts) */
		if (wanted == SLINK_TO_SID) watchdog_reboot(0, 0, 0);
#endif
		wanted = SLINK_NONE;
	}
}
