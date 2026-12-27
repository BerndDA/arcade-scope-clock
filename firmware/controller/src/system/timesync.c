/*
 * Wi-Fi, NTP and the clock, see timesync.h.
 *
 * The CYW43 driver runs in the background on core 0 (its interrupt does the
 * Wi-Fi and lwIP work), so nothing here blocks: timesync_poll() walks the
 * connection through its states once per frame. Wi-Fi stays connected and
 * SNTP asks again every hour (SNTP_UPDATE_DELAY in lwipopts.h). A failed or
 * lost connection is retried soon, then less and less often (RETRY).
 */
#include "timesync.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lwip/apps/sntp.h"
#include "lwip/dns.h"
#include "lwip/netif.h"
#include "pico/cyw43_arch.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "settings.h"

#define CONNECT_MS 30000
#define DOWN_MS    2000    /* a join the driver has forgotten: another one's end came after its begin */
#define LEAVE_MS   300     /* from leaving a network to the next join: the chip reports the end of the old one late */
#define Y2000      946684800

enum state { IDLE, CONNECTING, UP, WAIT_RETRY };

static bool chip_ok;
static enum state state = IDLE;
static uint32_t state_ms;
static bool joined;                  /* a join was begun since the start or the last leave() */
static int fails;                    /* in a row */
static uint32_t wait_ms;             /* in WAIT_RETRY */
/* The wait after each failure in a row, the last one from then on: the first join after a start often fails, the next works */
static const uint32_t RETRY[] = {LEAVE_MS, 1000, 3000, 5000, 10000, 60000};
static int64_t offset_us;            /* UTC in us = time_us_64() + offset_us */
static volatile bool time_known;
static volatile bool ntp_news;       /* set by SNTP (background interrupt), printed by poll */
static volatile uint32_t ntp_count;

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }

/* SNTP_SET_SYSTEM_TIME_US: called by lwIP with the Unix time */
void timesync_ntp_set(unsigned long sec, unsigned long us)
{
	offset_us = (int64_t)sec * 1000000 + (int64_t)us - (int64_t)time_us_64();
	time_known = true;
	ntp_count++;
	ntp_news = true;
}

bool timesync_init(void)
{
	if (cyw43_arch_init_with_country(CYW43_COUNTRY_WORLDWIDE)) {
		printf("wifi: the CYW43 chip didn't start\n");
		return false;
	}
	cyw43_arch_enable_sta_mode();
	chip_ok = true;
	return true;
}

static void set_state(enum state s)
{
	state = s;
	state_ms = now_ms();
}

static void stop_sntp(void)
{
	cyw43_arch_lwip_begin();
	if (sntp_enabled()) sntp_stop();
	cyw43_arch_lwip_end();
}

/* Drops the connection, or the join that failed; the next one not before LEAVE_MS */
static void leave(void)
{
	if (!joined) return;
	joined = false;
	stop_sntp();
	cyw43_arch_disable_sta_mode();
	cyw43_arch_enable_sta_mode();
}

static void retry(void)
{
	const int n = (int)(sizeof RETRY / sizeof *RETRY);

	leave();
	wait_ms = RETRY[fails < n ? fails : n - 1];
	fails++;
	set_state(WAIT_RETRY);
}

static void join(void)
{
	printf("wifi: connecting to \"%s\"\n", settings.ssid);
	int auth = settings.pass[0] ? CYW43_AUTH_WPA2_MIXED_PSK : CYW43_AUTH_OPEN;
	if (cyw43_arch_wifi_connect_async(settings.ssid, settings.pass[0] ? settings.pass : NULL, (uint32_t)auth)) {
		printf("wifi: couldn't start connecting\n");
		joined = true;
		retry();
		return;
	}
	joined = true;
	set_state(CONNECTING);
}

void timesync_connect(void)
{
	if (!chip_ok) return;
	const bool was = joined;

	leave();
	fails = 0;
	if (!settings.ssid[0]) set_state(IDLE);
	else if (was) {
		wait_ms = LEAVE_MS;
		set_state(WAIT_RETRY);
	} else join();
}

