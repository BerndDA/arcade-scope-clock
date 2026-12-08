# Controller firmware (Pico 2 W)

The clock's firmware: plain Pico SDK, C. So far it drives the circle generator's inputs (square waves, SYNC, LDAC, BLANK, mux, the DACs over SPI) from the shared display list ([../common/scope](../common/scope/README.md)), with the test pattern, the clock faces and the three games, checks its own output, gets the time over Wi-Fi (NTP), takes the ODROID-GO gamepad over Bluetooth LE ([../odroid-go-gamepad](../odroid-go-gamepad/README.md)) and shows its state on the Pico's LED. Sound comes with the SID board, a menu with the encoder.

```sh
. ./env.sh                          # Pico SDK 2.3.1 from the external drive (../README.md)
cmake -B build && ninja -C build    # build/scope_clock.uf2
picotool load -x build/scope_clock.uf2 -f   # flash: -f reboots a running board into BOOTSEL itself
make check                          # host test of stream.c, no Pico needed
```

A new Pico: hold BOOTSEL while plugging it in, then `picotool load -x build/scope_clock.uf2`.

## Commands (USB serial, 115200)

| Key | |
| --- | --- |
| `t` `d` `a` | test pattern, digital clock (the start), analog clock |
| `r` | burn-in drift off and on (on at start) |
| `g` | next game: CORE GUARD, BEAM RUNNER, RING DIVER |
| arrow keys left/right, space or up | play without the pad (each key holds for 150 ms; the terminal's auto-repeat keeps it held) |
| `k` | self-check of the output, see below |
| `s` | statistics now (otherwise every minute): shapes and orbits per list, lists and blocks so far, the slowest refill, late refills, the drift |
| `@` then enter | `@` alone shows the time; `@18:30[:15]` or `@2026-12-24 [18:30]` sets it by hand (local time) |
| `@wifi` | store a Wi-Fi network: asks for the name and the password (echoed as `*`), then connects |
| `@sync` | connect again now |
| `@tz [TZ]` | show or set the time zone, a POSIX TZ string; Germany (`CET-1CEST,M3.5.0,M10.5.0/3`) by default |
| `b` | show the pad's reports (again: hide them) |
| `@forgetpad` | forget the paired pad and search again |
| `?` | help |
| Pad **Start** | next clock face or game (digital, analog, CORE GUARD, BEAM RUNNER, RING DIVER) |
| Pad d-pad left/right, **A**, **B** or up | play: left, right, fire (jump) |

A terminal: `screen /dev/cu.usbmodem* 115200` (leave with Ctrl-A, K, y).

## Files

| File | |
| --- | --- |
| [src/main.c](src/main.c) | Core 0: draws the scene at 50 Hz into a free display list and hands it over; the commands |
| [src/beam.c](src/beam.c), [beam.h](src/beam.h) | Core 1: the PIO state machines, their DMA, the refills; the three display lists shared with core 0 |
| [src/beam.pio](src/beam.pio) | The PIO programs: `orbit`, `dac_spi`, and `capture` for the self-check |
| [src/stream.c](src/stream.c), [stream.h](src/stream.h) | Display list to the two streams (platform-free, tested on the host) |
| [src/selfcheck.c](src/selfcheck.c) | Records GP2..GP19 with PIO1 and compares with what was sent |
| [src/timesync.c](src/timesync.c), [timesync.h](src/timesync.h) | Wi-Fi, NTP and the clock |
| [src/settings.c](src/settings.c), [settings.h](src/settings.h) | The Wi-Fi network and the time zone in the flash |
| [src/pad.c](src/pad.c), [pad.h](src/pad.h) | The gamepad: search, pairing, HID over GATT (BTstack) |
| [src/btstack_config.h](src/btstack_config.h), [src/clock_gatt.gatt](src/clock_gatt.gatt) | BTstack's settings (LE only) and the clock's own small GATT database |
| [src/led.c](src/led.c), [led.h](src/led.h) | The status LED |
| [src/lwipopts.h](src/lwipopts.h) | lwIP: DHCP, DNS, SNTP every hour |
| [test/stream_test.c](test/stream_test.c) | Host test (`make check`) |

## How the output works

One orbit is 32 µs (31.25 kHz), 64 steps of 0.5 µs.

- **`orbit`** (PIO0, SM0) writes one byte per step to GP2..GP8: SIN_SQ, COS_SQ, SYNC, LDAC, BLANK, MUX_A0, MUX_A1. The cosine square leads the sine square by 90°. SYNC is high for the first 2 µs and LDAC low for the first 1 µs of every orbit; the mux changes together with LDAC. BLANK (high = beam on) follows the shape's octant mask; after the DACs or the mux change, the first `settle` steps stay dark (now 4 = 2 µs). Octant 0 (a circle's leftmost point) starts at `blank_phase` (now step 48): the 74LVC2G04 and the bandpass filter on the circle generator both invert, so X follows +sin and Y +cos. Both values are set in `main.c` and get calibrated on the scope once the circle generator runs; the blanking can move in 0.5 µs (5.6°) steps.
- **`dac_spi`** (PIO0, SM1) waits for each LDAC pulse to end, then sends four words in SPI mode 0 at 9.4 MHz: the DAC8812's X and Y sizes (CS_SIZE, 18 bits: `01`/`10` + 16) and the MCP4922's X and Y centres (CS_POS, 16 bits). These are the next orbit's values; its LDAC pulse moves them to the outputs. They are done about 10 µs into the orbit.
- **DMA:** each state machine has two channels chained into a ring, each over a block of 32 orbits (1 ms). When both are done with a block, core 1 refills it from the display list (66 µs at most, measured with Wi-Fi, the pad and the games running) and points the channels back at it. The refill runs from RAM: from flash it waited on the XIP cache, which Wi-Fi and Bluetooth on core 0 keep filling, and took up to 650 µs. Core 1 does nothing else, so Wi-Fi and Bluetooth on core 0 can't upset the picture. If the data ever stopped, the pins would stay put and SYNC would stop: the circle generator's spot killer darkens the beam.
- **Display lists:** three, so core 0 always has a free one: one shown, one waiting, one being drawn. At the end of the list it shows, core 1 takes the waiting one, or shows the same again (a short list repeats several times per 20 ms).

