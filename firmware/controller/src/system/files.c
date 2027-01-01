/* The pad or the server, see files.h */
#include "files.h"

#include <stdio.h>
#include <string.h>

#include "keep.h"
#include "pad.h"
#include "padlink.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "sid_bus.h"
#include "timesync.h"

#define SURE_US 60000000ull          /* its Wi-Fi goes off 2 minutes after the last use: before that, ask again */
#define WAIT_US 9000000ull           /* for it to join */
#define SKIP_US 60000000ull

static uint64_t asked, used, skip;   /* skip: not before */
static uint64_t stick_skip;
static bool was_there, any_yet;
static enum files_from came;
static char failed[48];              /* why, the last time */

static bool connected(void) { return pad_files(NULL) != PAD_FILES_NONE; }
bool files_stick(void) { return sid_bus_is_snes() && time_us_64() >= stick_skip; }
void files_stick_failed(const char *why)
{
	printf("files: %s; not asked for a minute\n", why);
	stick_skip = time_us_64() + SKIP_US;
}
void files_stick_again(void) { stick_skip = 0; }
bool files_any(void) { return settings.server[0] || connected() || files_stick(); }
bool files_or_stick(void) { return files_any() || keep_expected(); }
bool files_ready(void) { return files_stick() || ((settings.server[0] || connected()) && !strcmp(timesync_state(), "CONNECTED")); }
bool files_pad(void) { return connected() && settings.ssid[0] && time_us_64() >= skip; }

bool files_pad_new(void)
{
	const bool is = connected(), fresh = is && !was_there;

	if (is != was_there) skip = used = asked = 0;
	was_there = is;
	return fresh;
}

void files_pad_failed(const char *why)
{
	printf("files: the gamepad: %s%s\n", why, settings.server[0] ? "; from the server for a minute" : "");
	snprintf(failed, sizeof failed, "%s", why);
	skip = time_us_64() + SKIP_US;
	used = 0;
}

const char *files_pad_why(void)
{
	static char s[96];

	if (!connected()) return "no gamepad connected, or its firmware has no files";
	if (!settings.ssid[0]) return "no Wi-Fi network stored: @wifi";
	if (time_us_64() >= skip) return failed;
	snprintf(s, sizeof s, "the gamepad: %s; asked again in %d s", failed, (int)((skip - time_us_64()) / 1000000) + 1);
	return s;
}

void files_pad_used(void) { used = time_us_64(); }

static bool sure(uint32_t *ip) { return pad_files(ip) == PAD_FILES_SERVES && used && time_us_64() - used < SURE_US; }

enum files_find files_pad_find(char *host, size_t n)
{
	uint32_t ip;

	if (!files_pad()) return FILES_NOWHERE;
	if (asked) {
		const enum pad_files s = pad_files(&ip);
		const bool late = time_us_64() - asked > WAIT_US;
		if (s == PAD_FILES_ASKED && !late) return FILES_WAIT;
		asked = 0;
		if (s == PAD_FILES_SERVES) used = time_us_64();
		else {
			files_pad_failed(s == PAD_FILES_NO_CARD ? "no SD card" : s == PAD_FILES_ASKED ? "no answer" : "no Wi-Fi");
			return FILES_NOWHERE;
		}
	}
	if (!sure(&ip)) {
		asked = time_us_64();
		pad_files_ask(settings.ssid, settings.pass);
		return FILES_WAIT;
	}
	snprintf(host, n, "%u.%u.%u.%u:%u", (unsigned)(ip & 255), (unsigned)(ip >> 8 & 255), (unsigned)(ip >> 16 & 255), (unsigned)(ip >> 24), PADLINK_PORT);
	return FILES_AT;
}

uint32_t files_pad_ip(void)
{
	uint32_t ip;
	return files_pad() && sure(&ip) ? ip : 0;
}

void files_came_from(enum files_from f) { came = f; any_yet = true; }
enum files_from files_from(void) { return came; }
const char *files_name(void)
{
	if (any_yet ? came == FROM_STICK : files_stick()) return "the USB stick";
	return (any_yet ? came == FROM_PAD : files_pad()) || !settings.server[0] ? "the gamepad" : settings.server;
}
