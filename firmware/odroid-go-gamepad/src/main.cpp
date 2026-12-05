// ODROID-GO as a Bluetooth LE gamepad (HID over GATT) for the Arcade Scope Clock.
//
// The clock's Pico 2 W pairs with it through Bluepad32; macOS, Windows and Linux see a standard
// gamepad too (System Settings > Bluetooth), so it also drives the simulator in a browser.
//
// Reported as: X/Y axes from the d-pad (plus the same as a hat switch) and six buttons:
//   1 A, 2 B, 3 Select, 4 Start, 5 Menu, 6 Volume
// In a browser that is buttons[0..5] and axes[0..1]: the games use axis 0 for left/right and
// buttons 0/1 (A/B) to fire.
//
// The blue LED blinks while it waits for a connection and stays on when connected. The display
// stays dark (backlight off) and the speaker silent, to save the battery.

#include <Arduino.h>
#include <BleGamepad.h>

// ODROID-GO pins (Hardkernel's odroid-go library). The buttons pull low when pressed; the d-pad is
// two resistor ladders on ADC inputs.
constexpr int PIN_A = 32, PIN_B = 33, PIN_SELECT = 27, PIN_START = 39, PIN_MENU = 13, PIN_VOLUME = 0;
constexpr int PIN_JOY_X = 34, PIN_JOY_Y = 35;
constexpr int PIN_LED = 2, PIN_BACKLIGHT = 14, PIN_SPEAKER = 25, PIN_SPEAKER_EN = 26;
constexpr int PIN_BATTERY = 36;              // through a 2:1 divider

constexpr int AXIS_MIN = 0, AXIS_MAX = 32767, AXIS_MID = 16384;

BleGamepad pad("Arcade Scope Clock Pad", "ODROID-GO", 100);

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

Input readInput() {
  Input in;
  in.x = ladder(PIN_JOY_X, -1);
  in.y = ladder(PIN_JOY_Y, -1);
  const int pins[] = {PIN_A, PIN_B, PIN_SELECT, PIN_START, PIN_MENU, PIN_VOLUME};
  for (int i = 0; i < 6; i++)
    if (digitalRead(pins[i]) == LOW) in.buttons |= 1 << i;
  return in;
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
  pinMode(PIN_BACKLIGHT, OUTPUT);
  digitalWrite(PIN_BACKLIGHT, LOW);          // display dark: it isn't initialised anyway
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
  pad.begin(&cfg);
  pad.setBatteryLevel(batteryPercent());
  Serial.println("ODROID-GO gamepad: advertising as \"Arcade Scope Clock Pad\"");
}

void loop() {
  static Input last;
  static bool wasConnected = false;
  static uint32_t lastBattery = 0;
  const uint32_t now = millis();

  const bool connected = pad.isConnected();
  digitalWrite(PIN_LED, connected ? HIGH : (now / 500) % 2);
  if (connected != wasConnected) {
    Serial.println(connected ? "connected" : "disconnected, advertising");
    wasConnected = connected;
    last = Input();
    if (connected) send(last);               // start from a neutral state
  }

  if (connected) {
    Input in = readInput();
    if (in != last) {
      send(in);
      last = in;
    }
    if (now - lastBattery > 30000) {
      lastBattery = now;
      pad.setBatteryLevel(batteryPercent());
    }
  }
  delay(5);                                  // 200 Hz polling, also debounces the buttons
}