static void start_sntp(void)
{
	cyw43_arch_lwip_begin();
	sntp_setoperatingmode(SNTP_OPMODE_POLL);
	sntp_setservername(0, "pool.ntp.org");
	sntp_setservername(1, "time.google.com");
	sntp_setservername(2, "time.cloudflare.com");
	sntp_init();
	cyw43_arch_lwip_end();
}

static const char *link_text(int st)
{
	switch (st) {
	case CYW43_LINK_FAIL: return "failed";
	case CYW43_LINK_NONET: return "network not found";
	case CYW43_LINK_BADAUTH: return "wrong password?";
	default: return "lost";
	}
}

void timesync_poll(void)
{
	if (ntp_news) {
		ntp_news = false;
		printf("ntp: ");
		clock_print();
	}
	if (!chip_ok || state == IDLE) return;

	int st = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
	uint32_t age = now_ms() - state_ms;

	switch (state) {
	case CONNECTING:
		if (st == CYW43_LINK_UP) {
			printf("wifi: connected, %s, after %lu ms (%lu ms since the start); asking NTP\n", ip4addr_ntoa(netif_ip4_addr(netif_default)), (unsigned long)age, (unsigned long)now_ms());
			start_sntp();
			set_state(UP);
			fails = 0;
		} else if (st == CYW43_LINK_FAIL || st == CYW43_LINK_NONET || st == CYW43_LINK_BADAUTH || age > CONNECT_MS ||
		           (st == CYW43_LINK_DOWN && age > DOWN_MS)) {
			retry();
			printf("wifi: not connected (%s) after %lu ms, again in %lu ms\n", age > CONNECT_MS ? "timeout" : link_text(st), (unsigned long)age, (unsigned long)wait_ms);
		}
		break;
	case UP:
		if (st != CYW43_LINK_UP) {
			retry();
			printf("wifi: connection %s, again in %lu ms\n", link_text(st), (unsigned long)wait_ms);
		}
		break;
	case WAIT_RETRY:
		if (age > wait_ms) join();
		break;
	default:
		break;
	}
}

const char *timesync_state(void)
{
	if (!chip_ok) return "NO CHIP";
	switch (state) {
	case CONNECTING: return "CONNECTING";
	case UP: return "CONNECTED";
	case WAIT_RETRY: return "RETRY";
	default: return "OFF";
	}
}

int timesync_waves(void)
{
	if (!chip_ok || state == IDLE) return 0;
	return state == UP ? 3 : 1 + (int)(now_ms() / 500 % 3);
}

void clock_set_tz(const char *tz)
{
	setenv("TZ", tz, 1);
	tzset();
}

void clock_now(struct scope_time *t)
{
	uint32_t irq = save_and_disable_interrupts();   /* SNTP sets the 64-bit offset from an interrupt */
	int64_t us = (int64_t)time_us_64() + offset_us;
	restore_interrupts(irq);
	time_t sec = (time_t)(us / 1000000);
	struct tm tm;

	localtime_r(&sec, &tm);
	*t = (struct scope_time){tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_wday, tm.tm_hour, tm.tm_min,
	                         tm.tm_sec, (float)(us % 1000000) / 1e6f, time_known && sec >= Y2000};
}

uint32_t clock_seconds(void)
{
	uint32_t irq = save_and_disable_interrupts();
	int64_t us = (int64_t)time_us_64() + offset_us;
	restore_interrupts(irq);
	return time_known && us / 1000000 >= Y2000 ? (uint32_t)(us / 1000000) : 0;
}

void clock_set_local(int year, int mon, int day, int hour, int min, int sec)
{
	struct tm tm = {0};

	tm.tm_year = year - 1900;
	tm.tm_mon = mon - 1;
	tm.tm_mday = day;
	tm.tm_hour = hour;
	tm.tm_min = min;
	tm.tm_sec = sec;
	tm.tm_isdst = -1;
	offset_us = (int64_t)mktime(&tm) * 1000000 - (int64_t)time_us_64();
	time_known = true;
}

void clock_print(void)
{
	struct scope_time t;

	clock_now(&t);
	if (t.set) printf("time %d-%02d-%02d %02d:%02d:%02d\n", t.year, t.month, t.day, t.hour, t.min, t.sec);
	else printf("time not set yet: @wifi stores a network, @18:30 sets it by hand\n");
}
