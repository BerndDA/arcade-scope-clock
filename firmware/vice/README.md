# VICE with the clock

[../../vice](../../vice) is our fork of the C64 emulator VICE, as a submodule (branch `sid-bridge`). It can play its sound on the clock's SID board, or send its picture to the clock's VIDEO scene. This folder builds and starts it; there is no firmware here. The clock's side is in [../controller](../controller/README.md).

```sh
git submodule update --init vice     # once, in the repo's root
brew install autoconf automake pkgconf xa dos2unix sdl2 sdl2_image libusb
cd firmware/vice && make vice        # build it, in build-vice/; again after a change in ../../vice
make vice-run ARGS=game.d64          # x64sc, the sound on the clock's SID board, over USB (../controller/README.md#vices-sound-on-the-sid-board)
make vice-scope ARGS=game.d64        # its picture on the clock, over Wi-Fi (../controller/README.md#vice); the sound on the Mac
make vice-game ARGS=giana.d64        # the same, a game it knows as shapes (../controller/README.md#games-as-shapes)
make fake                            # a pseudo-terminal in place of the clock, to try VICE's SID without hardware
build-vice/src/vsid -directory $PWD/build-vice/data -sidengine 9 tune.sid
```

Disk images can go in `d64/`: they stay out of git.

## The SID

The SID engine is called **"SID bridge"** in VICE, after a second Pico that stood in for the SID board until it was built (removed in December 2026, `git show 10ee7d7:firmware/sid-bridge/README.md`; with it went a Bluetooth MIDI instrument).

VICE's menu is inside its window: F10 opens it (fn+F10 if the Mac's F keys are set to volume etc.), arrows and Return move in it. There: Machine settings, Model settings, SID settings, SID Model (in vsid: SID settings, SID Model), "6581 (SID bridge)" or "8580 (SID bridge)"; a SIDKick on the board emulates the chip chosen. The port and the latency have no menu entry. Options: `-sidengine 9`, `-sidbridgedev <port>`, `-sidbridgelatency <ms>` (15 to 200, 40 by default). VICE finds the port by its USB product name, "Arcade Scope Clock", and never opens another; it can be plugged in while VICE runs. Close `make monitor` and any browser page on the port first: only one program can have it.

**How it works:** VICE sends each register write with the CPU cycles since the one before, and the time every ms. The clock plays a write 40 ms later at exactly its distance to the others, as VICE emulates in bursts. It corrects the drift between the two clocks by at most 1 µs per record. The protocol is in [../common/vice/vice_link.h](../common/vice/vice_link.h); VICE's side is `src/sid/sidbridge.c` and `src/arch/shared/hwsiddrv/sidbridge-unix-drv.c`.

- **Pitch:** the frequencies are scaled from VICE's clock (PAL or NTSC) to the SID's PHI2, as for the clock's tunes.
- **Reading:** the bus is write-only. $D41B and $D41C come from a reSID that runs along in VICE with its output off; snapshots hold its state. A snapshot also brings back the SID engine it was saved with: after loading one made without the clock, choose the engine again in the menu.
- **More than one SID:** the first plays on the clock, the others in VICE as usual (40 ms earlier).
- **Silence:** in VICE's monitor or paused, the volume goes down after 0.5 s. In warp mode nothing is sent. When VICE ends or the plug is pulled, the SID is cleared.

In `make fake`, the 9,983 writes of a tune outside the frequency registers (those are rescaled) are the same as in VICE's own register dump, in the same order (2026-12-16).
