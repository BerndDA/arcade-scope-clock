/* See stick.h. The pins and the SIDKick's start: as sid_bus.c, its comments say why */
#include "stick.h"

#include <string.h>

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "hardware/sync.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"

#include "sback.h"
#include "sfile.h"

#define PIN_BACK 1
#define PIN_PHI2 20
#define PIN_CS   21
#define PIN_OE   22
#define PIN_SCK  26
#define PIN_SER  27
#define PIN_RCLK 28
#define RES_N    (1u << 13)     /* of the 595s; the amplifier's bit stays 0: silent */
#define WRAP     151            /* PHI2: 152 clocks */
#define COMMAND  0x1F           /* $D41F */

#define START_US 650000u
#define WORD_US  500u           /* a letter */
#define AGAIN_US 5000u          /* the other way to start it anew, for when it is the SNES' sound chip already */
#define WAIT_US  50000u         /* no stick yet: asked again */
#define STILL_US 300000u        /* nothing came: the same */
#define NONE_US  2500000u       /* there is none */
#define SLOW_US  12000000u      /* there is one, and it starts: 2.1 s, on other days over 3.5 */

#define RAW 0x20000u
static uint8_t raw[RAW];
static uint8_t *const raw_from = raw;
static struct sfile_rx rx = {.ring = raw, .mask = RAW - 1};
static int data = -1, turn;             /* the DMA's channels: the bytes; back to the start */
static uint32_t wr, began, asked, moved;
static uint8_t number;
static bool starts;                     /* there is a stick, it isn't ready yet */

static void out(uint16_t word)
{
	gpio_put(PIN_RCLK, 0);
	spi_write16_blocking(spi1, &word, 1);
	gpio_put(PIN_RCLK, 1);
}
/* CS# low for one whole cycle of PHI2, from low half to low half */
static void put(uint8_t reg, uint8_t val)
{
	io_ro_32 *const ctr = &pwm_hw->slice[pwm_gpio_to_slice_num(PIN_PHI2)].ctr;     /* high below half, then low */
	const uint32_t half = (WRAP + 1) / 2;
	uint32_t c;

	out((uint16_t)(RES_N | reg << 8 | val));
	const uint32_t irq = save_and_disable_interrupts();
	do c = *ctr; while (c < half || c > WRAP - 20);
	gpio_put(PIN_CS, 0);
	while (*ctr >= half) {}
	while (*ctr < half) {}
	gpio_put(PIN_CS, 1);
	restore_interrupts(irq);
}

