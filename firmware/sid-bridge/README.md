# SID bridge (Pico 2 W + SIDKick pico)

Until the SID board is there, a second Pico 2 W stands in for it: it takes the controller's SID bus from J4, the same signals the SID board's two 74HC595s get, and plays each write on a SIDKick pico wired to its own pins. The controller stays as it is; only its firmware is built with `SID=BRIDGE`. When the SID board comes, the controller goes back to `make flash SID=BOARD` and the ribbon goes to the board.

It is also an external SID for the C64 emulator VICE, over its USB ([below](#vice)). That needs no controller, and no change of firmware: while VICE has the SID, what comes from J4 isn't played.

And it plays MIDI over Bluetooth ([below](#midi-over-bluetooth)). One has the SID at a time: VICE first, then MIDI while it plays (and 3 s after), then J4.

```sh
make build                 # build/sid_bridge.uf2 (the controller's env.sh: Pico SDK from the external drive)
make flash                 # build and load; a running bridge is rebooted into BOOTSEL itself
make flash SER=<serial>    # with the controller on USB too: the bridge's serial (picotool info -a)
make monitor               # its log every 5 s (PORT=/dev/cu.usbmodem... with more than one Pico)
make check                 # host test of the VICE link
make vice                  # build VICE from the submodule, in build-vice/
make vice-run ARGS=game.d64   # and start it with the bridge, or the clock's SID board, as its SID
make vice-scope ARGS=game.d64 # its picture on the clock, over Wi-Fi (../controller/README.md#vice); the SID too if the bridge is plugged in
make vice-game ARGS=giana.d64 # the same, a game it knows as shapes (../controller/README.md#games-as-shapes)
make midi FILE=song.mid    # play a MIDI file over Bluetooth (macOS)
make fake                  # a pseudo-terminal in place of the bridge, to try VICE without hardware
```

And the controller (in `firmware/controller`): `make flash SID=BRIDGE`. The build folder keeps it; `SID=BOARD` goes back.

## Wiring

The SIDKick stays on the bridge Pico as for `make sidkick` ([the controller's README](../controller/README.md#without-the-sid-board-a-sidkick-pico): data GP0, GP1, GP9–GP14, address GP15, GP22, GP26–GP28, PHI2 GP20, CS# GP21). The bus from the controller goes to the pins that wiring leaves free:

| Controller J4 | Signal | Bridge Pico |
| --- | --- | --- |
| pin 11 (GP26) | SCK | GP2 (board pin 4) |
| pin 12 (GP27) | SER | GP3 (board pin 5) |
| pin 13 (GP28) | RCLK | GP4 (board pin 6) |
| pin 8 (GP21) | CS# | GP5 (board pin 7) |
| pin 10 | GND | GND (board pin 3 or 8) |

![Controller J4 to the bridge](docs/wiring.png)

On the controller, J4 lies along the bottom edge: pin 1 (the square pad) is at the left end of the row nearer the edge, and the numbers rise to the right, odd ones along the edge. The picture shows it turned 90° clockwise. It comes from the board file, with a note per wire: [render_pinout.py](../../hardware/tools/render_pinout.py) `hardware/controller J4 --out firmware/sid-bridge/docs/wiring.png --note "GP26=SCK → bridge GP2 (pin 4)" ...`.

Five wires, all 3.3 V (J4 comes straight from the controller's Pico). J4's PHI2 (pin 7) and OE# (pin 9) aren't needed: the bridge makes the SIDKick's own PHI2, near PAL. The bridge has its own power, its USB.

## How it works

[src/sid_bridge.c](src/sid_bridge.c), [src/sr595.pio](src/sr595.pio):

- **The word**, as the SID board's 595s hold it: bit 15 the SIDKick's command mark (spare on the SID board), 14 AMP_EN, 13 RES#, 12–8 the register, 7–0 the value.
- **Core 1** watches the bus and nothing else. A PIO program shifts SER in at each rising edge of SCK, as the 595s do. When RCLK rises (the 595s latch), core 1 has it push the word; when CS# falls, it queues a write of the latched word; when RES# goes low, a reset.
- **Core 0** sends what is queued to the SIDKick with the controller's own [sid_bus.c](../controller/src/sid_bus.c) (its `SID_BUS_PARALLEL` side): about 2 µs a write. A reset sets every register to 0 and leaves the DAC mode.
- **Timing:** the controller sends each write at its time, as for the SID board; the bridge adds a few microseconds. The controller's writes come every 4 µs at the most; one to the SIDKick takes about 2 µs.
- **The controller's `SID=BRIDGE`** (`SID_KICK` without `SID_BUS_PARALLEL`): the SIDKick's commands (the chip for SID CHIP, AUTO, the DAC mode for @digi and the radio) go out with bit 15, and the bridge passes registers above $18 only with it, so no tune reaches them. The tunes' frequencies are scaled for the SIDKick's PHI2 (986,842 Hz), as in `make sidkick`.

The log (every 5 s): words seen, resets, events lost (the queue between the cores full: never expected), and the SIDKick's writes; then the raw bus (RCLK and CS# edges, the last word latched) and the edges on every free pin (GP2-8, GP16-19). Those find a loose wire: in the first test only SCK and RCLK arrived, every word read 0000 (as a reset) and no write went out. A tune makes a few hundred words a second, each with bits 14 and 13 set (`61xx`: amplifier on, out of reset).

## VICE

[../../vice](../../vice) is our fork of VICE as a submodule, with a SID engine "SID bridge" on its branch `sid-bridge`. It can also send its picture to the clock: [../controller](../controller/README.md#vice); `make vice-scope` and `make vice-game` do both when the bridge is plugged in at the start, and play on the Mac when it isn't.

```sh
git submodule update --init vice
brew install autoconf automake pkgconf xa dos2unix sdl2 sdl2_image libusb
cd firmware/sid-bridge && make vice
make vice-run                                        # x64sc
build-vice/src/vsid -directory $PWD/build-vice/data -sidengine 9 tune.sid
```

VICE's menu is inside its window: F10 opens it (fn+F10 if the Mac's F keys are set to volume etc.), arrows and Return move in it. There: Machine settings, Model settings, SID settings, SID Model (in vsid: SID settings, SID Model), "6581 (SID bridge)" or "8580 (SID bridge)"; the SIDKick emulates the chip chosen. The port and the latency have no menu entry. Options: `-sidengine 9`, `-sidbridgedev <port>`, `-sidbridgelatency <ms>` (15 to 200, 40 by default). VICE finds the port by its USB product name, "SID bridge", or the clock's, and never opens another; it can be plugged in while VICE runs. Close `make monitor` and any browser page on the port first: only one program can have it.

**How it works:** VICE sends each register write with the CPU cycles since the one before, and the time every ms. The bridge plays a write 40 ms later at exactly its distance to the others, as VICE emulates in bursts. It corrects the drift between the two clocks by at most 1 µs per record. The protocol is in [../common/vice/vice_link.h](../common/vice/vice_link.h); VICE's side is `src/sid/sidbridge.c` and `src/arch/shared/hwsiddrv/sidbridge-unix-drv.c`.

- **Pitch:** the frequencies are scaled from VICE's clock (PAL or NTSC) to the SIDKick's PHI2, as for the controller's tunes.
- **Reading:** the SIDKick's bus is write-only. $D41B and $D41C come from a reSID that runs along in VICE with its output off; snapshots hold its state. A snapshot also brings back the SID engine it was saved with: after loading one made without the bridge, choose the bridge again in the menu.
- **The clock instead of the bridge:** the controller's firmware takes the same stream and plays it on its SID board ([../controller](../controller/README.md#vices-sound-on-the-sid-board)); VICE looks for the bridge first, then for the clock ("Arcade Scope Clock").
- **More than one SID:** the first plays on the bridge, the others in VICE as usual (40 ms earlier).
- **Silence:** in VICE's monitor or paused, the bridge turns the volume down after 0.5 s. In warp mode nothing is sent. When VICE ends or the plug is pulled, the SID is cleared; the controller's chip model, if it sent one, comes back.
- **Log:** the bridge's lines appear in VICE's log, and only when a write came late (a short stop of VICE does that) or was lost.

Measured (2026-12-16, on the Mac, through a USB hub): 100,000 writes/s arrive without loss; sample players need up to about 44,000. In `make fake`, the 9,983 writes of a tune outside the frequency registers (those are rescaled) are the same as in VICE's own register dump, in the same order.

## MIDI over Bluetooth

The bridge is a Bluetooth LE MIDI instrument named "SID bridge". It arranges what it gets for the SID's three voices: melody, harmony as arpeggios, bass with drums ([../common/midi](../common/midi/README.md)).

- **From the Mac, the short way:** `make midi FILE=song.mid`, or several files with `build-host/midi_play *.mid`. It finds the bridge itself. The terminal needs the permission for Bluetooth once.
- **From a music program on the Mac:** Audio MIDI Setup, Window, Show MIDI Studio, the Bluetooth button, Connect. Then "SID bridge" is a MIDI output.
- **From an iPhone or iPad:** a MIDI file player that can connect to Bluetooth MIDI. Not in the system's Bluetooth settings: MIDI instruments don't show up there.

One sender at a time; it can be found again once that one is gone. There is no pairing, so anybody near can play on it. Notes are heard about 70 ms after they are sent: fine for files, late for playing live.

[src/midi_bt.c](src/midi_bt.c) is the radio's side (BTstack, in the background on core 0), [tools/midi_play.m](tools/midi_play.m) the Mac's player. The log has a line for MIDI: messages, how many were lost, and how many came after their time (a few do while a connection is set up).

Measured (2026-12-16): two test songs from the Mac, every message arrived, none late while playing; VICE at 100,000 writes/s still without loss with the radio on.
