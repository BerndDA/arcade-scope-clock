// One clock sync over Wi-Fi: connect, ask NTP, switch Wi-Fi off again. Runs
// once after startup (and on @sync), on core 0, so the beam isn't disturbed.
// Wi-Fi shares the radio with the pad's Bluetooth link, so it stays off
// otherwise. The time zone (POSIX TZ string) must be set before.
#pragma once

void timeSyncStart(const char *ssid, const char *pass, const char *tz);
bool timeSyncBusy();
