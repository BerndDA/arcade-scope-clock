# Firmware

The clock itself runs on a Raspberry Pi Pico 2 W (RP2350, Pico SDK, C). Beside it: a Bluetooth gamepad, the C64 emulator VICE for it, and the code shared with the simulator.

- [controller/](controller/README.md): the clock firmware (plain Pico SDK): the output to the circle generator, time over Wi-Fi, the gamepad, the games, SID tunes, web radio, video and the menu. `make viewer` shows its picture and plays its sound on the Mac.
- [vice/](vice/README.md): builds and starts our fork of the C64 emulator VICE, which plays on the clock's SID board or sends its picture to the clock. No firmware.
- [sidkick-pico/](sidkick-pico/README.md): submodule, the SIDKick pico's own source ([frntc/SIDKick-pico](https://github.com/frntc/SIDKick-pico), shallow, at the tag `SKpico_v0.31b`), to look things up, such as its bus commands in `Source/SKpico.c`. We don't build or change it. After a fresh clone: `git submodule update --init firmware/sidkick-pico`.
- [odroid-go-gamepad/](odroid-go-gamepad/README.md): turns an ODROID-GO handheld into a Bluetooth LE gamepad for the games (ESP32, PlatformIO, Arduino). It also works with macOS, so it can play the simulator too.
- [common/](common/): code shared between the firmwares and the simulator, which runs it as WebAssembly:
  - [common/c64/](common/c64/README.md): the C64 emulator that plays `.sid` files and runs the two C64 games.
  - [common/sound/](common/sound/README.md): the clock's sound driver: game effects, chimes and BEAM RUNNER's theme as SID writes.
  - [common/scope/](common/scope/README.md): the picture: display list (orbits and their DAC codes), font, clock faces, test pattern, Sound scene and the games.
  - [common/giana/](common/giana/README.md), [common/bubble/](common/bubble/README.md), [common/frogger/](common/frogger/README.md), [common/boulder/](common/boulder/README.md): GIANA SISTERS, BUBBLE BOBBLE, FROGGER and BOULDER DASH from your own disk images.
  - [common/gameboy/](common/gameboy/README.md): a Game Boy (Peanut-GB), its screen as lines and its sound on the SID, for the clock's GAME BOY.
  - [common/marioland/](common/marioland/README.md): Super Mario Land drawn as strokes there, from the running game's tiles and sprites.
  - [common/store/](common/store/README.md): the clock's files in the flash (tunes, ROMs, games, comics), loaded over USB.
  - [common/vice/](common/vice/): VICE's SID writes over USB, played at their time.

Removed in December 2026, still in git (`git show 13e93a0:firmware/<folder>/README.md`): `esp32-xy-game` (an ESP32 as a stand-in for the clock), `esp32-z-test` (how fast the HM 412's Z input is; the results are in [../docs/hm412](../docs/hm412/README.md#z-input-what-the-test-showed)), `sid-player` (nRF52840 test player for the SID board) and `scope-video` (the video experiment, now the clock's VIDEO scene). Also `sid-bridge` (a second Pico with a SIDKick pico in place of the SID board, and a Bluetooth MIDI instrument) and `common/midi`: `git show 10ee7d7:firmware/sid-bridge/README.md`.

## Toolchain

Toolchain: Pico SDK 2.3.1 (with BTstack, the CYW43 driver and lwIP), Arm GNU Toolchain 15.2.Rel1, picotool 2.3.1, pioasm and Ninja, in `/Volumes/mac-mini-external/pico-sdk` with `~/.pico-sdk` linked to it. That is the Raspberry Pi Pico VS Code extension's layout, so the extension uses it too. On the command line, `. firmware/controller/env.sh` sets the paths and `PICO_BOARD=pico2_w`; then `cmake -B build && ninja -C build` (or `make build` and `make flash` in `firmware/controller`, which do that). To set it up on another Mac, download the same versions into that layout (the extension does it), or point `PICO_ROOT` elsewhere.
