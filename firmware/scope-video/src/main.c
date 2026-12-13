/*
 * Scope video: a separate firmware for the clock's controller (Pico 2 W) that
 * shows video from the Mac as filled rings (tools/play.js). Core 1 draws
 * (vbeam.c), core 0 takes the frames from USB. No Wi-Fi, Bluetooth or SID.
 * make flash in ../controller brings the clock back.
 *
 * A frame over USB (CDC, little endian):
 *   "SCV1", u16 rings (1..256), u16 0, f32 r, f32 gx, f32 gy, then rings x 32
 *   bytes (vbeam.h: bit k of a ring = step k from octant 0's start).
 * Until the first one arrives: a test frame, a polar checkerboard.
 */
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include "vbeam.h"

#define HEAD 20

static void test_frame(void)
{
	struct vframe *f = vbeam_frame_begin();

	f->rings = 128;
	f->r = 0.9f;
	f->gx = f->gy = 1.0f;
	memset(f->bits, 0, sizeof f->bits);
	for (int i = 0; i < f->rings; i++)
		for (int k = 0; k < VB_STEPS; k++)
			if (((i / 16) + (k / 16)) & 1) f->bits[i][k / 8] |= (uint8_t)(1u << (k % 8));
	vbeam_frame_publish(f);
}

static float f32(const uint8_t *p)
{
	float v;
	memcpy(&v, p, 4);
	return v;
}

int main(void)
{
	set_sys_clock_khz(160000, true);   /* 8 MHz steps: an even divider */
	stdio_init_all();
	vbeam_start();
	test_frame();

	static uint8_t head[HEAD];
	int hn = 0;                  /* header bytes so far; HEAD: the rings are coming */
	struct vframe *f = NULL;
	uint32_t need = 0, got = 0, frames = 0, bad = 0;
	uint32_t stat_t = to_ms_since_boot(get_absolute_time());

	for (;;) {
		uint8_t buf[512];
		uint32_t n = tud_cdc_connected() && tud_cdc_available() ? tud_cdc_read(buf, sizeof buf) : 0;
		for (uint32_t i = 0; i < n;) {
			if (hn < HEAD) {   /* the header; "SCV1" first, so a lost byte finds its way back */
				head[hn++] = buf[i++];
				if (hn <= 4 && head[hn - 1] != "SCV1"[hn - 1]) {
					hn = head[hn - 1] == 'S';
					if (hn) head[0] = 'S';
					continue;
				}
				if (hn == HEAD) {
					int rings = head[4] | head[5] << 8;
					if (rings < 1 || rings > VB_MAX_RINGS) {
						bad++;
						hn = 0;
						continue;
					}
					f = vbeam_frame_begin();
					f->rings = rings;
					f->r = f32(head + 8);
					f->gx = f32(head + 12);
					f->gy = f32(head + 16);
					need = (uint32_t)rings * VB_RING_BYTES;
					got = 0;
				}
				continue;
			}
			uint32_t take = n - i < need - got ? n - i : need - got;
			memcpy((uint8_t *)f->bits + got, buf + i, take);
			got += take;
			i += take;
			if (got == need) {
				vbeam_frame_publish(f);
				frames++;
				hn = 0;
			}
		}

		uint32_t now = to_ms_since_boot(get_absolute_time());
		if (now - stat_t >= 5000) {
			struct vbeam_stats st;
			vbeam_get_stats(&st, true);
			if (tud_cdc_connected())
				printf("scope-video: %lu frames in, %lu shown, %lu sweeps, %lu bad headers; slowest refill %lu us, %lu late\n",
				       (unsigned long)frames, (unsigned long)st.frames, (unsigned long)st.sweeps, (unsigned long)bad,
				       (unsigned long)st.fill_us, (unsigned long)st.late);
			stat_t = now;
		}
		if (!n) tight_loop_contents();
	}
}
