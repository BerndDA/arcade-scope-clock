/*
 * The SIDKick pico as the SNES' sound chip: core 0 takes the bus' writes and the keys over USB, core 1 calculates the
 * sound (player.c). Keys: s how it goes since the last s, m one side or two, + and - the volume, b the boot mode for
 * picotool, ? who it is.
 */
#include <stdio.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"

#include "bus.h"
#include "dac.h"
#include "pins.h"
#include "player.h"

static struct player player;
static uint8_t __attribute__((aligned(4))) ram[0x10000];
static volatile enum slink_event wanted;
static volatile uint32_t busy, most;    /* us */

static void sound(void)
{
	dac_start();
	player_start(&player, ram, bus_take, dac_put, dac_played());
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

/* The RGB LED (WS2812) keeps its colour until it is told another: 24 zeros, each 0.3 us high and 0.9 low */
static void __no_inline_not_in_flash_func(led_off)(void)
{
	const uint32_t mhz = clock_get_hz(clk_sys) / 1000000;

	gpio_put(PIN_LED, 0);
	gpio_set_dir(PIN_LED, GPIO_OUT);
	busy_wait_us(300);              /* a new message */
	const uint32_t irq = save_and_disable_interrupts();
	for (int i = 0; i < 24; i++) {
		gpio_put(PIN_LED, 1);
		busy_wait_at_least_cycles(mhz * 3 / 10);
		gpio_put(PIN_LED, 0);
		busy_wait_at_least_cycles(mhz * 9 / 10);
	}
	restore_interrupts(irq);
	busy_wait_us(300);
}

int main(void)
{
	/* what isn't ours stays an input */
	for (uint p = 0; p < 30; p++) { gpio_init(p); gpio_disable_pulls(p); }
	led_off();
	stdio_init_all();
	bus_start();
	multicore_launch_core1(sound);
	for (;;) {
		const int c = getchar_timeout_us(1000);
		if (c == 's') stats();
		if (c == 'm') player.stereo = !player.stereo;
		if (c == '+' && player.volume < 1024) player.volume += player.volume / 4;
		if (c == '-' && player.volume > 16) player.volume -= player.volume / 4;
		if (c == '?') {
			char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
			pico_get_unique_board_id_string(id, sizeof id);
			printf("SIDKick as the SNES' sound chip, %s, %u MHz\n", id, (unsigned)(clock_get_hz(clk_sys) / 1000000));
		}
		if (c == 'b' || wanted == SLINK_TO_BOOT) reset_usb_boot(0, 0);
#ifndef FROM_RAM        /* (there it would be gone, and the clock says this whenever it starts) */
		if (wanted == SLINK_TO_SID) watchdog_reboot(0, 0, 0);
#endif
		wanted = SLINK_NONE;
	}
}
