/*
 * The SIDKick pico's updater: new firmware over the SID's bus, sent by the clock (../../common/snes/sload.h). The
 * loader starts it, when the clock asks for it or when there is no whole SID. It runs from the RAM. update.c has the
 * rules, here is the chip. The LED, from the first moment on: pulse.h.
 */
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

#include "back.h"
#include "bus.h"
#include "led.h"
#include "pulse.h"
#include "update.h"

static struct update update;

/* No interrupt meanwhile: the bus' writes are lost, and nobody sends any before the answer */
static void __no_inline_not_in_flash_func(erase)(uint32_t at)
{
	const uint32_t irq = save_and_disable_interrupts();
	flash_range_erase(at, FLASH_SECTOR_SIZE);
	restore_interrupts(irq);
}
static void __no_inline_not_in_flash_func(program)(uint32_t at, const uint8_t page[256])
{
	const uint32_t irq = save_and_disable_interrupts();
	flash_range_program(at, page, FLASH_PAGE_SIZE);
	restore_interrupts(irq);
}

/* Core 1: the LED alone. Core 0 stands still up to 0.4 s while a sector is erased. All of it is in the RAM, and it waits
 * by looking at the timer: no alarm, which would be core 0's */
static void light(void)
{
	static struct pulse_led led;
	uint32_t next = time_us_32();

	for (;;) {
		led_set(pulse_next(&led, update.light));
		next += 1000000 / PULSE_HZ;
		while ((int32_t)(time_us_32() - next) < 0) tight_loop_contents();
	}
}

int main(void)
{
	static const struct update_chip chip = { (const uint8_t *)XIP_BASE, erase, program, back_bytes };
	struct bus_write w;

	/* what isn't ours stays an input */
	for (uint p = 0; p < 30; p++) { gpio_init(p); gpio_disable_pulls(p); }
	led_start();
	update_start(&update, &chip);
	multicore_launch_core1(light);
	bus_start();
	uint32_t last = time_us_32();
	while (!update.leave) {
		if (time_us_32() - last > SLOAD_IDLE_US) {
			if (update_sid(&update)) break;
			last = time_us_32();
		}
		back_ready();                   /* the wire is high before the first answer */
		while (!update.leave && bus_take(&w)) if (update_heard(&update, w.adr, w.val)) last = time_us_32();
	}
	if (update.leave == LEAVE && update.light == PULSE_DONE) sleep_ms(PULSE_GREEN_MS);
	multicore_reset_core1();
	sleep_ms(1);                            /* its last colour is out */
	led_set(0);
	sleep_ms(2);                            /* that, and the answer's last bytes */
	back_off();
	watchdog_reboot(0, 0, 0);
	for (;;) tight_loop_contents();
}
