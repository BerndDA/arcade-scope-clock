// ODROID-GO as a Bluetooth LE gamepad (HID over GATT) for the Arcade Scope Clock.
//
// The clock's Pico 2 W pairs with it through BTstack; macOS, Windows and Linux see a standard
// gamepad too (System Settings > Bluetooth), so it also drives the simulator in a browser.
//
// Reported as: X/Y axes from the d-pad (plus the same as a hat switch) and six buttons:
//   1 A, 2 B, 3 Select, 4 Start, 5 Menu, 6 Volume
// In a browser that is buttons[0..5] and axes[0..1]: the games use axis 0 for left/right and
// buttons 0/1 (A/B) to fire.
//
// The blue LED blinks while it waits for a connection and stays on when connected. The speaker
// stays silent.
//
// The display (screen.cpp) shows a card the clock writes to the pad when its scene changes (the
// SID tune, the game, the clock face): a service of its own, "Scope Clock Card". Drawn once by a
// task below the loop's priority; the backlight goes out 30 s later, Volume lights it again.
//
// Its SD card can hold the clock's files: files.cpp serves them over Wi-Fi when the clock asks.

#include <Arduino.h>
#include <BleGamepad.h>
#include <NimBLEDevice.h>
#include <esp_wifi.h>
#include "files.h"
#include "screen.h"

// ODROID-GO pins (Hardkernel's odroid-go library). The buttons pull low when pressed; the d-pad is
// two resistor ladders on ADC inputs.
constexpr int PIN_A = 32, PIN_B = 33, PIN_SELECT = 27, PIN_START = 39, PIN_MENU = 13, PIN_VOLUME = 0;
constexpr int PIN_JOY_X = 34, PIN_JOY_Y = 35;
constexpr int PIN_LED = 2, PIN_SPEAKER = 25, PIN_SPEAKER_EN = 26;
constexpr int PIN_BATTERY = 36;              // through a 2:1 divider

constexpr int AXIS_MIN = 0, AXIS_MAX = 32767, AXIS_MID = 16384;

// The card service: the clock writes a card in chunks (write without response), each with a header
// byte: 0x80 the first chunk, 0x40 the last. The card's text format is in screen.cpp. The UUIDs
// are the controller's too (firmware/controller/src/system/pad.c).
static const char *CARD_SERVICE = "5c0c1a00-7d1e-4b8a-9f3e-0d6a5c0c1a00";
static const char *CARD_CHAR = "5c0c1a01-7d1e-4b8a-9f3e-0d6a5c0c1a00";
class CardWrites : public NimBLECharacteristicCallbacks {
  uint8_t *buf = (uint8_t *)malloc(SCREEN_CARD_MAX);   // the heap: 21 KB
  size_t len = 0;
  bool open = false;
  uint32_t startedAt = 0;

  // NimBLE's host task (core 0): only collects the chunks; screen.cpp's task draws
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    const NimBLEAttValue v = c->getValue();
    if (v.size() < 1) return;
    const uint8_t head = v[0];
    if (head & 0x80) { len = 0; open = true; startedAt = millis(); }
    if (!open || !buf) return;               // a chunk without its start
    size_t n = v.size() - 1;
    if (len + n > SCREEN_CARD_MAX) n = SCREEN_CARD_MAX - len;
    memcpy(buf + len, v.data() + 1, n);
    len += n;
    if (head & 0x40) {
      open = false;
      screenCard(buf, len);
      Serial.printf("card: %u bytes in %lu ms\n", (unsigned)len, (unsigned long)(millis() - startedAt));
    }
  }
};

