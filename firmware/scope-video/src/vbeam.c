/*
 * Video output, see vbeam.h. Built like the controller's beam.c: "orbit"
 * (SM0) puts out a byte per step on GP2..GP8, here at 16 MHz; "dac_spi" (SM1)
 * sends the DAC words after each LDAC pulse. Two DMA channels per state
 * machine, chained into a ring over two blocks of VB_CHUNK orbits; core 1
 * refills a block when both streams are done with it.
 *
 * Each ring is drawn once per field, sweeping out and back (0 .. n-1, n-1 ..
 * 0): neighbours differ in size by a ring only, so no settling blank is
 * needed, and every ring comes twice per sweep, the ends too. A new frame
 * starts with the next sweep. The DACs are one orbit ahead, as in the
 * controller: the words sent during an orbit are the next orbit's.
 */
#include "vbeam.h"

#include <math.h>
#include <string.h>

#include "beam.pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "pico/multicore.h"
#include "pico/time.h"

/* The controller's pins (firmware/controller/src/beam.h) */
#define PIN_ORBIT_BASE 2    /* GP2..GP8: SIN_SQ COS_SQ SYNC LDAC BLANK MUX_A0 MUX_A1 */
#define PIN_CS_POS     16
#define PIN_CS_SIZE    17
#define PIN_SCK        18
#define PIN_MOSI       19
enum { PIN_SIN = 1 << 0, PIN_COS = 1 << 1, PIN_SYNC = 1 << 2, PIN_LDAC = 1 << 3, PIN_BLANK = 1 << 4 };

#define ORBIT_SM   0
#define SPI_SM     1
#define VB_CHUNK   32                  /* orbits per DMA block: 1 ms */
#define PIN_WORDS  (VB_STEPS / 4)      /* a byte per step */
#define SPI_WORDS  4
#define BLANK_PHASE (VB_STEPS * 3 / 4) /* octant 0 starts three quarters in (the controller's 48 of 64), + the calibration */
#define SIZE_FULL  0.96f               /* SCOPE_SIZE_FULL */

static PIO const pio = pio0;
static uint32_t pin_buf[2][VB_CHUNK * PIN_WORDS];
static uint32_t spi_buf[2][VB_CHUNK * SPI_WORDS];
static int ch_pin[2], ch_spi[2];
static volatile uint8_t done[2];
static uint32_t base_w[PIN_WORDS];
static int phase_w = BLANK_PHASE / 4;  /* in words of four steps: 0.25 us */
static float cal_x = 1.0f, cal_y = 1.0f, cal_pos = 1.0f;

/* BLANK (bit 4 of each byte) for a nibble of four steps */
static const uint32_t spread[16] = {
	0x00000000, 0x00000010, 0x00001000, 0x00001010, 0x00100000, 0x00100010, 0x00101000, 0x00101010,
	0x10000000, 0x10000010, 0x10001000, 0x10001010, 0x10100000, 0x10100010, 0x10101000, 0x10101010,
};

static struct vframe frames[3];
static volatile int shown = -1, waiting = -1;
static volatile struct vbeam_stats stats;

struct slot {
	const struct vframe *f;   /* NULL: dark */
	int ring;
};
static struct slot cur;       /* the orbit whose pins go out next */
static int pos;               /* in the sweep, 0 .. 2 rings - 1 */
static const struct vframe *sweep_f;

struct vframe *vbeam_frame_begin(void)
{
	int w = __atomic_load_n(&waiting, __ATOMIC_ACQUIRE), s = shown;

	for (int i = 0; i < 3; i++)
		if (i != w && i != s) return &frames[i];
	return &frames[0];
}

void vbeam_frame_publish(struct vframe *f)
{
	__atomic_store_n(&waiting, (int)(f - frames), __ATOMIC_RELEASE);
}

void vbeam_get_stats(struct vbeam_stats *st, bool reset)
{
	st->sweeps = stats.sweeps;
	st->frames = stats.frames;
	st->late = stats.late;
	st->fill_us = stats.fill_us;
	if (reset) stats.fill_us = 0;
}

