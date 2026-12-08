#include "pad.h"
#include "timesync.h"
#include <Arduino.h>
#include <NimBLEDevice.h>

static const char *PAD_NAME = "Scope Clock Pad";
static const NimBLEUUID HID_SERVICE((uint16_t)0x1812), HID_REPORT((uint16_t)0x2A4D);
static const int PIN_LED = 2;   // the blue LED on most ESP32 DevKits

static volatile bool connected = false, logReports = false;
static volatile uint8_t buttons = 0;
static volatile uint16_t axisX = 16384, axisY = 16384;
static NimBLEClient *client = nullptr;

void padSetLog(bool on) { logReports = on; }

PadState padState() {
  PadState s = {};
  s.connected = connected;
  if (!connected) return s;
  // The pad's axes are 0 (left/up), 16384 (centre) or 32767 (right/down).
  s.left = axisX < 8192; s.right = axisX > 24576;
  s.up = axisY < 8192; s.down = axisY > 24576;
  s.buttons = buttons;
  return s;
}

// The generic report of ESP32-BLE-Gamepad as the pad configures it:
// 1 byte buttons, X and Y as 16-bit little endian, 1 byte hat = 6 bytes.
static void onReport(NimBLERemoteCharacteristic *, uint8_t *d, size_t len, bool) {
  if (logReports) {
    Serial.print("pad report:");
    for (size_t i = 0; i < len; i++) Serial.printf(" %02x", d[i]);
    Serial.println();
  }
  if (len != 6) return;
  buttons = d[0];
  axisX = d[1] | d[2] << 8;
  axisY = d[3] | d[4] << 8;
}

class ClientCallbacks : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient *, int reason) override {
    connected = false; buttons = 0; axisX = 16384; axisY = 16384;
    Serial.printf("pad: disconnected (reason %d)\n", reason);
  }
};
static ClientCallbacks clientCallbacks;

static bool connectTo(const NimBLEAddress &addr) {
  if (!client) {
    client = NimBLEDevice::createClient();
    client->setClientCallbacks(&clientCallbacks, false);
    client->setConnectTimeout(5000);
  }
  if (!client->connect(addr)) { Serial.println("pad: connect failed"); return false; }
  // HID reports need an encrypted link: pair (Just Works) and keep the bond.
  if (!client->secureConnection()) { Serial.println("pad: pairing failed"); client->disconnect(); return false; }
  NimBLERemoteService *svc = client->getService(HID_SERVICE);
  if (!svc) { Serial.println("pad: no HID service"); client->disconnect(); return false; }
  int n = 0;
  for (NimBLERemoteCharacteristic *c : svc->getCharacteristics(true))
    if (c->getUUID() == HID_REPORT && c->canNotify() && c->subscribe(true, onReport)) n++;
  if (!n) { Serial.println("pad: no input report"); client->disconnect(); return false; }
  connected = true;
  Serial.printf("pad: connected, %d report(s)\n", n);
  return true;
}

static void padTask(void *) {
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);   // the name may only be in the scan response
  scan->setInterval(100); scan->setWindow(99);
  bool said = false;
  // After the serial port is up and the help printed (and the time sync begun), so the log shows the search
  vTaskDelay(pdMS_TO_TICKS(1000));
  for (;;) {
    if (connected) { digitalWrite(PIN_LED, HIGH); vTaskDelay(pdMS_TO_TICKS(200)); continue; }
    // Not during the Wi-Fi time sync: Wi-Fi has the radio then, and the scan's
    // records of every device around plus Wi-Fi's buffers ran the heap out
    if (timeSyncBusy()) { vTaskDelay(pdMS_TO_TICKS(200)); continue; }
    if (!said) { Serial.println("pad: searching for \"Scope Clock Pad\""); said = true; }
    digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    NimBLEScanResults res = scan->getResults(1500, false);
    const NimBLEAdvertisedDevice *found = nullptr;
    for (int i = 0; i < res.getCount(); i++)
      if (res.getDevice(i)->getName() == PAD_NAME) { found = res.getDevice(i); break; }
    if (found) {
      NimBLEAddress addr = found->getAddress();
      scan->clearResults();
      Serial.printf("pad: found %s\n", addr.toString().c_str());
      if (connectTo(addr)) said = false;
      else vTaskDelay(pdMS_TO_TICKS(1000));
    } else scan->clearResults();
  }
}

void padBegin() {
  pinMode(PIN_LED, OUTPUT);
  NimBLEDevice::init("Scope Clock XY");
  NimBLEDevice::setPower(9);
  NimBLEDevice::setSecurityAuth(true, false, true);   // bond, no MITM (the pad has no display), secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  // Above the game (2) and the tune player (3): it mostly waits on the radio, but
  // the steps of a connection (pairing, service discovery) must follow each other
  // quickly. At 1, behind a real-time tune, the link timed out and dropped.
  xTaskCreatePinnedToCore(padTask, "pad", 6144, nullptr, 4, nullptr, 0);
}
