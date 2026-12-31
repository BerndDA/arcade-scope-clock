/*
 * Output engine, see beam.h.
 *
 * Two state machines on PIO0: "orbit" (SM0) puts out a byte per 0.5 us on
 * GP2..GP8, "dac_spi" (SM1) sends the DAC words after each LDAC pulse. Each
 * has two DMA channels chained into a ring (A starts B, B starts A); a block
 * holds BEAM_CHUNK orbits. When both streams are done with a block, core 1
 * refills it from the display list and points its channels back at its
 * start, 1 ms before they run again. Between refills core 1 may run a job of
 * core 0's (beam_core1_job: VECTREX's analog side), in RAM, which the refill
 * interrupts.
 *
 * With video (vfill.c) the same, with eight times the steps: the orbit
 * program at 16 MHz (the divider 9 3/8 comes out even over an orbit: 4800
 * cycles), blocks of VIDEO_CHUNK orbits, 0.5 ms.
 */
#include "beam.h"

#include <string.h>

#include "beam.pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/time.h"
#include "vfill.h"

#define ORBIT_SM 0
#define SPI_SM   1

static PIO const pio = pio0;
static struct stream_cfg config;
static struct stream stream;

#ifndef VIDEO_CHUNK   /* (firmware/doom has no video: 4, the room for the lists alone) */
#define VIDEO_CHUNK 16
#endif

static uint32_t pin_buf[2][VIDEO_CHUNK * VF_PIN_WORDS];   /* with lists only the first quarter */
_Static_assert(VIDEO_CHUNK * VF_PIN_WORDS >= BEAM_CHUNK * STREAM_PIN_WORDS, "room for both");
static uint32_t spi_buf[2][BEAM_CHUNK * STREAM_SPI_WORDS];
static int ch_pin[2], ch_spi[2];
static volatile uint8_t done[2];          /* bit 0 pins, bit 1 spi */

/* Three lists: one shown, one waiting, one being drawn */
static struct scope_dl lists[3];
static volatile int shown = -1, waiting = -1;

static volatile struct beam_stats stats;

/* Video: wanted by core 0, what core 1 does now; the frame shown and the next one */
static struct vfill vf;
static volatile bool video_want, video_on;
static const struct vframe *volatile vshown, *volatile vnext;

/* A new configuration from core 0, taken by core 1 before its next refill */
static struct stream_cfg cfg_next;
static volatile bool cfg_new;

static void (*volatile animate)(struct scope_dl *, uint32_t);
void beam_animate(void (*f)(struct scope_dl *dl, uint32_t now)) { __atomic_store_n(&animate, f, __ATOMIC_RELEASE); }

/* Core 1, at the end of a list: the newest one, or the same again */
static const struct scope_dl *__not_in_flash_func(next_frame)(void *ctx)
{
	(void)ctx;
	int w = __atomic_exchange_n(&waiting, -1, __ATOMIC_ACQ_REL);

	if (w >= 0) shown = w;
	if (shown >= 0) stats.frames++;
	void (*const f)(struct scope_dl *, uint32_t) = __atomic_load_n(&animate, __ATOMIC_ACQUIRE);
	if (f && shown >= 0) f(&lists[shown], time_us_32());
	return shown >= 0 ? &lists[shown] : NULL;
}

struct scope_dl *beam_frame_begin(void)
{
	int w = __atomic_load_n(&waiting, __ATOMIC_ACQUIRE), s = shown;

	for (int i = 0; i < 3; i++)
		if (i != w && i != s) return &lists[i];
	return &lists[0];   /* not reached: three lists, two taken at most */
}

void beam_frame_publish(struct scope_dl *dl)
{
	__atomic_store_n(&waiting, (int)(dl - lists), __ATOMIC_RELEASE);   /* an older waiting list is dropped */
}

void beam_get_stats(struct beam_stats *st, int reset)
{
	st->chunks = stats.chunks;
	st->frames = stats.frames;
	st->fill_us = stats.fill_us;
	st->late = stats.late;
	if (reset) stats.fill_us = 0;
}

/* Core 1, at the start of a sweep */
static const struct vframe *__not_in_flash_func(next_vframe)(void *ctx)
{
	(void)ctx;
	const struct vframe *f = __atomic_exchange_n(&vnext, NULL, __ATOMIC_ACQ_REL);

	if (f) __atomic_store_n(&vshown, f, __ATOMIC_RELEASE);
	stats.frames++;
	return vshown;
}

/* A block of the stream that is on */
static void __not_in_flash_func(fill)(int b)
{
	if (video_on) vfill(&vf, &stream.cfg, pin_buf[b], spi_buf[b], VIDEO_CHUNK);
	else stream_fill(&stream, pin_buf[b], spi_buf[b], BEAM_CHUNK);
}

