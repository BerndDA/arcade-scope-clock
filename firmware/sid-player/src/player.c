#include "player.h"
#include "c64.h"
#include "sid_bus.h"

#include <cmsis_core.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(player, LOG_LEVEL_INF);

#define PLAYER_PRIORITY 10 /* below USB and main: its busy-waits must not stall them */

static struct sid_tune tune;
static int cur_song;

static K_MUTEX_DEFINE(lock);
static K_SEM_DEFINE(wake, 0, 1);
static K_TIMER_DEFINE(frame_timer, NULL, NULL);
static bool loaded, restart, playing;

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

/* ----------------------------------------------- timed SID output */

static bool timed;           /* false during init: write at once */
static uint32_t frame_start; /* DWT cycle count at the start of the play call */
static uint32_t cpu_per_cycle_q16; /* CPU clocks per tune cycle, 16.16 */
static uint32_t stat_writes, stat_busy_max; /* for the status line */
static uint32_t stat_slept, stat_busy_sum;  /* CPU clocks */

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle)
{
	/*
	 * Emulation runs ahead of real time: wait until this write is due.
	 * Long gaps (real-time tunes spread their writes over the whole frame)
	 * are slept, so other threads and the idle thread get the CPU; the
	 * last stretch is spun for accuracy.
	 */
	if (timed && cycle < 40000) {
		uint32_t due = (uint32_t)(((uint64_t)cycle * cpu_per_cycle_q16) >> 16);
		int32_t left = (int32_t)(due - (DWT->CYCCNT - frame_start));
		uint32_t clocks_per_us = SystemCoreClock / 1000000;

		if (left > (int32_t)(300 * clocks_per_us)) {
			uint32_t t0 = DWT->CYCCNT;

			k_usleep(left / clocks_per_us - 150);
			stat_slept += DWT->CYCCNT - t0;
		}
		while ((uint32_t)(DWT->CYCCNT - frame_start) < due) {
		}
	}
	sid_bus_write(reg, val);
	stat_writes++;
}

/* ----------------------------------------------------- control */

int player_load(const char *path, int song, int *songs, int *playing_song)
{
	uint8_t hdr[C64_HEADER_MAX];
	struct fs_dirent st;
	struct fs_file_t f;
	ssize_t n;
	int err;

	k_mutex_lock(&lock, K_FOREVER);
	playing = false;
	loaded = false;
	sid_bus_reset();

	err = fs_stat(path, &st);
	if (err) {
		LOG_ERR("stat %s: %d", path, err);
		goto out;
	}
	fs_file_t_init(&f);
	err = fs_open(&f, path, FS_O_READ);
	if (err) {
		LOG_ERR("open %s: %d", path, err);
		goto out;
	}
	n = fs_read(&f, hdr, sizeof(hdr));
	if (n < 0) {
		err = n;
		LOG_ERR("read %s: %d", path, err);
		fs_close(&f);
		goto out;
	}
	err = sid_parse(hdr, n, st.size, &tune);
	if (err) {
		LOG_ERR("%s: %s", path, sid_strerror(err));
		fs_close(&f);
		goto out;
	}
	/* Data straight into the C64's RAM at the load address */
	err = fs_seek(&f, tune.data_offset, FS_SEEK_SET);
	n = err ? err : fs_read(&f, c64_reset() + tune.load, tune.data_len);
	fs_close(&f);
	if (n != (ssize_t)tune.data_len) {
		err = n < 0 ? n : -EIO;
		LOG_ERR("read %s: %d", path, err);
		goto out;
	}
	err = 0;
	if (song < 1 || song > tune.songs) {
		song = tune.start_song;
	}
	if (song == tune.start_song) {
		LOG_INF("%s: \"%s\" by %s (%s)", path, tune.name, tune.author, tune.released);
		LOG_INF("  %s v%u, $%04X-$%04X, init $%04X, play $%04X, %u song(s), start %u, %s",
			tune.rsid ? "RSID" : "PSID", tune.version, tune.load,
			tune.load + tune.data_len - 1, tune.init, tune.play, tune.songs,
			tune.start_song, ((tune.flags >> 2) & 3) == 2 ? "NTSC" : "PAL");
	}
	cur_song = song;
	if (songs) {
		*songs = tune.songs;
	}
	if (playing_song) {
		*playing_song = song;
	}
	loaded = true;
	restart = true;
out:
	k_mutex_unlock(&lock);
	k_sem_give(&wake);
	return err;
}

