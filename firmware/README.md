# Firmware

The clock itself runs on a Raspberry Pi Pico 2 W (RP2350, Pico SDK, C). The other folders are helpers for bring-up and play: an ESP32 game, an ESP32 gamepad and an nRF52840 SID player.

- [controller/](controller/README.md): the clock firmware (plain Pico SDK). **Started:** the output to the circle generator runs (PIO and DMA, refilled on core 1 from the display list of [common/scope/](common/scope/README.md)) with the test pattern, the clock faces, the three games, SID TUNES (the shared C64 emulator in [common/c64/](common/c64/README.md), drawn by the Sound scene, its writes timed on the SID board's bus) and a menu, a self-check reads the pins back, the time comes over Wi-Fi (NTP, every hour), the ODROID-GO gamepad connects over BLE (BTstack's HID host) and the LED shows the state; the picture drifts slowly against burn-in; without the circle generator and the SID board, `make viewer` shows the picture and plays the sound on the Mac (the simulator's `pico.html` over USB). Still to come: the encoder, and the SID board on J4 (see [../hardware/sid/](../hardware/sid/README.md)) to hear the tunes and the clock's own sounds from [common/sound/](common/sound/README.md).
- [esp32-xy-game/](esp32-xy-game/README.md): CORE GUARD, BEAM RUNNER, RING DIVER and the clock faces ([common/scope](common/scope/README.md)) on any oscilloscope in XY mode, drawn by an ESP32's two DACs, with sound on the SID board ([common/sound](common/sound/README.md)). A stand-in for the clock while its hardware isn't built.
- [odroid-go-gamepad/](odroid-go-gamepad/README.md): turns an ODROID-GO handheld into a Bluetooth LE gamepad for the games (ESP32, PlatformIO, Arduino). It also works with macOS, so it can play the simulator too.
- [sid-player/](sid-player/README.md): test firmware for the SID board on an nRF52840 (DK or nice!nano, Zephyr): plays `.sid` files copied to it over USB.
- [common/](common/): code shared between the firmwares and the simulator, which runs it as WebAssembly:
  - [common/c64/](common/c64/README.md): the C64 emulator that plays `.sid` files, in the SID player and the ESP32 XY game now and in the controller later.
  - [common/sound/](common/sound/README.md): the clock's sound driver: game effects, chimes and BEAM RUNNER's theme as SID writes, in the ESP32 XY game and the simulator now and in the controller later.
  - [common/scope/](common/scope/README.md): the picture: display list (orbits and their DAC codes), font, clock faces, test pattern, Sound scene and the three games.
- [spike/](spike/): bring-up experiments for the controller, one folder each, kept as reference (none yet). They will follow the build order in the design doc: square waves, SYNC and blanking first, then DAC stepping.

## Toolchain

Toolchain: Pico SDK 2.3.1 (with BTstack, the CYW43 driver and lwIP), Arm GNU Toolchain 15.2.Rel1, picotool 2.3.1, pioasm and Ninja, in `/Volumes/mac-mini-external/pico-sdk` with `~/.pico-sdk` linked to it. That is the Raspberry Pi Pico VS Code extension's layout, so the extension uses it too. On the command line, `. firmware/controller/env.sh` sets the paths and `PICO_BOARD=pico2_w`; then `cmake -B build && ninja -C build` (or `make build` and `make flash` in `firmware/controller`, which do that). To set it up on another Mac, download the same versions into that layout (the extension does it), or point `PICO_ROOT` elsewhere.