// The library's server with the card service added before it starts advertising
class ClockPad : public BleGamepad {
public:
  using BleGamepad::BleGamepad;

protected:
  void onStarted(NimBLEServer *server) override {
    NimBLEService *svc = server->createService(CARD_SERVICE);
    NimBLECharacteristic *c = svc->createCharacteristic(CARD_CHAR, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    c->setCallbacks(new CardWrites());
    filesService(svc);
  }
};

// short name: flags, appearance, name and the HID service UUID must fit the 31-byte advertisement,
// or the UUID is dropped and macOS doesn't list it as a gamepad
ClockPad pad("Scope Clock Pad", "ODROID-GO", 100);

static const char CARD_WAITING[] =
    "KSCOPE CLOCK PAD\n"
    "TWaiting for the clock\n"
    "XThe clock finds the pad by itself once it runs. On a Mac: System Settings > Bluetooth, "
    "\"Scope Clock Pad\".\n"
    "HVOLUME: screen on\n";
static const char CARD_CONNECTED[] =
    "KSCOPE CLOCK PAD\n"
    "TConnected\n"
    "XThe clock shows what it plays here when its scene changes.\n"
    "HVOLUME: screen on\n";

struct Input {
  int8_t x = 0, y = 0;                       // -1, 0, 1: left/up is -1
  uint8_t buttons = 0;                       // bit n = button n + 1
  bool operator!=(const Input &o) const { return x != o.x || y != o.y || buttons != o.buttons; }
};

// d-pad ladder: about 4095 for left/up, about 1900 for right/down, near 0 when released
int8_t ladder(int pin, int8_t high) {
  int v = analogRead(pin);
  if (v > 3072) return high;
  if (v > 1024) return -high;
  return 0;
}

// Polled every millisecond.
// Buttons: a change counts at once (no added delay), then the button ignores its contact bounce
// for BOUNCE_MS. Without this a short tap on A could arrive as press-release-press, and the
// Runner's jump (higher the longer fire is held) came out high or low at random.
// D-pad: a new direction counts only after LADDER_SAMPLES equal readings. Pressing left sweeps the
// ladder's voltage from 0 up to 4095 through the "right" band, and a sample caught on the way
// sent a short "right" first.
constexpr uint32_t BOUNCE_MS = 20;
constexpr int LADDER_SAMPLES = 3;
const int BUTTON_PINS[6] = {PIN_A, PIN_B, PIN_SELECT, PIN_START, PIN_MENU, PIN_VOLUME};

Input readInput(uint32_t now) {
  static Input state;
  static uint32_t changed[6];
  static int8_t candX, candY;
  static int countX, countY;

  for (int i = 0; i < 6; i++) {
    const bool down = digitalRead(BUTTON_PINS[i]) == LOW, was = state.buttons & (1 << i);
    if (down != was && now - changed[i] >= BOUNCE_MS) {
      state.buttons ^= 1 << i;
      changed[i] = now;
    }
  }
  auto filter = [](int8_t raw, int8_t &cand, int &count, int8_t &out) {
    if (raw != cand) { cand = raw; count = 0; }
    if (raw != out && ++count >= LADDER_SAMPLES) out = raw;
  };
  filter(ladder(PIN_JOY_X, -1), candX, countX, state.x);
  filter(ladder(PIN_JOY_Y, -1), candY, countY, state.y);
  return state;
}

// Connection parameters. macOS connects at 30 ms with no peripheral latency and sometimes switches
// a few seconds later to 15 ms with a latency of 22. With that latency the pad feels sluggish, so
// once macOS has made its change, ask once for 30-45 ms with latency 0 and a 4 s supervision
// timeout. Asking earlier gets overwritten by macOS; asking repeatedly made it drop the connection.
// Called every 500 ms while connected; logs every change.
void tuneConnection(bool fresh) {
  static bool asked;
  static float lastInterval;
  static int lastLatency;
  if (fresh) { asked = false; lastInterval = 0; lastLatency = -1; }
  NimBLEServer *server = NimBLEDevice::getServer();
  if (!server || server->getConnectedCount() == 0) return;
  NimBLEConnInfo info = server->getPeerInfo(0);
  const float interval = info.getConnInterval() * 1.25f;
  const int latency = info.getConnLatency();
  if (interval != lastInterval || latency != lastLatency)
    Serial.printf("connection interval %.2f ms, latency %d, timeout %u ms\n",
                  interval, latency, info.getConnTimeout() * 10);
  lastInterval = interval;
  lastLatency = latency;
  if (!asked && latency > 0) {               // macOS's own update has arrived
    asked = true;
    Serial.println("asking for 30-45 ms, latency 0");
    server->updateConnParams(info.getConnHandle(), 24, 36, 0, 400);
  }
}

int axis(int8_t d) { return d < 0 ? AXIS_MIN : d > 0 ? AXIS_MAX : AXIS_MID; }

uint8_t hat(int8_t x, int8_t y) {
  if (y < 0) return x < 0 ? HAT_UP_LEFT : x > 0 ? HAT_UP_RIGHT : HAT_UP;
  if (y > 0) return x < 0 ? HAT_DOWN_LEFT : x > 0 ? HAT_DOWN_RIGHT : HAT_DOWN;
  return x < 0 ? HAT_LEFT : x > 0 ? HAT_RIGHT : HAT_CENTERED;
}

// Li-ion 3.3 V (empty) to 4.2 V (full), measured through the 2:1 divider
uint8_t batteryPercent() {
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_BATTERY);
  mv = mv / 8 * 2;
  return constrain(map(mv, 3300, 4200, 0, 100), 0, 100);
}

