# SID player (nRF52840 test firmware)

Bring-up firmware for the [SID board](../../hardware/sid/README.md), before the controller drives it. An nRF52840 (the DK, or a nice!nano) takes the place of the Pico on the J1 ribbon and plays `.sid` files.

The board appears on the computer as a small USB drive, **SID PLAYER**. Copy a `.sid` file onto it and it plays a second or two later. The drive lives in RAM, so nothing is written to flash; it is empty again after every power cycle or reset.

- About 130 KB free on the drive: room for a handful of tunes. Most `.sid` files are 2 to 10 KB; the largest are 64 KB.
- **New file → it plays.** Once a second the firmware rereads the drive. When the listing has held still for a second, a file that wasn't there before (or whose size changed) starts with its start song.
- **Playing file deleted →** the first file in name order plays, or nothing if the drive is empty.
- **DK buttons:** 1 next file, 2 previous file, 3 next subtune, 4 previous subtune. The nice!nano has no buttons.
- **LED** (LED1 on the DK, the red LED on the nice!nano) blinks while a tune plays.
- **Log:** on the DK, the J-Link's serial port at 115200 baud (`/dev/cu.usbmodem000683407766…`). On the nice!nano, a USB serial port next to the drive. Every 10 s it prints the SID writes per frame, the longest frame's work and the CPU load, so you can tell it's running without the SID board attached. A load near or over 100 % means the tune needs more than the nRF52840 has: it then plays slow.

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

Without the SID board, the signals on the DK can still be checked with an oscilloscope: see [SCOPE-CHECK.md](SCOPE-CHECK.md) (written for a Hameg HM 412, 20 MHz, two channels).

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
| [src/sid_bus.c](src/sid_bus.c) | The board's bus: 16-bit words into the 595s over SPIM2, then RCLK to latch them and a 1.5 µs CS# pulse; PHI2 from PWM1 off the crystal. Zephyr's SPI driver only sets up the pins: a write through it took 43 µs, so the writes program SPIM directly (8 µs) |
| [src/c64.c](src/c64.c) | Just enough C64: 64 KB RAM, `$01` banking, a stub KERNAL (IRQ and NMI entry and exit), the VIC's raster counter and raster interrupt, both CIAs' timers A and B, PSID/RSID loading |
| [src/cpu6502.c](src/cpu6502.c) | NMOS 6502 with the stable undocumented opcodes, one flat switch; c64.c compiles it in, so memory accesses inline |

- **Pitch:** PHI2 is 1.000 MHz (16 MHz ÷ 16), but tunes are written for a PAL C64 at 985 kHz or an NTSC one at 1.023 MHz. The frequency registers are rescaled on the way out, so tunes play in the right key. Envelope times are 1.5 % shorter than on a PAL C64, which you can't hear.
- **Two ways to run a tune.**
  - *Play calls*, for PSID tunes with a play address: init once, then play at the tune's rate (VBI at 50 or 60 Hz, or its CIA timer), with interrupts off.
  - *Real time*, for RSID tunes and PSID tunes with play address 0: the C64 runs without pause, init as its main program. Interrupts come from the CIA timers and the raster compare, NMIs from CIA 2, as on the real machine, so main loops, multi-speed raster tricks and NMI sample players work.
- **Timing:** the emulation runs ahead of real time. Each SID write waits until its cycle comes due, so the spacing between writes matches a real C64 (some sounds rely on it). Long gaps are slept, short ones spun.
- **Idle loops are skipped.** A loop that comes back to the same address with the same registers, without changing memory or touching I/O (`JMP *`, or polling a flag that an interrupt sets), can only end by an interrupt. The emulation jumps straight to the next timer or raster event. That turns most real-time tunes from a full-speed C64 into a few percent of the CPU.
- **CPU load on the DK:** a typical PSID 5–10 %, an RSID with a main loop about 5 %, NMI sample tunes 25–35 %. The emulator needs about 31 CPU clocks per C64 cycle, so a tune that keeps the 6502 busy all the time (a sample player in its main loop, like Mega Digi) needs about the whole nRF52840, and only just keeps up.
- **What plays:** PSID tunes, nearly all of HVSC, and most RSID tunes. Not supported:
  - Tunes that read envelope 3 back: the board is write-only. Oscillator 3 ($D41B) works: the emulator runs its own copy of voice 3's oscillator, cycle by cycle, so players that use it as a timer or random source (speech in Jonah Barrington's Squash, for example) get the right values.
  - Players timed to the exact cycle, that read the CIA timers at a precise bus cycle or jump into the timer registers. The emulator executes whole instructions, not bus cycles.
  - BASIC tunes and MUS files are refused.
- **The simulator uses the same emulator.** [simulator/wasm](../../simulator/wasm) compiles c64.c to WebAssembly with two switches: `C64_RAW_SID` passes the SID writes on unchanged (the simulator's SID runs at the tune's own clock, so no pitch rescaling), `C64_SID_IN` lets reads of the SID go to the simulator's SID model. Without them the firmware builds as before.

## Tests on the Mac

`make test` builds and runs both with the Mac's own compiler:

- `make test-cpu`: Klaus Dormann's 6502 functional test (downloaded on first run), all opcodes and decimal mode.
- `make test-sid`: 10 s of every 40th tune of a local HVSC copy (`HVSC=~/Downloads/C64Music` by default), on all cores, in about a second. It prints how many passed and lists the failures. A tune passes if it plays notes with some volume, or writes samples to the volume register. A tune still running after 20 s is reported as a hang. `build-host/sid_test -v file.sid` dumps a tune's first SID writes.
- `make test-rsid`: the same for just the RSID tunes of the sample.

Last run: the CPU test passes. Of 1528 tunes, 1432 of 1433 PSID tunes and 75 of 82 RSID tunes play (13 more are BASIC tunes, refused). Of the 7 RSID failures, Killer 551 and Monophono are cycle-exact sample players; the other five run into a JAM opcode, not looked into yet.