static void __not_in_flash_func(refill)(int b)
{
	uint32_t t0 = time_us_32();

	if (__atomic_load_n(&cfg_new, __ATOMIC_ACQUIRE)) {
		stream.cfg = cfg_next;
		__atomic_store_n(&cfg_new, false, __ATOMIC_RELEASE);
	}
	/* First: a fill that takes too long is then sent with the last block's orbits in its rest, not with what lies behind it */
	dma_channel_set_read_addr(ch_pin[b], pin_buf[b], false);
	dma_channel_set_read_addr(ch_spi[b], spi_buf[b], false);
	fill(b);
	/* Started again already (the other block ran out before this refill)? */
	if (dma_channel_is_busy(ch_pin[b]) || dma_channel_is_busy(ch_spi[b])) stats.late++;
	uint32_t us = time_us_32() - t0;
	if (us > stats.fill_us) stats.fill_us = us;
	stats.chunks++;
}

/* beam_rest: wanted; and so: the DACs' half stands, the orbits' alone keeps the time. That half waits for LDAC at the pin,
 * which doesn't move while its pad is off: both would stop for good */
static volatile bool rest_want, resting;

static void __not_in_flash_func(dma_irq)(void)
{
	for (int b = 0; b < 2; b++) {
		if (dma_irqn_get_channel_status(1, ch_pin[b])) {
			dma_irqn_acknowledge_channel(1, ch_pin[b]);
			done[b] |= resting ? 3 : 1;
		}
		if (dma_irqn_get_channel_status(1, ch_spi[b])) {
			dma_irqn_acknowledge_channel(1, ch_spi[b]);
			done[b] |= 2;
		}
		if (done[b] == 3) {
			done[b] = 0;
			refill(b);
		}
	}
}

static void setup_channels(int ch[2], const uint32_t *buf0, const uint32_t *buf1, uint words, uint sm)
{
	for (int b = 0; b < 2; b++) {
		dma_channel_config c = dma_channel_get_default_config(ch[b]);

		channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
		channel_config_set_read_increment(&c, true);
		channel_config_set_write_increment(&c, false);
		channel_config_set_dreq(&c, pio_get_dreq(pio, sm, true));
		channel_config_set_chain_to(&c, ch[1 - b]);
		dma_channel_configure(ch[b], &c, &pio->txf[sm], b ? buf1 : buf0, words, false);
		dma_irqn_set_channel_enabled(1, ch[b], true);
	}
}

static uint off_orbit, off_spi;
static volatile bool pause_req, paused, running;
static volatile bool hold_req, held;

/* Both blocks full, the state machines at their start, then go */
static void start_output(void)
{
	done[0] = done[1] = 0;
	fill(0);
	fill(1);
	setup_channels(ch_pin, pin_buf[0], pin_buf[1], video_on ? VIDEO_CHUNK * VF_PIN_WORDS : BEAM_CHUNK * STREAM_PIN_WORDS, ORBIT_SM);
	setup_channels(ch_spi, spi_buf[0], spi_buf[1], (video_on ? VIDEO_CHUNK : BEAM_CHUNK) * STREAM_SPI_WORDS, SPI_SM);
	pio_sm_set_clkdiv(pio, ORBIT_SM, (float)clock_get_hz(clk_sys) / (video_on ? 16e6f : 2e6f));   /* a step: 62.5 ns or 0.5 us */
	pio_sm_clear_fifos(pio, ORBIT_SM);
	pio_sm_clear_fifos(pio, SPI_SM);
	pio_sm_restart(pio, ORBIT_SM);
	pio_sm_restart(pio, SPI_SM);
	pio_clkdiv_restart_sm_mask(pio, 1u << ORBIT_SM | 1u << SPI_SM);
	pio_sm_exec(pio, ORBIT_SM, pio_encode_jmp(off_orbit));
	pio_sm_exec(pio, SPI_SM, pio_encode_jmp(off_spi));
	pio_enable_sm_mask_in_sync(pio, 1u << ORBIT_SM | (resting ? 0 : 1u << SPI_SM));
	dma_start_channel_mask(1u << ch_pin[0] | (resting ? 0 : 1u << ch_spi[0]));
}