void send(const Input &in) {
  pad.setX(axis(in.x));
  pad.setY(axis(in.y));
  pad.setHat1(hat(in.x, in.y));
  for (int i = 0; i < 6; i++) {
    if (in.buttons & (1 << i)) pad.press(BUTTON_1 + i);
    else pad.release(BUTTON_1 + i);
  }
  pad.sendReport();
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_SPEAKER, OUTPUT);
  digitalWrite(PIN_SPEAKER, LOW);
  pinMode(PIN_SPEAKER_EN, OUTPUT);
  digitalWrite(PIN_SPEAKER_EN, LOW);
  pinMode(PIN_LED, OUTPUT);
  for (int p : {PIN_A, PIN_B, PIN_SELECT, PIN_MENU, PIN_VOLUME}) pinMode(p, INPUT_PULLUP);
  pinMode(PIN_START, INPUT);                 // GPIO39 is input-only: the board has its pull-up
  analogSetPinAttenuation(PIN_JOY_X, ADC_11db);
  analogSetPinAttenuation(PIN_JOY_Y, ADC_11db);
  analogSetPinAttenuation(PIN_BATTERY, ADC_11db);

  BleGamepadConfiguration cfg;
  cfg.setAutoReport(false);                  // one report per change, sent in send()
  cfg.setControllerType(CONTROLLER_TYPE_GAMEPAD);
  cfg.setButtonCount(6);
  cfg.setHatSwitchCount(1);
  cfg.setWhichAxes(true, true, false, false, false, false, false, false);   // X and Y only
  cfg.setAxesMin(AXIS_MIN);
  cfg.setAxesMax(AXIS_MAX);
  screenBegin();
  screenBattery(batteryPercent());
  screenLocal(CARD_WAITING);
  pad.begin(&cfg);
  NimBLEDevice::setPower(9);                 // +9 dBm, the ESP32's maximum
  wifi_mode_t mode;
  const esp_err_t wifi = esp_wifi_get_mode(&mode);
  Serial.printf("TX power %d dBm, Wi-Fi %s\n", NimBLEDevice::getPower(),
                wifi == ESP_ERR_WIFI_NOT_INIT ? "off (not initialised)" : "ON");
  pad.setBatteryLevel(batteryPercent());
  Serial.println("ODROID-GO gamepad: advertising as \"Scope Clock Pad\"");
}

void loop() {
  static Input last;
  static bool wasConnected = false;
  static uint32_t lastBattery = 0, lastTune = 0;
  const uint32_t now = millis();

  const bool connected = pad.isConnected();
  digitalWrite(PIN_LED, screenTransfers() ? (now / 60) % 2 : connected ? HIGH : (now / 500) % 2);   // it flickers while a file goes out
  if (connected != wasConnected) {
    Serial.println(connected ? "connected" : "disconnected, advertising");
    wasConnected = connected;
    last = Input();
    if (connected) send(last);               // start from a neutral state
    if (connected) tuneConnection(true);
    screenLocal(connected ? CARD_CONNECTED : CARD_WAITING);   // the clock's card follows
    lastTune = now;
  }
  if (connected && now - lastTune >= 500) {
    lastTune = now;
    tuneConnection(false);
  }

  Input in = readInput(now);                 // always, so the filters stay current
  if (in.buttons & ~last.buttons & (1 << 5)) screenWake();   // Volume: the games don't use it
  if (connected) {
    if (in != last) {
      send(in);
      last = in;
    }
    if (now - lastBattery > 30000) {
      lastBattery = now;
      const uint8_t pct = batteryPercent();
      pad.setBatteryLevel(pct);
      screenBattery(pct);
    }
  }
  delay(1);                                  // 1 kHz polling
}