/* The orbit after the current one */
static struct slot __not_in_flash_func(next_slot)(void)
{
	if (pos == 0) {   /* a new sweep: the newest frame */
		int w = __atomic_exchange_n(&waiting, -1, __ATOMIC_ACQ_REL);
		if (w >= 0) {
			shown = w;
			stats.frames++;
		}
		sweep_f = shown >= 0 && frames[shown].rings > 0 ? &frames[shown] : NULL;
		stats.sweeps++;
	}
	int n = sweep_f ? sweep_f->rings : 1;
	struct slot s = {sweep_f, pos < n ? pos : 2 * n - 1 - pos};
	if (++pos >= 2 * n) pos = 0;
	return s;
}

static uint16_t size_code(float a)
{
	float v = a / SIZE_FULL * 65535.0f + 0.5f;
	return (uint16_t)(v < 0.0f ? 0.0f : v > 65535.0f ? 65535.0f : v);
}

static uint32_t spi_word(bool wait, bool size_chip, int nbits, uint32_t data)
{
	return (wait ? 1u << 31 : 0) | (size_chip ? 1u << 30 : 0) | (uint32_t)(nbits - 1) << 25 | (data & ((1u << nbits) - 1)) << (25 - nbits);
}

static void __not_in_flash_func(slot_spi)(const struct slot *s, uint32_t *spi)
{
	uint16_t sx = 0, sy = 0;
	uint16_t py = 2048;
	if (s->f && s->f->lines) {
		sx = size_code(s->f->w * cal_x);
		sy = size_code(s->f->e * cal_y);
		float y = s->f->h * (1.0f - (2.0f * (float)s->ring + 1.0f) / (float)s->f->rings) * cal_pos;
		float v = 2047.5f * (1.0f - y) + 0.5f;   /* the summers invert the positions */
		py = (uint16_t)(v < 0.0f ? 0.0f : v > 4095.0f ? 4095.0f : v);
	} else if (s->f) {
		float r = s->f->r * ((float)s->ring + 0.5f) / (float)s->f->rings;
		sx = size_code(r * s->f->gx * cal_x);
		sy = size_code(r * s->f->gy * cal_y);
	}
	spi[0] = spi_word(true, true, 18, 1u << 16 | sx);    /* DAC8812 A: X */
	spi[1] = spi_word(false, true, 18, 2u << 16 | sy);   /* DAC8812 B: Y */
	/* MCP4922: the centre, 2048; Y moves with lines */
	spi[2] = spi_word(false, false, 16, 0u << 15 | 1u << 13 | 1u << 12 | 2048);
	spi[3] = spi_word(false, false, 16, 1u << 15 | 1u << 13 | 1u << 12 | py);
}

static void __not_in_flash_func(slot_pins)(const struct slot *s, uint32_t *pins)
{
	if (!s->f) {
		memcpy(pins, base_w, sizeof base_w);
		return;
	}
	if (s->f->steps == VB_STEPS / 2) {   /* each step twice: a word is two of the ring's bits */
		const uint8_t *h = s->f->bits + s->ring * (VB_RING_BYTES / 2);
		static const uint8_t twice[4] = {0, 3, 12, 15};
		for (int w = 0; w < PIN_WORDS; w++) {
			int n = (w - phase_w) & (PIN_WORDS - 1);
			pins[w] = base_w[w] | spread[twice[h[n >> 2] >> ((n & 3) * 2) & 3]];
		}
		return;
	}
	const uint8_t *b = s->f->bits + s->ring * VB_RING_BYTES;
	/* Step k of the ring is lit at output step k + 4 phase_w: word w holds steps 4w .. 4w + 3 */
	for (int w = 0; w < PIN_WORDS; w++) {
		int n = (w - phase_w) & (PIN_WORDS - 1);   /* the ring's nibble */
		pins[w] = base_w[w] | spread[b[n >> 1] >> ((n & 1) * 4) & 15];
	}
}