/* Beam dark, LDAC and the chip selects high, nothing moving */
static void stop_output(void)
{
	pio_set_sm_mask_enabled(pio, 1u << ORBIT_SM | 1u << SPI_SM, false);   /* the DMA stalls on a full FIFO */
	irq_set_enabled(DMA_IRQ_1, false);
	/* Cut the ring first: aborting a channel can start the one it chains to */
	int all[4] = {ch_pin[0], ch_pin[1], ch_spi[0], ch_spi[1]};
	for (int i = 0; i < 4; i++) {
		dma_channel_config c = dma_get_channel_config(all[i]);
		channel_config_set_chain_to(&c, all[i]);
		dma_channel_set_config(all[i], &c, false);
	}
	for (int i = 0; i < 4; i++) dma_channel_abort(all[i]);
	for (int i = 0; i < 4; i++) dma_irqn_acknowledge_channel(1, all[i]);
	irq_set_enabled(DMA_IRQ_1, true);
	pio_sm_clear_fifos(pio, ORBIT_SM);
	pio_sm_clear_fifos(pio, SPI_SM);
	pio_sm_set_pins_with_mask(pio, ORBIT_SM, (uint32_t)PIN_LDAC << PIN_ORBIT_BASE, 0x7Fu << PIN_ORBIT_BASE);
	pio_sm_set_pins_with_mask(pio, SPI_SM, 1u << PIN_CS_POS | 1u << PIN_CS_SIZE,
	                          1u << PIN_CS_POS | 1u << PIN_CS_SIZE | 1u << PIN_SCK | 1u << PIN_MOSI);
}

/* Core 0's job for core 1 (beam_core1_job), and whether core 1 is in it */
static bool (*volatile core1_job)(void);
static volatile bool job_busy;

static bool __not_in_flash_func(run_job)(void)
{
	__atomic_store_n(&job_busy, true, __ATOMIC_SEQ_CST);   /* before the job is looked at: see beam_core1_job */
	bool (*job)(void) = __atomic_load_n(&core1_job, __ATOMIC_SEQ_CST);
	const bool worked = job && job();
	__atomic_store_n(&job_busy, false, __ATOMIC_SEQ_CST);
	return worked;
}

void beam_core1_job(bool (*job)(void))
{
	__atomic_store_n(&core1_job, job, __ATOMIC_SEQ_CST);
	__sev();
	if (!job)   /* core 1 out of the old one: it took it before the store, or it sees NULL */
		while (__atomic_load_n(&job_busy, __ATOMIC_SEQ_CST)) tight_loop_contents();
}

static void (*volatile core1_once)(void);

void beam_core1_call(void (*f)(void))
{
	__atomic_store_n(&core1_once, f, __ATOMIC_SEQ_CST);
	__sev();
	while (__atomic_load_n(&core1_once, __ATOMIC_SEQ_CST)) tight_loop_contents();
}

/* Core 1 while core 0 writes the flash: in RAM, interrupts off, no flash access */
static void __no_inline_not_in_flash_func(park)(void)
{
	uint32_t irq = save_and_disable_interrupts();

	paused = true;
	__dmb();
	while (pause_req) tight_loop_contents();
	paused = false;
	__dmb();
	restore_interrupts(irq);
}

/* The same, but its interrupt goes on: the refill and all it reads are in RAM */
static void __no_inline_not_in_flash_func(hold)(void)
{
	held = true;
	__dmb();
	while (hold_req) tight_loop_contents();
	held = false;
	__dmb();
}

void beam_hold(void)
{
	hold_req = true;
	__sev();
	while (!held) tight_loop_contents();
}

void beam_hold_end(void)
{
	hold_req = false;
	while (held) tight_loop_contents();
}

void beam_pause(void)
{
	pause_req = true;
	__sev();   /* core 1 waits in __wfe() */
	while (!paused) tight_loop_contents();
}

void beam_resume(void)
{
	pause_req = false;
	while (paused) tight_loop_contents();
}

/*
 * flash_safe_execute() (the settings) with the
 * output paused: the SDK's default would stop core 1 without warning, and
 * its DMA blocks would run dry. Core 0's interrupts go off first, so a
 * second writer (from an interrupt) can't cut in.
 */
static uint32_t safe_irq;

static bool safe_core_init(bool init)
{
	(void)init;
	return true;
}

static int safe_enter(uint32_t timeout_ms)
{
	(void)timeout_ms;
	safe_irq = save_and_disable_interrupts();
	if (running) beam_pause();
	return PICO_OK;
}

static int safe_exit(uint32_t timeout_ms)
{
	(void)timeout_ms;
	if (running) beam_resume();
	restore_interrupts(safe_irq);
	return PICO_OK;
}

flash_safety_helper_t *get_flash_safety_helper(void)
{
	static flash_safety_helper_t helper = {safe_core_init, safe_enter, safe_exit};

	return &helper;
}

