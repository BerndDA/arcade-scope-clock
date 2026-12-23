/* The run of common/snes/test/game.h (menus, then a race) on the Pico without waiting: each part's time over 100
 * frames, and the memory's checksums, which the Mac's run (make measure) must have too. Again and again, over USB */
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "pico/stdlib.h"

#include "console.h"
#include "game.h"
#include "sum.h"

extern const uint8_t kart_rom[], kart_ipl[];
static uint8_t __attribute__((aligned(4))) ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4];
static struct console con;

static uint32_t __not_in_flash_func(us)(void) { return time_us_32(); }

int main(void)
{
	stdio_init_all();
	con_clock = us;
	for (;;) {
		while (!stdio_usb_connected()) sleep_ms(100);
		sleep_ms(500);
		con.rom = kart_rom; con.ram = ram; con.vram = vram; con.aram = aram;
		con_reset(&con, kart_ipl);
		uint32_t all = 0, most = 0, late = 0, sound = 0;
		static uint16_t each[100];
		printf("start %lu MHz\n", (unsigned long)(clock_get_hz(clk_sys) / 1000000));
		for (int i = 1; i <= 3000; i++) {
			con_spc_time = 0;
			const uint32_t t0 = us();
			con_frame(&con, keys(i));
			const uint32_t t = us() - t0;
			all += t; sound += con_spc_time;
			if (t > most) most = t;
			if (t > 16639) late++;
			each[(i - 1) % 100] = (uint16_t)(t > 65535 ? 65535 : t);
			if (i % 100) continue;
			for (int a = 1; a < 100; a++) { const uint16_t v = each[a]; int b = a; for (; b && each[b - 1] > v; b--) each[b] = each[b - 1]; each[b] = v; }
			printf("%d %08lx us %lu sound %lu p95 %u most %lu late %lu\n", i, (unsigned long)sum(&con), (unsigned long)(all / 100), (unsigned long)(sound / 100), each[94], (unsigned long)most, (unsigned long)late);
			all = most = late = sound = 0;
		}
		puts("end");
		sleep_ms(2000);
	}
}
