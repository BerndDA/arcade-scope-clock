# Firmware

Raspberry Pi Pico 2 W (RP2350), Pico SDK, C.

- [controller/](controller/): the clock firmware.
  - `src/`: the application.
  - PIO programs (`.pio`) live next to the code that loads them: one for orbit timing (sine/cosine square waves, SYNC, DAC latch, 8 states per orbit at about 32 kHz) and one for octant blanking.
  - Core 0 runs the display list (SPI to the DACs, 2 mux-select GPIOs). Core 1 handles time (NTP, DS3231), the encoder and the burn-in drift.
- [esp32-xy-game/](esp32-xy-game/README.md): CORE GUARD on any oscilloscope in XY mode, drawn by an ESP32's two DACs. A stand-in for the clock while its hardware isn't built.
- [odroid-go-gamepad/](odroid-go-gamepad/README.md): turns an ODROID-GO handheld into a Bluetooth LE gamepad for the games (ESP32, PlatformIO, Arduino). It also works with macOS, so it can play the simulator too.
- [sid-player/](sid-player/README.md): test firmware for the SID board on an nRF52840 (DK or nice!nano, Zephyr): plays `.sid` files copied to it over USB.
- [spike/](spike/): bring-up experiments, one folder each, kept as reference. They follow the build order in the design doc: square waves, SYNC and blanking first, then DAC stepping.

## Toolchain

Toolchain: Pico SDK 2.3.1 (with BTstack, the CYW43 driver and lwIP), Arm GNU Toolchain 15.2.Rel1, picotool 2.3.1, pioasm and Ninja, in `/Volumes/mac-mini-external/pico-sdk` with `~/.pico-sdk` linked to it. That is the Raspberry Pi Pico VS Code extension's layout, so the extension uses it too. On the command line, `. firmware/controller/env.sh` sets the paths and `PICO_BOARD=pico2_w`; then `cmake -B build && ninja -C build`. To set it up on another Mac, download the same versions into that layout (the extension does it), or point `PICO_ROOT` elsewhere.
