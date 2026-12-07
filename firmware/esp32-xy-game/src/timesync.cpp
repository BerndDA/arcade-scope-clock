#include "timesync.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_sntp.h>

static const uint32_t CONNECT_MS = 20000, NTP_MS = 15000;
static volatile bool busy = false;
static char ssid[33], pass[65], tz[64];

static void syncTask(void *) {
  Serial.printf("wifi: connecting to \"%s\" for the time\n", ssid);
  WiFi.mode(WIFI_STA);   // modem sleep stays on: coexistence with Bluetooth needs it
  WiFi.begin(ssid, pass);
  uint32_t t0 = millis();
  wl_status_t st;
  while ((st = WiFi.status()) != WL_CONNECTED && millis() - t0 < CONNECT_MS) delay(100);
  if (st == WL_CONNECTED) {
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    configTzTime(tz, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    t0 = millis();
    while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED && millis() - t0 < NTP_MS) delay(100);
    if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
      time_t now = time(nullptr);
      struct tm tm;
      localtime_r(&now, &tm);
      Serial.printf("wifi: time %d-%02d-%02d %02d:%02d:%02d from NTP\n", tm.tm_year + 1900, tm.tm_mon + 1,
                    tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    } else Serial.println("wifi: no answer from the NTP servers");
    esp_sntp_stop();   // no retries once Wi-Fi is off
  } else {
    Serial.printf("wifi: not connected (%s)\n", st == WL_NO_SSID_AVAIL ? "network not found"
                  : st == WL_CONNECT_FAILED ? "wrong password?" : "timeout");
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  Serial.println("wifi: off");
  busy = false;
  vTaskDelete(nullptr);
}

void timeSyncStart(const char *s, const char *p, const char *z) {
  if (busy || !*s) return;
  busy = true;
  strlcpy(ssid, s, sizeof ssid); strlcpy(pass, p, sizeof pass); strlcpy(tz, z, sizeof tz);
  // Core 0 like the game: the Wi-Fi driver's interrupts land on the core that starts it
  xTaskCreatePinnedToCore(syncTask, "timesync", 4096, nullptr, 1, nullptr, 0);
}

bool timeSyncBusy() { return busy; }
