/*
 * Scope video: a separate firmware for the clock's controller (Pico 2 W) that
 * shows video from the Mac as filled rings (tools/play.js). Core 1 draws
 * (vbeam.c), core 0 takes the frames from USB or Wi-Fi (wifi.c). No Bluetooth or SID.
 * make flash in ../controller brings the clock back.
 *
 * A frame over USB (CDC, little endian):
 *   "SCV1", u16 rings (1..256), u16 steps (512, or 256: 0 too), f32 r, f32 gx,
 *   f32 gy, then rings x steps / 8 bytes (vbeam.h: bit k of a ring = step k from octant 0's start).
 *   "SCL1": lines instead of rings, the floats are w, h, e (vbeam.h).
 * Until the first one arrives: a test frame, a polar checkerboard.
 */
#include <stdio.h>
#include <string.h>

#include "../../controller/src/settings.h"
#include "hardware/clocks.h"
#include "hardware/flash.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include "vbeam.h"
#include "wifi.h"

#define HEAD 20

static void test_frame(void)
{
	struct vframe *f = vbeam_frame_begin();

	f->lines = false;
	f->rings = 128;
	f->steps = VB_STEPS;
	f->r = 0.9f;
	f->gx = f->gy = 1.0f;
	memset(f->bits, 0, sizeof f->bits);
	for (int i = 0; i < f->rings; i++)
		for (int k = 0; k < VB_STEPS; k++)
			if (((i / 16) + (k / (VB_STEPS / 16))) & 1) f->bits[i * VB_RING_BYTES + k / 8] |= (uint8_t)(1u << (k % 8));
	vbeam_frame_publish(f);
}

/* The clock's settings in flash, read only: the calibration of the circle generator (@cal), the Wi-Fi.
 * Layout as ../controller/src/settings.c: magic, version, struct settings, FNV-1a checksum. */
#define CLOCK_SETTINGS (XIP_BASE + PICO_FLASH_SIZE_BYTES - 4 * FLASH_SECTOR_SIZE)
#define CLOCK_MAGIC    0x53434C4Bu
#define CLOCK_VERSION  9

static struct settings s;

static bool clock_settings(void)
{
	const uint8_t *p = (const uint8_t *)CLOCK_SETTINGS;
	uint32_t magic, version, check, h = 2166136261u;

	memcpy(&magic, p, 4);
	memcpy(&version, p + 4, 4);
	memcpy(&s, p + 8, sizeof s);
	memcpy(&check, p + ((8 + sizeof s + 3) & ~3u), 4);
	for (size_t i = 0; i < sizeof s; i++) h = (h ^ p[8 + i]) * 16777619u;
	if (magic != CLOCK_MAGIC || version != CLOCK_VERSION || check != h) {
		memset(&s, 0, sizeof s);
		return false;
	}
	s.ssid[sizeof s.ssid - 1] = 0;
	s.pass[sizeof s.pass - 1] = 0;
	return true;
}

static float f32(const uint8_t *p)
{
	float v;
	memcpy(&v, p, 4);
	return v;
}

int main(void)
{
	set_sys_clock_khz(160000, true);   /* 16 MHz steps: an even divider */
	stdio_init_all();
	bool cal = clock_settings();
	int phase = s.cal_phase;
	float yx = 1.0f + (float)s.cal_yx / 1000.0f, size = 1.0f + (float)s.cal_size / 1000.0f;
	vbeam_start(phase, yx, size);
	test_frame();
	wifi_start(s.ssid, s.pass);

	static uint8_t head[HEAD];
	int hn = 0;                  /* header bytes so far; HEAD: the rings are coming */
	struct vframe *f = NULL;
	uint32_t need = 0, got = 0, frames = 0, bad = 0;
	uint32_t stat_t = to_ms_since_boot(get_absolute_time());

	bool cal_told = false;
	for (;;) {
		wifi_poll();
		uint8_t buf[512];
		uint32_t n = tud_cdc_connected() && tud_cdc_available() ? tud_cdc_read(buf, sizeof buf) : 0;
		for (uint32_t i = 0; i < n;) {
			if (hn < HEAD) {   /* the header; "SCV1" first, so a lost byte finds its way back */
				head[hn++] = buf[i++];
				if (hn <= 4 && head[hn - 1] != "SCV1"[hn - 1] && !(hn == 3 && head[2] == 'L')) {
					hn = head[hn - 1] == 'S';
					if (hn) head[0] = 'S';
					continue;
				}
				if (hn == HEAD) {
					int rings = head[4] | head[5] << 8, steps = head[6] | head[7] << 8;
					if (!steps) steps = VB_STEPS / 2;
					if (rings < 1 || rings > VB_MAX_RINGS || (steps != VB_STEPS && steps != VB_STEPS / 2)) {
						bad++;
						hn = 0;
						continue;
					}
					f = vbeam_frame_begin();
					f->rings = rings;
					f->steps = steps;
					f->r = f32(head + 8);
					f->gx = f32(head + 12);
					f->gy = f32(head + 16);
					f->lines = head[2] == 'L';
					f->w = f->r;
					f->h = f->gx;
					f->e = f->gy;
					need = (uint32_t)(rings * steps / 8);
					got = 0;
				}
				continue;
			}
			uint32_t take = n - i < need - got ? n - i : need - got;
			memcpy(f->bits + got, buf + i, take);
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
				printf("scope-video: %lu frames in, %lu shown, %lu sweeps, %lu bad headers; slowest refill %lu us, %lu late; Wi-Fi %s\n",
				       (unsigned long)frames, (unsigned long)st.frames, (unsigned long)st.sweeps, (unsigned long)bad,
				       (unsigned long)st.fill_us, (unsigned long)st.late, wifi_state());
			if (tud_cdc_connected() && !cal_told) {
				printf("scope-video: calibration %s: phase %+d (0.5 us), Y/X %+.1f %%, size %+.1f %%\n",
				       cal ? "from the clock's settings" : "not found, defaults", phase, (double)(yx - 1.0f) * 100.0, (double)(size - 1.0f) * 100.0);
				cal_told = true;
			}
			stat_t = now;
		}
		if (!n) tight_loop_contents();
	}
}
