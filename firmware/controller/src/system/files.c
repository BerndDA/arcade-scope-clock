/* The stick or the server, see files.h */
#include "files.h"

#include <stdio.h>
#include <string.h>

#include "keep.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "sid_bus.h"
#include "timesync.h"

#define SKIP_US 60000000ull

static uint64_t stick_skip;          /* not before */
static bool any_yet;
static enum files_from came;

bool files_stick(void) { return sid_bus_is_snes() && time_us_64() >= stick_skip; }
void files_stick_failed(const char *why)
{
	printf("files: %s; not asked for a minute\n", why);
	stick_skip = time_us_64() + SKIP_US;
}
void files_stick_again(void) { stick_skip = 0; }
bool files_any(void) { return settings.server[0] || files_stick(); }
bool files_or_stick(void) { return files_any() || keep_expected(); }
bool files_ready(void) { return files_stick() || (settings.server[0] && !strcmp(timesync_state(), "CONNECTED")); }

void files_came_from(enum files_from f) { came = f; any_yet = true; }
enum files_from files_from(void) { return came; }
const char *files_name(void)
{
	return (any_yet ? came == FROM_STICK : files_stick()) || !settings.server[0] ? "the USB stick" : settings.server;
}
