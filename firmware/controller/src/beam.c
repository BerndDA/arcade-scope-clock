/*
 * Output engine, see beam.h.
 *
 * Two state machines on PIO0: "orbit" (SM0) puts out a byte per 0.5 us on
 * GP2..GP8, "dac_spi" (SM1) sends the DAC words after each LDAC pulse. Each
 * has two DMA channels chained into a ring (A starts B, B starts A); a block
 * holds BEAM_CHUNK orbits. When both streams are done with a block, core 1
 * refills it from the display list and points its channels back at its
 * start, 1 ms before they run again. Core 1 does nothing else.
 */
#include "beam.h"

#include <string.h>

#include "beam.pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "pico/multicore.h"
#include "pico/time.h"

#define ORBIT_SM 0
#define SPI_SM   1

static PIO const pio = pio0;
static struct stream_cfg config;
static struct stream stream;

static uint32_t pin_buf[2][BEAM_CHUNK * STREAM_PIN_WORDS];
static uint32_t spi_buf[2][BEAM_CHUNK * STREAM_SPI_WORDS];
static int ch_pin[2], ch_spi[2];
static volatile uint8_t done[2];          /* bit 0 pins, bit 1 spi */

/* Three lists: one shown, one waiting, one being drawn */
static struct scope_dl lists[3];
static volatile int shown = -1, waiting = -1;

static volatile struct beam_stats stats;

/* Core 1, at the end of a list: the newest one, or the same again */
static const struct scope_dl *next_frame(void *ctx)
{
	(void)ctx;
	int w = __atomic_exchange_n(&waiting, -1, __ATOMIC_ACQ_REL);

	if (w >= 0) shown = w;
	stats.frames++;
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

static void refill(int b)
{
	uint32_t t0 = time_us_32();

	stream_fill(&stream, pin_buf[b], spi_buf[b], BEAM_CHUNK);
	dma_channel_set_read_addr(ch_pin[b], pin_buf[b], false);
	dma_channel_set_read_addr(ch_spi[b], spi_buf[b], false);
	/* Started again already (the other block ran out before this refill)? */
	if (dma_channel_is_busy(ch_pin[b]) || dma_channel_is_busy(ch_spi[b])) stats.late++;
	uint32_t us = time_us_32() - t0;
	if (us > stats.fill_us) stats.fill_us = us;
	stats.chunks++;
}

static void dma_irq(void)
{
	for (int b = 0; b < 2; b++) {
		if (dma_irqn_get_channel_status(1, ch_pin[b])) {
			dma_irqn_acknowledge_channel(1, ch_pin[b]);
			done[b] |= 1;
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

	uint off_orbit = pio_add_program(pio, &orbit_program);
	uint off_spi = pio_add_program(pio, &dac_spi_program);
	orbit_program_init(pio, ORBIT_SM, off_orbit, PIN_ORBIT_BASE, sys / 2e6f);        /* 2 MHz: 0.5 us per step */
	dac_spi_program_init(pio, SPI_SM, off_spi, PIN_CS_POS, PIN_SCK, PIN_MOSI, 8.0f);  /* 150 MHz / 8: SCK 9.4 MHz */

	for (int b = 0; b < 2; b++) {
		ch_pin[b] = dma_claim_unused_channel(true);
		ch_spi[b] = dma_claim_unused_channel(true);
	}
	setup_channels(ch_pin, pin_buf[0], pin_buf[1], BEAM_CHUNK * STREAM_PIN_WORDS, ORBIT_SM);
	setup_channels(ch_spi, spi_buf[0], spi_buf[1], BEAM_CHUNK * STREAM_SPI_WORDS, SPI_SM);
	stream_fill(&stream, pin_buf[0], spi_buf[0], BEAM_CHUNK);
	stream_fill(&stream, pin_buf[1], spi_buf[1], BEAM_CHUNK);

	irq_set_exclusive_handler(DMA_IRQ_1, dma_irq);
	irq_set_enabled(DMA_IRQ_1, true);

	pio_enable_sm_mask_in_sync(pio, 1u << ORBIT_SM | 1u << SPI_SM);
	dma_start_channel_mask(1u << ch_pin[0] | 1u << ch_spi[0]);

	for (;;) __wfi();
}

void beam_start(const struct stream_cfg *cfg)
{
	config = *cfg;
	multicore_launch_core1(core1_main);
}
