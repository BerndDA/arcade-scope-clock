/*
 * The boot loader: starts the clock, or the program the last one noted (../common/boot/boot.h). The boot ROM maps a
 * partition to the start of the flash, so every program is linked to 0x10000000 as if it were alone. Runs from RAM.
 * Without a program that starts: the USB drive (BOOTSEL).
 */
#include "boot.h"

#include "hardware/timer.h"
#include "pico/bootrom.h"

static uint8_t __attribute__((aligned(4))) work[4096];

static void start(uint32_t at, uint32_t end)
{
	BOOT_TOOK = time_us_32();
	if (boot_has(at)) rom_chain_image(work, sizeof work, XIP_BASE + at, end - at);   /* returns only if it fails */
}

int main(void)
{
	const uint32_t note = BOOT_NOTE;
	BOOT_NOTE = 0;
	if (note == (BOOT_MAGIC | BOOT_KART)) start(BOOT_KART_AT, BOOT_KART_END);
	start(BOOT_CLOCK_AT, BOOT_KART_AT);
	rom_reset_usb_boot(0, 0);
}
