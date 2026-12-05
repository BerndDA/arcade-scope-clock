# SID player (nRF52840 test firmware)

Bring-up firmware for the [SID board](../../hardware/sid/README.md), before the controller drives it. An nRF52840 (the DK, or a nice!nano) takes the place of the Pico on the J1 ribbon and plays `.sid` files.

The board appears on the computer as a small USB drive, **SID PLAYER**. Copy a `.sid` file onto it and it plays a second or two later. The drive lives in RAM, so nothing is written to flash; it is empty again after every power cycle or reset.

- About 130 KB free on the drive: room for a handful of tunes. Most `.sid` files are 2 to 10 KB; the largest are 64 KB.
- **New file → it plays.** Once a second the firmware rereads the drive. When the listing has held still for a second, a file that wasn't there before (or whose size changed) starts with its start song.
- **Playing file deleted →** the first file in name order plays, or nothing if the drive is empty.
- **DK buttons:** 1 next file, 2 previous file, 3 next subtune, 4 previous subtune. The nice!nano has no buttons.
- **LED** (LED1 on the DK, the red LED on the nice!nano) blinks while a tune plays.
- **Log:** on the DK, the J-Link's serial port at 115200 baud (`/dev/cu.usbmodem000683407766…`). On the nice!nano, a USB serial port next to the drive. Every 10 s it prints the SID writes per frame and the longest play call, so you can tell it's running without the SID board attached.

## Wiring

| SID board J1 | Signal | nRF52840 DK | nice!nano |
| --- | --- | --- | --- |
| 7 | PHI2 (1 MHz) | P1.10 (D8) | P0.17 (D2) |
| 8 | CS# | P1.11 (D9) | P0.20 (D3) |
| 9 | OE# | P1.12 (D10) | P0.22 (D4) |
| 11 | SCK | P1.15 (D13) | P0.24 (D5) |
| 12 | SER | P1.13 (D11) | P1.00 (D6) |
| 13 | RCLK | P1.14 (D12) | P0.11 (D7) |
| 1, 15 | +3V3 | VDD | VCC |
| 2, 10, 14, 16 | GND | GND | GND |

J1 pins 3–6 (GP0, GP1, GP9, GP13 on the controller) stay unconnected. The SID board needs its own 5 V as usual: USB-C on J6 with JP4 on 2–3 is simplest.

- The DK's VDD is 3.0 V, which is fine for the 595s; the SID's inputs switch at 2.0 V.
- On the nice!nano, VCC is switched by P0.13. The firmware holds P0.13 low, which turns VCC on according to the nice!nano docs. Check for 3.3 V on VCC before plugging in the ribbon. If it reads 0 V, change `output-low` to `output-high` in [boards/promicro_nrf52840_nrf52840_uf2.overlay](boards/promicro_nrf52840_nrf52840_uf2.overlay). Cheap SuperMini clones may differ.

## Build and flash

The nRF Connect SDK v3.4.2 and its toolchain are on the external drive; [env.sh](env.sh) puts them on the path.

```sh
make flash-dk      # build and flash the DK through its J-Link
make nano          # UF2 for the nice!nano
make test          # host tests, see below
```

Or by hand:

```sh
. ./env.sh
# nRF52840 DK, flashed through its J-Link
west build -b nrf52840dk/nrf52840 -d build-dk --no-sysbuild
west flash -d build-dk
# nice!nano: double-tap reset, then copy the UF2 onto the NICENANO drive
west build -b promicro_nrf52840/nrf52840/uf2 -d build-nano --no-sysbuild
cp build-nano/zephyr/zephyr.uf2 /Volumes/NICENANO/
```

`promicro_nrf52840` is Zephyr's board for the nice!nano and its clones. Its UF2 variant links the application after the SoftDevice area, so the nice!nano's bootloader stays in place.

## How it works

| File | What |
| --- | --- |
| [src/main.c](src/main.c) | RAM disk with FAT, watching for new files, buttons |
| [src/usb.c](src/usb.c) | USB device: mass storage (plus a serial port on the nice!nano) |
| [src/player.c](src/player.c) | Player thread: loads a tune into the emulated C64, calls play at the tune's rate, times the SID writes |
| [src/sid_bus.c](src/sid_bus.c) | The board's bus: 16-bit words into the 595s over SPIM2 (RCLK wired as the SPI chip select, so it latches at the end of each word), a 2 µs CS# pulse per write, PHI2 from PWM1 off the crystal |
| [src/c64.c](src/c64.c) | Just enough C64: 64 KB RAM, `$01` banking, a stub KERNAL (IRQ entry and exit), raster counter, CIA 1 timer A, PSID/RSID loading |
| [src/cpu6502.c](src/cpu6502.c) | NMOS 6502 with the stable undocumented opcodes |

- **Pitch:** PHI2 is 1.000 MHz (16 MHz ÷ 16), but tunes are written for a PAL C64 at 985 kHz or an NTSC one at 1.023 MHz. The frequency registers are rescaled on the way out, so tunes play in the right key. Envelope times are 1.5 % shorter than on a PAL C64, which you can't hear.
- **Timing:** the play routine runs much faster than real time. Each SID write waits until its cycle within the frame comes due, so the spacing between writes matches a real C64 (some sounds rely on it). The play rate is the tune's VBI rate (50 or 60 Hz) or its CIA timer.
- **What plays:** PSID tunes, nearly all of HVSC. RSID tunes play if they work from an interrupt handler set up by their init. RSID tunes that keep running code between interrupts, or that play samples through NMIs, don't play yet. BASIC tunes and MUS files are refused.

## Tests on the Mac

`make test` builds and runs both with the Mac's own compiler:

- `make test-cpu`: Klaus Dormann's 6502 functional test (downloaded on first run), all opcodes and decimal mode.
- `make test-sid`: init plus 500 play calls for every 40th tune of a local HVSC copy (`HVSC=~/Downloads/C64Music` by default). It prints how many passed and lists failing PSID tunes. `build-host/sid_test -v file.sid` dumps a tune's first SID writes.

Last run: the CPU test passes. Of 1528 tunes, 1432 of 1433 PSID tunes run and make sound, and 37 of 82 RSID tunes (13 more are BASIC tunes, refused).
