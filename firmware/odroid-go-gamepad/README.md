# ODROID-GO gamepad

Turns a Hardkernel ODROID-GO (the ESP32 handheld) into a Bluetooth LE gamepad, "Scope Clock Pad" (a short name: a longer one pushes the HID service out of the 31-byte advertisement, and macOS then ignores the pad). The clock's Pico 2 W pairs with it through BTstack's HID host ([../controller](../controller/README.md#gamepad)). macOS, Windows and Linux also see it as a standard gamepad, so it drives the [simulator](../../simulator/) in a browser too.

| ODROID-GO | Reported as | In a browser (Gamepad API) | In the games |
| --- | --- | --- | --- |
| D-pad | X/Y axes (and a hat switch) | `axes[0]`, `axes[1]` | left / right |
| A | button 1 | `buttons[0]` | fire |
| B | button 2 | `buttons[1]` | fire |
| Select, Start | buttons 3, 4 | `buttons[2]`, `buttons[3]` | Select: menu, Start: next scene |
| Menu, Volume | buttons 5, 6 | `buttons[4]`, `buttons[5]` | Menu: menu |

The blue LED blinks while it waits for a connection and stays on once connected. The speaker stays silent. The battery level is reported to the host every 30 s.

**The screen** ([src/screen.cpp](src/screen.cpp)) shows a card the clock sends when its scene changes: the SID tune with its author, release and song, the game and how to play it, the clock face with the date, the radio station and what plays. Most cards carry the scene's picture too, a snapshot of one frame drawn as the beam draws it: then the tube is on the left and the card in a column on the right. While the clock's menu is open, the screen shows the menu, a new card at each step. No live picture: a card is drawn once (about 0.2 s), by a task below the loop's priority on core 1, so the input polling and the reports don't wait for it. The backlight stays on for 30 s after a new card, then fades out; **Volume** lights it again (the games don't use it). Before a host connects, and when a Mac connects, the pad shows a card of its own.

The card comes over a GATT service of the pad's own, `5c0c1a00-7d1e-4b8a-9f3e-0d6a5c0c1a00`, with one characteristic `5c0c1a01-…` (write, write without response). The clock writes the card in chunks, each with a header byte (0x80 the first, 0x40 the last). The card is UTF-8 text, one item per line, tagged K (header), T (title), S (subtitle), L (label, tab, value), X (paragraph), H (hint), and M, N and E (a line of the clock's menu, label, tab, value; N the chosen one, E the chosen one whose value left/right change): a card with them is drawn as the menu, a list below the header in two columns as on the clock, the chosen line on a green bar, a value that can be changed between arrowheads, scrolled to the chosen line. From one menu card to the next with the same header and hints only the rows that changed are drawn again, so moving through the menu doesn't flicker; the fonts have ASCII only, so umlauts become ae, oe, ue. The picture follows the text: a 0 byte, the number of shapes (u16), then each shape as int16 cx, cy, rx, ry (picture units × 8192) and u8 mux, mask, which is what one orbit of the circle generator draws. The pad redraws each lit octant as a few line segments; a card of 100 to 200 shapes arrives in under 0.1 s. A Mac that paired before the service existed may need to forget the pad and pair again.

**The clock's files** ([src/files.cpp](src/files.cpp)): with an SD card in it (FAT32) the pad serves the clock its games, tunes and comics over Wi-Fi, from the folder `scope-clock` on the card; nothing else there is touched. Its Wi-Fi is off until the clock asks over Bluetooth (characteristic `5c0c1a02-…`) and lends its login, and goes off again after 2 minutes. How to fill the card and what goes on between the two: [../controller](../controller/README.md#from-the-gamepad). While a file goes out the blue LED flickers, and the screen shows it: a small one as an arrow and a bar beside the battery, a game large, with its name, how far it is and how fast; then the card comes back.

- Bluetooth and Wi-Fi share the radio, so a round trip takes some 45 ms. With the 5.7 KB that the Arduino's lwIP sends ahead that made 138 KB/s; `widen()` raises it to 17 KB for a file, and it is 270.
- **The SD card stops answering now and then** (seen 2026-12-27, the cause open): switching the pad off and on brings it back. The pad then tries to free it (`wake()`: the clocks for a block it may be stuck in, then slower) and, if that fails, says so in a red line at the bottom of the screen, with the card's answer to CMD0: FF none, 00 the line held low, 01 the card is there but can't be mounted. Tried by pulling the card out and pushing it back in (2026-12-27); the fault itself has not come back yet. The USB log has when it was lost and at what; while nobody asks the pad looks once a minute.
- If the USB log stays silent, or an upload doesn't connect, the CP2104 is stuck: unplug it. Opening the port twice in a row can also hold the pad in reset.

**Connection:** the pad transmits at +9 dBm, the ESP32's maximum. At the library's default power the link to a Mac dropped every few minutes (supervision timeout). macOS sometimes switches to a 15 ms interval with a peripheral latency of 22, which makes the pad feel sluggish, so the pad then asks once for 30-45 ms with latency 0. Asking more often made macOS drop the connection.

An earlier try that kept a live button test on the screen, drawn from the same loop, made the connection sluggish and unstable (git stash). The cards are drawn seldom and outside the loop.

## Build and flash

Needs [PlatformIO](https://platformio.org/): the VS Code extension, or `brew install platformio` for the command line.

1. Connect the ODROID-GO by USB and switch it on. Its USB serial chip (CP2104) usually works on macOS without a driver; if no `/dev/cu.SLAB_USBtoUART` or `/dev/cu.usbserial-*` port appears, install Silicon Labs' CP210x driver.
2. In this folder: `pio run -t upload`. It makes the key the pad shares with the clock, if there is none yet ([key.py](key.py)). The first build downloads the ESP32 toolchain (a few minutes).
3. `pio device monitor` shows the log: "advertising", then "connected".

Flashing over USB replaces the ODROID-GO's own firmware, including its SD card launcher. To go back, flash Hardkernel's original firmware image as described in their ODROID-GO wiki. The games and saves on the SD card aren't touched.

## Pairing

- **macOS:** System Settings > Bluetooth, then connect "Scope Clock Pad". Chrome and Firefox show it to web pages through the Gamepad API (open the simulator, start a game, press a button). Games built on Apple's Game Controller framework may ignore it, since that framework only accepts the controllers Apple supports.
- **The clock:** the Pico 2 W finds it by name, pairs (Just Works, legacy pairing) and reconnects by itself after a restart. It pairs anew each time and asks for no bond, so neither side stores anything (a bond from an earlier clock firmware is dropped by the pad); the Mac's bond stays. Pair one host at a time: once connected to the Mac, the pad doesn't advertise for the clock. Unpair or switch Bluetooth off on the Mac first.

## Pins

From Hardkernel's odroid-go library: A 32, B 33, Select 27, Start 39, Menu 13, Volume 0 (all pull low when pressed), d-pad X on ADC 34 and Y on ADC 35 (resistor ladders: about 4095 for left/up, about 1900 for right/down), blue LED 2, display backlight 14, speaker 25/26, battery 36 (2:1 divider).
