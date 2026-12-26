/* See install.h */
#include "install.h"

#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "boot.h"
#include "crc32.h"
#include "fetch.h"
#include "hardware/flash.h"
#include "hardware/structs/qmi.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"

#define RING (2 * INSTALL_BLOCK)
#define PART 0x4000u             /* written at once: the radio is served in between */
#define ROOM (BOOT_KART_END - BOOT_KART_AT)

static const uint8_t *flash(uint32_t at) { return (const uint8_t *)(XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE + at); }

/* From RAM; the flash's reading put back as it was: why, settings.c's write_page() */
static void __no_inline_not_in_flash_func(burn)(uint32_t at, const uint8_t *d, uint32_t n)
{
	const uint32_t timing = qmi_hw->m[0].timing, rcmd = qmi_hw->m[0].rcmd, rfmt = qmi_hw->m[0].rfmt;

	if (d) flash_range_program(at, d, n);
	else flash_range_erase(at, n);
	__dsb();
	qmi_hw->m[0].timing = timing;
	qmi_hw->m[0].rcmd = rcmd;
	qmi_hw->m[0].rfmt = rfmt;
	__dsb();
}
static void write(uint32_t at, const uint8_t *d, uint32_t n)      /* d NULL: erased */
{
	const uint32_t irq = save_and_disable_interrupts();
	beam_hold();
	burn(at, d, n);
	beam_hold_end();
	restore_interrupts(irq);
	watchdog_update();
}

/* So many bytes of the file have come, or not */
static bool wait_for(uint32_t n)
{
	while (fetch_got() < n) {
		if (fetch_poll() != FETCH_BUSY) return fetch_got() >= n;
		watchdog_update();
		sleep_us(100);
	}
	return true;
}

static bool failed(const char *why)
{
	printf("load: %s\n", why);
	fetch_stop();
	return false;
}

bool install_game(const char *url, uint32_t size, uint32_t crc, uint8_t *ram, void (*step)(uint32_t done, uint32_t of))
{
	uint8_t *const first = ram + RING;      /* the first sector, for the end */
	uint32_t waited = 0, erased = 0, wrote = 0, t = time_us_32(), u;
	const uint32_t from = t;
#define TOOK(what) (u = time_us_32(), what += u - t, t = u)

	if (size < FLASH_SECTOR_SIZE || size > ROOM) return failed("an odd size");
	fetch_stream(url, ram, RING);
	if (!wait_for(1)) return failed(fetch_error());
	if (fetch_size() != size) return failed("another size than in the list");
	for (uint32_t at = 0; at < size; at += INSTALL_BLOCK) {
		uint8_t *const d = ram + at % RING;
		const uint32_t n = size - at < INSTALL_BLOCK ? size - at : INSTALL_BLOCK, whole = (n + FLASH_PAGE_SIZE - 1) & ~(FLASH_PAGE_SIZE - 1);
		if (!wait_for(at + n)) return failed(fetch_error());
		TOOK(waited);
		memset(d + n, 0xFF, whole - n);
		step(at, size);
		t = time_us_32();
		write(BOOT_KART_AT + at, NULL, (n + FLASH_SECTOR_SIZE - 1) & ~(FLASH_SECTOR_SIZE - 1));
		TOOK(erased);
		uint32_t k = 0;
		if (!at) memcpy(first, d, k = FLASH_SECTOR_SIZE);
		for (uint32_t m; k < whole; k += m) {
			m = whole - k < PART ? whole - k : PART;
			write(BOOT_KART_AT + at + k, d + k, m);
		}
		TOOK(wrote);
		fetch_used(n);
	}
	fetch_stop();
	step(size, size);
	t = time_us_32();
	if (crc32_on(crc32(first, FLASH_SECTOR_SIZE), flash(BOOT_KART_AT + FLASH_SECTOR_SIZE), size - FLASH_SECTOR_SIZE) != crc) return failed("not what was sent");
	/* the vectors in the very first page: the last of all */
	for (int k = (int)(FLASH_SECTOR_SIZE - FLASH_PAGE_SIZE); k >= 0; k -= (int)FLASH_PAGE_SIZE) write(BOOT_KART_AT + (uint32_t)k, first + k, FLASH_PAGE_SIZE);
	if (memcmp(flash(BOOT_KART_AT), first, FLASH_SECTOR_SIZE)) {
		write(BOOT_KART_AT, NULL, FLASH_SECTOR_SIZE);
		return failed("its start isn't right");
	}
	u = time_us_32();
	printf("load: %lu bytes in %lu ms: waited %lu, erased %lu, written %lu, looked at %lu\n", (unsigned long)size, (unsigned long)((u - from) / 1000),
	       (unsigned long)(waited / 1000), (unsigned long)(erased / 1000), (unsigned long)(wrote / 1000), (unsigned long)((u - t) / 1000));
	return true;
}
