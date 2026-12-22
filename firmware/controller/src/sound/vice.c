/* VICE's SID, see vice.h */
#include "vice.h"

#include <stdio.h>

#include "c64.h"
#include "hardware/sync.h"
#include "mode.h"
#include "pico/stdio/driver.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "sid_bus.h"
#include "tusb.h"
#include "vice_link.h"

#define LEAD_US   15000   /* drawing a list keeps the main loop from vice_poll() for some ms */
#define QUEUE     4096    /* 93 ms of 44.1 kHz digis, 32 KB; when it is full USB holds VICE back */
#define REPORT_US 5000000

static struct vl_write writes[QUEUE] MODE_VAR(vice);
static void (*on_take)(void), (*on_give)(void);
static bool active, armed;
static bool stale;   /* a session is over, but its sender may go on: no keys until the port closes */
static int start_n;
static uint32_t polled, gap_max, report_t;

static void write(uint32_t due, uint8_t reg, uint8_t val) { sid_bus_queue(due, reg, val); }
static void say(const char *text) { printf("%s\n", text); }
static const struct vl_ops ops = {write, sid_bus_flush, sid_bus_model, say};

void vice_init(void (*take)(void), void (*give)(void))
{
	on_take = take;
	on_give = give;
}

bool vice_active(void) { return active; }

static void begin(void)
{
	struct sid_bus_stats bus;
	uint32_t now;

	on_take();
	mode_ram(MODE_VICE);   /* (on_take has ended whatever used it) */
	vl_init(&ops, C64_OUT_CLOCK_HZ, LEAD_US, writes, QUEUE);
	sid_bus_get_stats(&bus, true);
	now = time_us_32();
	polled = report_t = now;
	gap_max = 0;
	active = true;
	vl_rx((const uint8_t *)"SIDB", 4, now);
}

/* The start: 0xFF, which no terminal sends, then SIDB */
bool vice_byte(int c)
{
	static const char start[] = "SIDB";

	if (c == 0xFF) {
		stale = false;
		armed = true;
		start_n = 0;
		return true;
	}
	if (stale) return true;
	if (!armed) return false;
	if (c != start[start_n]) {
		armed = false;
		return false;
	}
	if (!start[++start_n]) {
		armed = false;
		begin();
	}
	return true;
}

const char *vice_stats(void)
{
	static char s[200];
	struct vl_stats st;
	struct sid_bus_stats bus;

	vl_get_stats(&st, true);
	sid_bus_get_stats(&bus, true);
	if (st.margin_min > st.margin_max) st.margin_min = st.margin_max = 0;   /* no record came */
	snprintf(s, sizeof s, "%lu writes, %lu late, %lu early, %lu dropped; margin %ld to %ld us; played up to %lu us late; longest gap %lu us",
	         (unsigned long)st.writes, (unsigned long)st.late, (unsigned long)st.early, (unsigned long)bus.dropped,
	         (long)st.margin_min, (long)st.margin_max, (unsigned long)bus.late_max, (unsigned long)gap_max);
	gap_max = 0;
	return s;
}

void vice_poll(void)
{
	char buf[512];
	uint32_t now = time_us_32();

	if (!active) {
		if (!stdio_usb_connected() && tud_cdc_available()) {   /* what a killed VICE left: not for the console */
			uint32_t irq = save_and_disable_interrupts();
			tud_cdc_read_flush();
			restore_interrupts(irq);
		}
		if (!stdio_usb_connected()) stale = false;
		return;
	}
	if (now - polled > gap_max) gap_max = now - polled;
	polled = now;
	if (!stdio_usb_connected()) vl_disconnect();
	for (int i = 0; i < 8 && vl_active(); i++) {   /* a burst: up to 4 KB, the whole USB buffer */
		int n = vl_room();
		if (n > (int)sizeof buf) n = sizeof buf;
		n = n > 0 ? stdio_usb.in_chars(buf, n) : 0;
		if (n <= 0) break;
		vl_rx((const uint8_t *)buf, n, time_us_32());
	}
	vl_poll(time_us_32());
	if (!vl_active()) {
		active = false;
		stale = true;
		on_give();
		return;
	}
	if (now - report_t >= REPORT_US) {   /* to VICE's log, only when something was wrong */
		struct vl_stats st;
		vl_get_stats(&st, false);
		report_t = now;
		if (st.late || st.early) printf("SID: %s\n", vice_stats());
	}
}