void player_stop(void)
{
	k_mutex_lock(&lock, K_FOREVER);
	loaded = false;
	playing = false;
	sid_bus_reset();
	k_mutex_unlock(&lock);
	k_sem_give(&wake);
}

/* ------------------------------------------------------ thread */

static void start_song(void)
{
	uint32_t period_us;
	int err;

	k_timer_stop(&frame_timer);
	sid_bus_reset();
	timed = false;
	err = c64_start(&tune, cur_song);
	cpu_per_cycle_q16 = (uint32_t)(((uint64_t)SystemCoreClock << 16) / c64_clock_hz());
	period_us = (uint32_t)((uint64_t)c64_period_cycles() * 1000000u / c64_clock_hz());
	LOG_INF("song %d/%u: %s every %u cycles (%u.%02u Hz)%s", cur_song, tune.songs,
		c64_mode_name(), c64_period_cycles(), 100000000u / period_us / 100,
		100000000u / period_us % 100, err ? ", init did not return" : "");
	k_timer_start(&frame_timer, K_USEC(period_us), K_USEC(period_us));
	playing = true;
}

static void player_thread(void *a, void *b, void *c)
{
	uint32_t frames = 0;
	int stuck = 0;

	for (;;) {
		k_mutex_lock(&lock, K_FOREVER);
		if (loaded && restart) {
			restart = false;
			start_song();
			frames = 0;
			stat_writes = 0;
			stat_busy_max = 0;
			stat_busy_sum = 0;
			stat_slept = 0;
		}
		if (playing) {
			frame_start = DWT->CYCCNT;
			timed = true;
			if (c64_play()) {
				if (stuck++ == 0) {
					LOG_WRN("play routine did not return");
				}
			}
			timed = false;
			uint32_t busy = DWT->CYCCNT - frame_start - stat_slept;

			stat_slept = 0;
			stat_busy_sum += busy;
			if (busy > stat_busy_max) {
				stat_busy_max = busy;
			}
			if (led.port && ++frames % 25 == 0) {
				gpio_pin_toggle_dt(&led);
			}
			if (frames % 500 == 0) {
				uint32_t frame_clocks = (uint32_t)((uint64_t)c64_period_cycles() *
								   SystemCoreClock / c64_clock_hz());

				LOG_INF("%u frames, %u SID writes/frame, busy up to %u us/frame, CPU %u%%",
					frames, stat_writes / 500,
					stat_busy_max / (SystemCoreClock / 1000000),
					(uint32_t)((uint64_t)stat_busy_sum * 100 / 500 / frame_clocks));
				stat_writes = 0;
				stat_busy_max = 0;
				stat_busy_sum = 0;
			}
		} else if (led.port) {
			gpio_pin_set_dt(&led, 0);
		}
		k_mutex_unlock(&lock);

		if (playing) {
			k_timer_status_sync(&frame_timer);
		} else {
			k_timer_stop(&frame_timer);
			k_sem_take(&wake, K_FOREVER);
		}
	}
}

K_THREAD_STACK_DEFINE(player_stack, 2048);
static struct k_thread player_tdata;

int player_init(void)
{
	/* Cycle counter for the write timing */
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

	if (led.port) {
		gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	}
	k_thread_create(&player_tdata, player_stack, K_THREAD_STACK_SIZEOF(player_stack),
			player_thread, NULL, NULL, NULL, PLAYER_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&player_tdata, "player");
	return 0;
}
