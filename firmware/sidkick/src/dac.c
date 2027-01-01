/* dac.h */
#include "dac.h"

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "pico.h"

#include "bus.pio.h"
#include "pins.h"

static uint32_t __attribute__((aligned(4 * DAC_RING))) ring[DAC_RING];
static int channel;
static uint sm;
static uint32_t played;

void __not_in_flash_func(dac_put)(uint32_t at, int16_t left, int16_t right) { ring[at % DAC_RING] = (uint32_t)(uint16_t)right << 16 | (uint16_t)left; }

uint32_t __not_in_flash_func(dac_played)(void)
{
	const uint32_t now = (dma_hw->ch[channel].read_addr - (uint32_t)ring) / 4;
	played += (now - played) % DAC_RING;
	return played;
}

static uint32_t divider(uint32_t hz) { return (uint32_t)(((uint64_t)clock_get_hz(clk_sys) * 256 + hz * 32) / (hz * 64)); }

void dac_rate(uint32_t hz, int faster)
{
	const uint32_t div = divider(hz) - (uint32_t)(faster * (int)(clock_get_hz(clk_sys) / 150000000));
	pio_sm_set_clkdiv_int_frac8(pio1, sm, div >> 8, (uint8_t)div);
}

uint32_t dac_hz256(uint32_t hz) { return (uint32_t)((uint64_t)clock_get_hz(clk_sys) * 1024 / divider(hz)); }

void dac_start(void)
{
	sm = (uint)pio_claim_unused_sm(pio1, true);
	const uint at = (uint)pio_add_program(pio1, &i2s_program);
	pio_sm_config c = i2s_program_get_default_config(at);
	sm_config_set_out_pins(&c, PIN_DIN, 1);
	sm_config_set_sideset_pins(&c, PIN_BCK);
	sm_config_set_out_shift(&c, false, true, 32);
	sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
	const uint32_t div = divider(32000);
	sm_config_set_clkdiv_int_frac8(&c, div >> 8, (uint8_t)div);
	pio_gpio_init(pio1, PIN_DIN);
	pio_gpio_init(pio1, PIN_BCK);
	pio_gpio_init(pio1, PIN_LRCK);
	pio_sm_init(pio1, sm, at, &c);
	pio_sm_set_consecutive_pindirs(pio1, sm, PIN_BCK, 2, true);
	pio_sm_set_consecutive_pindirs(pio1, sm, PIN_DIN, 1, true);
	pio_sm_exec(pio1, sm, pio_encode_jmp(at + i2s_offset_start));

	channel = dma_claim_unused_channel(true);
	dma_channel_config d = dma_channel_get_default_config((uint)channel);
	channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
	channel_config_set_dreq(&d, pio_get_dreq(pio1, sm, true));
	channel_config_set_ring(&d, false, 12);         /* 4 KB, the ring */
	dma_channel_configure((uint)channel, &d, &pio1->txf[sm], ring, dma_encode_endless_transfer_count(), true);
	pio_sm_set_enabled(pio1, sm, true);
}
_Static_assert(sizeof ring == 1 << 12, "the DMA's ring");
