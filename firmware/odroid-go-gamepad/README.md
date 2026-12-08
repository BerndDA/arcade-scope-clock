# ODROID-GO gamepad

Turns a Hardkernel ODROID-GO (the ESP32 handheld) into a Bluetooth LE gamepad, "Scope Clock Pad" (a short name: a longer one pushes the HID service out of the 31-byte advertisement, and macOS then ignores the pad). The clock's Pico 2 W pairs with it through BTstack's HID host ([../controller](../controller/README.md#gamepad)). macOS, Windows and Linux also see it as a standard gamepad, so it drives the [simulator](../../simulator/) in a browser too.

| ODROID-GO | Reported as | In a browser (Gamepad API) | In the games |
| --- | --- | --- | --- |
| D-pad | X/Y axes (and a hat switch) | `axes[0]`, `axes[1]` | left / right |
| A | button 1 | `buttons[0]` | fire |
| B | button 2 | `buttons[1]` | fire |
| Select, Start | buttons 3, 4 | `buttons[2]`, `buttons[3]` | Select: menu, Start: next game ([ESP32 XY game](../esp32-xy-game/README.md)) |
| Menu, Volume | buttons 5, 6 | `buttons[4]`, `buttons[5]` | Menu: menu (ESP32 XY game) |

The blue LED blinks while it waits for a connection and stays on once connected. The display stays dark and the speaker silent, which saves the battery. The battery level is reported to the host every 30 s.

**Connection:** the pad transmits at +9 dBm, the ESP32's maximum. At the library's default power the link to a Mac dropped every few minutes (supervision timeout). macOS sometimes switches to a 15 ms interval with a peripheral latency of 22, which makes the pad feel sluggish, so the pad then asks once for 30-45 ms with latency 0. Asking more often made macOS drop the connection.

The display stays off on purpose: drawing on it from the same loop made the connection sluggish and unstable.

## Build and flash

Needs [PlatformIO](https://platformio.org/): the VS Code extension, or `brew install platformio` for the command line.

1. Connect the ODROID-GO by USB and switch it on. Its USB serial chip (CP2104) usually works on macOS without a driver; if no `/dev/cu.SLAB_USBtoUART` or `/dev/cu.usbserial-*` port appears, install Silicon Labs' CP210x driver.
2. In this folder: `pio run -t upload`. The first build downloads the ESP32 toolchain (a few minutes).
3. `pio device monitor` shows the log: "advertising", then "connected".

Flashing over USB replaces the ODROID-GO's own firmware, including its SD card launcher. To go back, flash Hardkernel's original firmware image as described in their ODROID-GO wiki. The games and saves on the SD card aren't touched.

## Pairing

- **macOS:** System Settings > Bluetooth, then connect "Scope Clock Pad". Chrome and Firefox show it to web pages through the Gamepad API (open the simulator, start a game, press a button). Games built on Apple's Game Controller framework may ignore it, since that framework only accepts the controllers Apple supports.
- **The clock:** the Pico 2 W finds it by name, pairs (Just Works, legacy pairing) and reconnects by itself after a restart; `@forgetpad` there pairs anew. Pair one host at a time: once connected to the Mac, the pad doesn't advertise for the clock. Unpair or switch Bluetooth off on the Mac first.

## Pins

From Hardkernel's odroid-go library: A 32, B 33, Select 27, Start 39, Menu 13, Volume 0 (all pull low when pressed), d-pad X on ADC 34 and Y on ADC 35 (resistor ladders: about 4095 for left/up, about 1900 for right/down), blue LED 2, display backlight 14, speaker 25/26, battery 36 (2:1 divider).
