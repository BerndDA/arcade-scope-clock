/* Where a race's picture takes its time (cmake -DPROFILE=1, console key h, tools/profile.py): the running program's
 * address 20,000 times a second, counted in steps of 64 bytes */
#include "profile.h"

#ifdef KART_PROFILE
#include <stdio.h>
#include <string.h>

#include "hardware/structs/systick.h"
#include "pico/stdlib.h"

#define FLASH 10000             /* 640 KB, then the RAM's code */
static uint16_t count[FLASH + 1100];
static volatile bool on;

void __attribute__((used)) profile_sample(const uint32_t *f)
{
	const uint32_t p = f[6], i = p < 0x20000000 ? (p - 0x10000000) >> 6 : FLASH + ((p - 0x20000000) >> 6);
	if (on && i < sizeof count / sizeof count[0]) count[i]++;
}
void __attribute__((naked)) isr_systick(void) { __asm volatile("mrs r0, msp\n b profile_sample\n"); }

void profile_on(bool now)
{
	if (!systick_hw->csr) { systick_hw->rvr = 7499; systick_hw->cvr = 0; systick_hw->csr = 7; }
	on = now;
}
void profile_print(void)
{
	for (uint32_t i = 0; i < sizeof count / sizeof count[0]; i++) if (count[i]) {
		printf("h %x %u\n", (unsigned)(i < FLASH ? 0x10000000 + i * 64 : 0x20000000 + (i - FLASH) * 64), count[i]);
		sleep_us(300);
	}
	memset(count, 0, sizeof count);
}
#endif
