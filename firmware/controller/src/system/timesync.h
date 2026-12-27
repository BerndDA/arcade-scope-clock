/*
 * The clock: UTC kept as an offset to the Pico's microsecond timer, set by
 * NTP (lwIP's SNTP, every hour while Wi-Fi is up) or by hand, shown in the
 * time zone from the settings (a POSIX TZ string: summer time switches by
 * itself). No battery: unknown after a power cut until the first sync.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "scope.h"

/* The Wi-Fi chip; false if it didn't start */
bool timesync_init(void);
/* Connect to the stored network (again); nothing without one */
void timesync_connect(void);
/* Call often (every frame): the connection steps and the log lines */
void timesync_poll(void);
/* For the menu: "CONNECTED", "CONNECTING", "RETRY", "OFF" (no network) or "NO CHIP" */
const char *timesync_state(void);
/* For the mark on the screen (scope_radio_mark): 3 waves while connected; 1, 2, 3 in turn while
 * it connects or waits to try again; 0 without a network */
int timesync_waves(void);

void clock_set_tz(const char *tz);
/* Local time now; t->set false while the time is unknown */
void clock_now(struct scope_time *t);
/* Seconds since 1970, UTC; 0 while the time is unknown */
uint32_t clock_seconds(void);
/* Set by hand from local time */
void clock_set_local(int year, int mon, int day, int hour, int min, int sec);
void clock_print(void);