static void __not_in_flash_func(fill)(uint32_t *pins, uint32_t *spi)
{
	for (int i = 0; i < VB_CHUNK; i++) {
		struct slot next = next_slot();
		slot_pins(&cur, pins + i * PIN_WORDS);
		slot_spi(&next, spi + i * SPI_WORDS);
		cur = next;
	}
}

static void __not_in_flash_func(refill)(int b)
{
	uint32_t t0 = time_us_32();

	fill(pin_buf[b], spi_buf[b]);
	dma_channel_set_read_addr(ch_pin[b], pin_buf[b], false);
	dma_channel_set_read_addr(ch_spi[b], spi_buf[b], false);
	if (dma_channel_is_busy(ch_pin[b]) || dma_channel_is_busy(ch_spi[b])) stats.late++;
	uint32_t us = time_us_32() - t0;
	if (us > stats.fill_us) stats.fill_us = us;
}

static void __not_in_flash_func(dma_irq)(void)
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

static volatile bool running;

static void core1_main(void)
{
	float sys = (float)clock_get_hz(clk_sys);

	/* The fixed signals of a step, as the controller's at eight times the rate: the square
	 * waves 90 degrees apart (cosine leads), SYNC for the first 2 us, LDAC low for the first 1 us */
	for (int s = 0; s < VB_STEPS; s++) {
		uint8_t p = 0;
		if (s < VB_STEPS / 2) p |= PIN_SIN;
		if (s < VB_STEPS / 4 || s >= VB_STEPS * 3 / 4) p |= PIN_COS;
		if (s < VB_STEPS / 16) p |= PIN_SYNC;
		if (s >= VB_STEPS / 32) p |= PIN_LDAC;
		base_w[s / 4] |= (uint32_t)p << (8 * (s % 4));
	}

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

	pio_sm_claim(pio, ORBIT_SM);
	pio_sm_claim(pio, SPI_SM);
	uint off_orbit = pio_add_program(pio, &orbit_program);
	uint off_spi = pio_add_program(pio, &dac_spi_program);
	orbit_program_init(pio, ORBIT_SM, off_orbit, PIN_ORBIT_BASE, sys / 16e6f);       /* 16 MHz: 62.5 ns per step */
	dac_spi_program_init(pio, SPI_SM, off_spi, PIN_CS_POS, PIN_SCK, PIN_MOSI, 8.0f);  /* 160 MHz / 8: SCK 10 MHz */

	for (int b = 0; b < 2; b++) {
		ch_pin[b] = dma_claim_unused_channel(true);
		ch_spi[b] = dma_claim_unused_channel(true);
	}
	irq_set_exclusive_handler(DMA_IRQ_1, dma_irq);
	irq_set_enabled(DMA_IRQ_1, true);

	fill(pin_buf[0], spi_buf[0]);
	fill(pin_buf[1], spi_buf[1]);
	setup_channels(ch_pin, pin_buf[0], pin_buf[1], VB_CHUNK * PIN_WORDS, ORBIT_SM);
	setup_channels(ch_spi, spi_buf[0], spi_buf[1], VB_CHUNK * SPI_WORDS, SPI_SM);
	pio_sm_exec(pio, ORBIT_SM, pio_encode_jmp(off_orbit));
	pio_sm_exec(pio, SPI_SM, pio_encode_jmp(off_spi));
	pio_enable_sm_mask_in_sync(pio, 1u << ORBIT_SM | 1u << SPI_SM);
	dma_start_channel_mask(1u << ch_pin[0] | 1u << ch_spi[0]);
	running = true;
	for (;;) __wfe();   /* the DMA interrupt refills */
}

void vbeam_start(int phase, float yx, float size)
{
	phase_w = (BLANK_PHASE / 4 + 2 * phase) & (PIN_WORDS - 1);
	/* The larger axis stays at full size, as the controller's calib_cfg */
	cal_x = yx > 1.0f ? 1.0f / yx : 1.0f;
	cal_y = yx < 1.0f ? yx : 1.0f;
	if (size < 1.0f) {
		cal_x *= size;
		cal_y *= size;
	} else {
		cal_pos = 1.0f / size;
	}
	multicore_launch_core1(core1_main);
	while (!running) tight_loop_contents();
}
