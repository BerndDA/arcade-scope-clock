// The ODROID-GO gamepad ("Scope Clock Pad", firmware/odroid-go-gamepad) over
// Bluetooth LE: this board is the host, finds the pad, pairs and reads its HID
// reports. NimBLE runs on core 0, so the beam on core 1 isn't disturbed.
#pragma once
#include <stdint.h>

struct PadState {
  bool connected;
  bool left, right, up, down;
  uint8_t buttons;   // bit 0 A, 1 B, 2 Select, 3 Start, 4 Menu, 5 Volume
};

void padBegin();         // starts the BLE task (scan, connect, reconnect)
PadState padState();
void padSetLog(bool on); // print every report (key b)
