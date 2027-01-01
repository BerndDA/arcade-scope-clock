/* fast.h */
#include "fast.h"

#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "hardware/vreg.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"

/* The flash at a quarter of it, 75 MHz as before, its cache empty */
static void __no_inline_not_in_flash_func(flash_slower)(void)
{
	const uint32_t was = save_and_disable_interrupts();
	rom_connect_internal_flash();
	rom_flash_exit_xip();
	rom_flash_select_xip_read_mode(BOOTROM_XIP_MODE_EBH_QUAD, 4);
	rom_flash_flush_cache();
	restore_interrupts(was);
}

void fast_start(void)
{
	flash_slower();
	vreg_set_voltage(VREG_VOLTAGE_1_30);
	sleep_ms(2);
	set_sys_clock_khz(300000, true);
}