## Burn-in drift

The whole picture wanders slowly, so the tube doesn't burn the digits in: by up to 3 % of the half width (about 1 mm on the DG7-32) in X and Y, as in the simulator, `0.03 sin(t / 97 s)` and `0.03 sin(t / 131 s + 1)` (periods of about 10 and 14 minutes). The display list adds it to every centre. The test pattern stays still, as it is for setting up.

## Games

The three games from [../common/scope](../common/scope/README.md) run as scenes: each starts in attract mode (it plays itself) until fire. The main loop updates the game at a steady 50 Hz (dt 0.02 s) and draws it; their lists are small (13 to 142 orbits per frame, 625 fit in 20 ms). The sound effects they queue are dropped until the SID board is there.

## Time

The time is UTC as an offset to the Pico's microsecond timer, shown in the time zone from the settings (summer time switches by itself). No battery: after a power cut it is unknown (the digital clock shows `--:--`) until NTP answers or it is set by hand.

With a network stored, the Pico connects at start-up and stays connected. lwIP's SNTP asks `pool.ntp.org`, `time.google.com` or `time.cloudflare.com` at once and then every hour, which keeps the crystal's drift (a few seconds a day) out of sight. A failed or lost connection is tried again after a minute. The Wi-Fi driver runs in the background on core 0 (`pico_cyw43_arch_lwip_threadsafe_background`); `timesync_poll()` in the main loop walks through the connection's steps, so drawing never waits on the network.

**Settings** (network, time zone) live in one 4 KB flash sector with a checksum, below BTstack's two sectors for the pad's pairing keys; the flash's last sector stays free (erratum RP2350-E10: a UF2 copied onto the drive may write there). Settings from the earlier place, the last sector, are moved on the first start. Nothing may read the flash while it is written, so a save stops the output first: core 1 stops the state machines with the beam dark (BLANK low, LDAC and the chip selects high), then waits in RAM with its interrupts off; core 0 erases and writes with its interrupts off; then the output starts again. The beam is dark for about 50 ms; the self-check passes after a save. BTstack's writes (a new pairing) go through the same pause: `beam.c` provides the SDK's flash safety helper, so `flash_safe_execute` stops the output too.

## Gamepad

The ODROID-GO gamepad ([../odroid-go-gamepad](../odroid-go-gamepad/README.md)) is a BLE HID device; the Pico is the central, with BTstack's HID host (HID over GATT) on the Wi-Fi chip's radio, next to Wi-Fi. `pad_poll()` in the main loop prints its log lines, `pad_get()` gives the stick (left, right, up, down) and the buttons.

- **Search:** an active scan for the name `Scope Clock Pad` (it may only be in the scan response), so no other HID device nearby gets picked.
- **Pairing:** "Just Works" with bonding, nothing to confirm. The pad offers only legacy pairing; BTstack allows only Secure Connections by default, so `pad.c` turns that off (otherwise: `pairing failed (0x05, reason 3)`).
- **Again:** the pad's address is stored (BTstack's TLV, only when it changed: every flash write darkens the beam for a moment). After a restart or a lost link the Pico connects to it directly, twice, then searches again. If the pad lost its bond (reflashed), the Pico drops its own and pairs anew.
- `@forgetpad` drops the bond and searches.
- The report is 6 bytes after the report ID: buttons, X and Y (0, 16384 or 32767), and a hat byte. The buttons are A `0x01`, B `0x02`, Select `0x04`, Start `0x08`, Menu `0x10`, Volume `0x20`.

## LED

The Pico's LED (on the Wi-Fi chip) shows the state, most urgent first:

| LED | |
| --- | --- |
| one short flash every 2 s | time unknown, no Wi-Fi network stored (`@wifi`) |
| fast blink | time unknown: connecting to Wi-Fi or waiting for NTP |
| two short flashes every 2 s | time known, the pad isn't connected (searching) |
| on | all fine; off for a moment on each pad button |

## Self-check

`k` shows a test list of eight different shapes, records GP2..GP19 with PIO1 at 37.5 MHz for three orbits and compares:

- each orbit's length (from LDAC to LDAC),
- each step's seven pins against what `stream.c` builds for that shape (square waves, SYNC, LDAC, blanking with settling, mux),
- the four SPI words after each LDAC pulse: chip, bit count and value, which must be the next shape's,
- that the shapes come in order.

It needs nothing connected: the pins are read back inside the RP2350. Result on the first board: `orbit 32000 ns, SPI done 9946 ns after the orbit starts`, `all as sent`.

Without the circle generator the ribbon's 74HCT541 buffers have no 5 V (it comes from the generator through J1), so nothing leaves J1; the Pico's own pins carry the 3.3 V signals.