static void pin(uint p, bool high)
{
	gpio_init(p);
	gpio_put(p, high);
	gpio_set_dir(p, GPIO_OUT);
}
static void pins(void)
{
	const uint slice = pwm_gpio_to_slice_num(PIN_PHI2);

	gpio_pull_up(PIN_BACK);                 /* never an output */
	gpio_set_function(PIN_BACK, GPIO_FUNC_UART);
	pin(PIN_CS, true);
	pin(PIN_OE, true);
	pin(PIN_RCLK, true);
	spi_init(spi1, 10 * 1000 * 1000);
	spi_set_format(spi1, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
	gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
	gpio_set_function(PIN_SER, GPIO_FUNC_SPI);
	out(RES_N);                             /* before PHI2 runs: no reset */
	gpio_put(PIN_OE, 0);
	gpio_set_function(PIN_PHI2, GPIO_FUNC_PWM);
	pwm_set_clkdiv_int_frac(slice, (uint8_t)(clock_get_hz(clk_sys) / 150000000u), 0);
	pwm_set_wrap(slice, WRAP);
	pwm_set_gpio_level(PIN_PHI2, (WRAP + 1) / 2);
	pwm_set_enabled(slice, true);
	sleep_us(20);
	data = dma_claim_unused_channel(true);
	turn = dma_claim_unused_channel(true);
}

bool stick_start(void)
{
	if (data < 0) pins();
	stick_off();
	for (int tries = 0; tries < 2; tries++) {
		struct sback_rx heard = {0};
		struct sback is;
		bool both = false;

		uart_init(uart0, SBACK_BAUD);
		put(COMMAND, 0xFF);
		put(COMMAND, 0xFB);
		const uint32_t from = time_us_32();
		for (uint32_t k = 0, t; (t = time_us_32() - from) < START_US; k++) {
			if (!both && t > AGAIN_US) {
				both = true;
				put(COMMAND, 0xFC);
				put(COMMAND, 0xF9);
			}
			put((uint8_t)(0x19 + k % 4), (uint8_t)"SNES"[k % 4]);
			/* (one that was up before says so for a moment yet) */
			while (uart_is_readable(uart0)) if (sback_heard(&heard, (uint8_t)uart_get_hw(uart0)->dr, &is) && is.up_ms < t / 1000) return true;
			sleep_us(WORD_US);
		}
	}
	return false;
}

void stick_off(void)
{
	if (data < 0) return;
	/* (first so that neither starts the other) */
	hw_clear_bits(&dma_hw->ch[turn].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
	hw_clear_bits(&dma_hw->ch[data].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
	dma_channel_abort((uint)turn);
	dma_channel_abort((uint)data);
}

static void listen(void)
{
	uart_init(uart0, 3000000);
	dma_channel_config c = dma_channel_get_default_config((uint)data);
	channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
	channel_config_set_read_increment(&c, false);
	channel_config_set_write_increment(&c, true);
	channel_config_set_dreq(&c, uart_get_dreq(uart0, false));
	channel_config_set_chain_to(&c, (uint)turn);
	dma_channel_configure((uint)data, &c, raw, &uart_get_hw(uart0)->dr, RAW, false);
	c = dma_channel_get_default_config((uint)turn);
	channel_config_set_read_increment(&c, false);
	channel_config_set_write_increment(&c, false);
	dma_channel_configure((uint)turn, &c, &dma_hw->ch[data].al2_write_addr_trig, &raw_from, 1, false);
	dma_channel_start((uint)data);
}

static void request(void)
{
	uint8_t q[16 + SFILE_NAME];

	rx.ask.number = ++number;
	rx.ask.from = rx.got;
	rx.result = SFILE_OK;
	put(0x1B, 0);                           /* nowhere in its RAM: slink.h */
	const uint32_t n = sfile_request(q, &rx.ask);
	for (uint32_t i = 0; i < n; i++) put(i ? SFILE_MORE : SFILE_BEGIN, q[i]);
	asked = time_us_32();
}

void stick_ask(const char *path)
{
	stick_off();
	memset(&rx, 0, sizeof rx);
	rx.ring = raw;
	rx.mask = RAW - 1;
	rx.ask.speed = 30;
	strcpy(rx.ask.name, STICK_FOLDER);
	strncat(rx.ask.name, path, sizeof rx.ask.name - sizeof STICK_FOLDER);
	wr = 0;
	starts = false;
	began = moved = time_us_32();
	listen();
	request();
}

uint32_t stick_size(void) { return rx.known ? rx.size : 0; }

enum stick_look stick_look(uint32_t most, void (*take)(uint32_t at, const uint8_t *d, uint32_t n))
{
	const uint32_t now = time_us_32(), new = ((uint32_t)(dma_hw->ch[data].write_addr - (uintptr_t)raw) - wr) & rx.mask;

	wr += new;
	if (new) moved = now;
	const uint32_t there = wr - rx.rd;
	/* (a packet is longer than what is in it) */
	const bool again = sfile_take(&rx, there > RAW || there < most ? wr : rx.rd + most, take);
	if (rx.result == SFILE_NO_FILE) return STICK_NOT_THERE;
	starts |= rx.result == SFILE_STARTS;
	const bool waits = rx.result == SFILE_WAIT || rx.result == SFILE_STARTS;
	if (rx.result && !waits) return STICK_NO_STICK;
	if (!rx.known && now - began > (starts ? SLOW_US : NONE_US)) return STICK_NO_STICK;
	if (rx.known && rx.got >= rx.size) return STICK_COMES;
	if (again || (wr - rx.rd < SFILE_MOST && now - moved > (waits ? WAIT_US : STILL_US) && now - asked > (waits ? WAIT_US : STILL_US))) request();
	return STICK_COMES;
}
