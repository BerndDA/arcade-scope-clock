/* The cartridge with the DSP-1 at $6000-$7FFF of the banks 00-1F and 80-9F (HiROM): LakeSnes' cart.c, unchanged,
 * is compiled with its cart_read and cart_write renamed (build.js), and these take their place */
#include "cart.h"
#include "smk.h"

uint8_t lake_cart_read(Cart *cart, uint8_t bank, uint16_t adr);
void lake_cart_write(Cart *cart, uint8_t bank, uint16_t adr, uint8_t val);

static bool chip(uint8_t bank, uint16_t adr) { return (bank & 0x7F) < 0x20 && adr >= 0x6000 && adr < 0x8000; }

uint8_t cart_read(Cart *cart, uint8_t bank, uint16_t adr)
{
	if (!chip(bank, adr)) return lake_cart_read(cart, bank, adr);
	return adr < 0x7000 ? smk_dsp_read() : smk_dsp_status();
}

void cart_write(Cart *cart, uint8_t bank, uint16_t adr, uint8_t val)
{
	if (!chip(bank, adr)) lake_cart_write(cart, bank, adr, val);
	else if (adr < 0x7000) smk_dsp_write(val);
}