static void core1_main(void)
{
	float sys = (float)clock_get_hz(clk_sys);

	stream_init(&stream, &config, next_frame, NULL);

	/* Idle levels before the PIO takes the pins: LDAC and the chip selects high, beam dark */
	uint32_t orbit_mask = 0x7Fu << PIN_ORBIT_BASE;
	uint32_t spi_mask = 1u << PIN_CS_POS | 1u << PIN_CS_SIZE | 1u << PIN_SCK | 1u << PIN_MOSI;
	pio_sm_set_pins_with_mask(pio, ORBIT_SM, (uint32_t)PIN_LDAC << PIN_ORBIT_BASE, orbit_mask);
	pio_sm_set_pindirs_with_mask(pio, ORBIT_SM, orbit_mask, orbit_mask);
	pio_sm_set_pins_with_mask(pio, SPI_SM, 1u << PIN_CS_POS | 1u << PIN_CS_SIZE, spi_mask);
	pio_sm_set_pindirs_with_mask(pio, SPI_SM, spi_mask, spi_mask);
	for (int i = 0; i < 7; i++) pio_gpio_init(pio, PIN_ORBIT_BASE + i);
	pio_gpio_init(pio, PIN_CS_POS);
	pio_gpio_init(pio, PIN_CS_SIZE);
	pio_gpio_init(pio, PIN_SCK);
	pio_gpio_init(pio, PIN_MOSI);

	pio_sm_claim(pio, ORBIT_SM);   /* before the Wi-Fi driver looks for a free one */
	pio_sm_claim(pio, SPI_SM);
	off_orbit = pio_add_program(pio, &orbit_program);
	off_spi = pio_add_program(pio, &dac_spi_program);
	orbit_program_init(pio, ORBIT_SM, off_orbit, PIN_ORBIT_BASE, sys / 2e6f);        /* 2 MHz: 0.5 us per step */
	dac_spi_program_init(pio, SPI_SM, off_spi, PIN_CS_POS, PIN_SCK, PIN_MOSI, 8.0f);  /* 150 MHz / 8: SCK 9.4 MHz */

	for (int b = 0; b < 2; b++) {
		ch_pin[b] = dma_claim_unused_channel(true);
		ch_spi[b] = dma_claim_unused_channel(true);
	}
	irq_set_exclusive_handler(DMA_IRQ_1, dma_irq);
	irq_set_enabled(DMA_IRQ_1, true);

	start_output();
	running = true;
	for (;;) {
		void (*once)(void) = __atomic_load_n(&core1_once, __ATOMIC_SEQ_CST);
		if (once) {
			once();
			__atomic_store_n(&core1_once, NULL, __ATOMIC_SEQ_CST);
		}
		if (!run_job()) __wfe();   /* the DMA interrupt wakes it every 1 ms, beam_pause() and the job's owner with an event */
		if (hold_req) hold();
		if (pause_req) {
			stop_output();
			park();
			start_output();
		}
		if (rest_want != resting) {
			stop_output();
			__atomic_store_n(&resting, rest_want, __ATOMIC_RELEASE);
			start_output();
		}
		if (video_want != video_on) {   /* both start dark, without a frame or a list */
			struct stream_cfg c = stream.cfg;
			stop_output();
			shown = waiting = -1;
			vshown = vnext = NULL;
			stream_init(&stream, &c, next_frame, NULL);
			vfill_init(&vf, next_vframe, NULL);
			__atomic_store_n(&video_on, video_want, __ATOMIC_RELEASE);
			start_output();
		}
	}
}

void beam_set_cfg(const struct stream_cfg *cfg)
{
	/* The one before taken first (a refill every 1 ms; paused for a flash write, 50 ms at most) */
	for (int i = 0; i < 100 && __atomic_load_n(&cfg_new, __ATOMIC_ACQUIRE); i++) sleep_ms(1);
	cfg_next = *cfg;
	__atomic_store_n(&cfg_new, true, __ATOMIC_RELEASE);
}

void beam_rest(bool on)
{
	rest_want = on;
	__sev();
	while (__atomic_load_n(&resting, __ATOMIC_ACQUIRE) != on) tight_loop_contents();
}

static void video_switch(bool on)
{
	video_want = on;
	__sev();
	while (__atomic_load_n(&video_on, __ATOMIC_ACQUIRE) != on) tight_loop_contents();
}

void *beam_video_start(size_t *size)
{
	video_switch(true);
	*size = sizeof lists;
	return lists;
}

void beam_video_stop(void) { video_switch(false); }

void beam_video_show(const struct vframe *f) { __atomic_store_n(&vnext, f, __ATOMIC_RELEASE); }

bool beam_video_busy(const struct vframe *f) { return vnext == f || vshown == f; }

void beam_start(const struct stream_cfg *cfg)
{
	config = *cfg;
	multicore_launch_core1(core1_main);
	while (!running) tight_loop_contents();   /* its PIO and DMA claimed before anyone else looks */
}
