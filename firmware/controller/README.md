# Controller firmware (Pico 2 W)

The clock's firmware: plain Pico SDK, C. So far it drives the circle generator's inputs (square waves, SYNC, LDAC, BLANK, mux, the DACs over SPI) from the shared display list ([../common/scope](../common/scope/README.md)), with the test pattern, the clock faces, the three games, SID TUNES, a web radio and a menu, plays the clock's own sounds (the games' effects, BEAM RUNNER's music, the Westminster chimes every quarter hour) as SID writes, checks its own output, gets the time over Wi-Fi (NTP), takes the ODROID-GO gamepad over Bluetooth LE ([../odroid-go-gamepad](../odroid-go-gamepad/README.md)) and shows its state on the Pico's LED. They are heard with the SID board, or on the Mac now (the viewer, below); the encoder for the menu comes later.

```sh
make build                          # build/scope_clock.uf2 (sources env.sh: Pico SDK 2.3.1 from the external drive, ../README.md); prints flash and RAM in use
make flash                          # build and load; a running board is rebooted into BOOTSEL itself
make flash SID=SIDKICK              # a SIDKick pico in the SID board's socket (below); SID=BOARD, the default, is for a real SID there. Kept in the build folder
make flash CLIP=1                   # with @digi's test clip (below), 474 KB of flash; the build folder keeps it, CLIP=0 goes back
make flash TUBE=DG7-32              # for the DG7-32 instead of the DG7-74A (hardware/tube-board-74a, the default); the build folder keeps it, TUBE=DG7-74A goes back
make flash WINDOW=5                 # text lit only near its lines' middles, in the scenes, not the menu (below, @strokes); the build folder keeps it, WINDOW=0 (the default) goes back
make flash WINDOW_BRIGHT=1.5        # windowed text brighter by that factor (1, the default; judge it on @strokes, up/down)
make serve                          # what the clock plays, from this Mac over the home network (below): tunes, comics, songs, games
make random-tunes                   # 20 random tunes from HVSC into server/tunes/random/ (N=40 FROM=GAMES ...)
make hvsc                           # all of a local HVSC that plays, 60,000 tunes, for SID TUNES to pick from at random
make top-tunes                      # 100 hand-picked classics (tools/top_tunes.txt) into server/tunes/top/
make comics                         # the xkcd comics in tools/comics.txt, converted on this Mac, into server/comics.bin
make giana D64=game.d64             # a C64 game from your disk image (below); also bubble, frogger, boulder, thrust
make monitor                        # the serial console below in this terminal; Ctrl+C stops it
make viewer                         # the picture and the sound on the Mac, in Chrome (below); Ctrl+C stops it
make flash-sidkick                  # the same for a bare Pico 2 W with a SIDKick pico wired to it (below), in build-sidkick/
make check                          # host test of stream.c, no Pico needed
make preview                        # the menu as the beam draws it: build-host/menu-*.png, docs/menu.png, docs/menu-own.png; @cal and @strokes: docs/cal.png, docs/strokes.png
```

By hand: `. ./env.sh`, then `cmake -B build && ninja -C build` and `make flash`. The program lies in a partition of its own beside Mario Kart, the Wi-Fi firmware in another. A new Pico: hold BOOTSEL while plugging it in, then `make flash` in [../boot](../boot/README.md), once.

## Commands (USB serial, 115200)

| Key | |
| --- | --- |
| `t` `d` `a` | test pattern, digital clock (the start), analog clock (the crazy one: `@scene crazy`) |
| `m` | the menu; in it the arrow keys (or `w` `s` `a` `d`) choose and change, enter or space picks, `q`, `m` or backspace close it |
| `r` | burn-in drift off and on (stored) |
| `g` | next game: CORE GUARD, BEAM RUNNER, RING DIVER, SID TUNES, WEB RADIO, COMICS, KIWI DES SCHICKSALS, VIDEO, GIANA SISTERS, TRAILER, BUBBLE BOBBLE, VECTREX, GAME BOY, FROGGER, BOULDER DASH, THRUST, SNES TUNES, MOD TUNES |
| `v` | VIDEO: TV or a video from the Mac over Wi-Fi ([below](#video)) |
| arrow keys left/right, space or up | play without the pad (each key holds for 150 ms; the terminal's auto-repeat keeps it held) |
| `k` | self-check of the output, see below |
| `s` | statistics now (otherwise every minute): shapes and orbits per list, lists and blocks so far, the slowest refill, late refills, the drift |
| `@` then enter | `@` alone shows the time; `@18:30[:15]` or `@2026-12-24 [18:30]` sets it by hand (local time) |
| `@wifi` | store a Wi-Fi network: asks for the name and the password (echoed as `*`), then connects |
| `@sync` | connect again now |
| `@server [HOST[:PORT]\|off]` | show or set where the games, tunes and comics come from ([below](#files-from-a-server)); without a port 8766; `off`: none |
| `@tz [TZ]` | show or set the time zone, a POSIX TZ string; Germany (`CET-1CEST,M3.5.0,M10.5.0/3`) by default |
| `b` | show the pad's reports (again: hide them) |
| `@scene [NAME\|N]` | the scenes with their numbers, or straight into one by name (its start, case ignored) or number; a game starts at once, not in attract mode |
| `@NAME`, `@games` | A program of its own ([../boot](../boot/README.md)) by its name, as GAMES in the menu: `@kart`, `@fzero`, `@mworld`, `@wolf`, `@jack`, `@doom`; `@games` lists those there are. The one in the flash starts at once, another the clock loads from the server first, about 9 s ([below](#another-snes-game-into-the-flash)), Doom the boot loader, about 25 s. Right after a start it waits for the Wi-Fi and the server's list (LOADING, at most 45 s; B cancels); back: START or SELECT held there, or QUIT in its menu |
| `@vectrex [NAME\|N]` | the Vectrex's cartridges, or VECTREX with one at once, e.g. `@vectrex clean` |
| `@mod N` | MOD TUNES with song N of the server's list at once ([below](#mod-tunes)) |
| `@snes N` | SNES TUNES with song N of the server's list at once ([below](#snes-tunes)) |
| `@gameboy [NAME\|N]` | the Game Boy's cartridges, or GAME BOY with one at once; `@gameboy phase D`: its picture's phase, if it is double; `@gameboy strokes` or `picture`: how Super Mario Land is drawn ([below](#game-boy)) |
| `@digi [6581\|8580] [16\|22\|32\|44] [s0\|s1\|s2] [dac\|sid]` | a sampled test clip on the SID (below; only in a build with `CLIP=1`; `dac`/`sid` only with a SIDKick: `SID=SIDKICK` or `make sidkick`); again: stop |
| `@radio`, `@radio N [options]`, `@radio http://...`, `@radio off` | web radio on the SID (below): the stations, play one, stop |
| `@sidtest` | a fixed test on the SID to find a bad bus line ([below](#without-the-sid-board-a-sidkick-pico)); again: stop |
| `@sidline [BAUD]` | what comes over the SIDKick's wire back to GP1 ([../sidkick](../sidkick/README.md#the-way-back)), for a second: 1 Mbaud unless said otherwise. It counts the errors in the bytes that the tryout firmware sends (key `a`); the SNES firmware's packets, 800 bytes a second, are all "out of order" |
| `@stick [BAUD] NAME` | a trial: a file from the USB stick on the SIDKick ([../sidkick](../sidkick/README.md#a-usb-stick)), its checksum and how long it took; it isn't kept. 3,000,000 baud unless said otherwise, which is the most. The test pattern meanwhile and for 4 s after, in which the next one begins at once, then the scene from before |
| `@sidpower`, `@sidpower on` | whether the SIDKick has power, and with it the power board's 5 V. Without, the lines to the circle generator and the SID board rest (no picture on the scope, no sound; the viewer goes on) until it has; the clock looks by itself at its start, but not again once they are on: so say it after switching the power board off with USB in. `on`: on, whatever it finds, for example with the SID board unplugged. Only with `SID=SIDKICK` and the wire back to GP1. Why: [lines.h](src/output/lines.h), [#29](https://github.com/BerndDA/arcade-scope-clock/issues/29) |
| `@fill` | what is new on the server to [the USB stick](#from-a-usb-stick) on the SIDKick, as USB STICK in the menu |
| `@sidkick` | calls the SIDKick's updater and shows the update card ([below](#new-firmware-for-the-sidkick)); `make update` in [../sidkick](../sidkick/README.md#updates-over-the-bus) says it by itself |
| `@cal`, `@cal reset` | calibrating the circle generator ([below](#calibrating-the-circle-generator)): arrows up/down choose SIZE, Y/X, PHASE or SETTLE, left/right change it; `@cal` again: the test pattern |
| `@volume`, `@volume N` | how loud everything is, 0 (silent) to 14 (the start), in even steps, the speaker and the line out, as the [encoder](#with-the-encoder) turns it; only with a SIDKick. Kept with the scene and the station. The SID: the SIDKick's own volume (its config byte 3), applied as its chip is, so notes may wait 10 ms. SNES TUNES, MOD TUNES by the SIDKick, and samples in 11 bits (`fine`): our firmware there does it ([../sidkick](../sidkick/README.md#songs-and-samples)). Mario Kart, F-Zero and Mario World, too: they start as loud as the clock was, by a register that a restart keeps (`BOOT_VOLUME` in [boot.h](../common/boot/boot.h)). Samples by its DAC mode with 8 bits (VIDEO's sound): the clock makes them quieter. Doom, Wolfenstein and Jack in the Dark don't know it yet: [#30](https://github.com/BerndDA/arcade-scope-clock/issues/30) |
| `@bright`, `@bright N`, `@bright code N` | the tube's brightness as BRIGHTNESS in the menu: show it, set and save 1 to 10, or the DAC's own value (0 the brightest, 4095), not saved, for measuring |
| `@spot` | tests the circle generator's spot killer: SYNC off for 3 s while the picture is still drawn, so nothing can burn in. Dark, then the picture again: it works; the picture stays: it doesn't, or Z isn't connected. Unplugging the controller doesn't show this: BLANK's pull-down darkens the beam then |
| `@letters` | the letters' brightness test page ([below](#the-letters-brightness)): left/right THIN, up/down the list's length; again: the test pattern |
| `@spiral` | a spiral of quarter ellipses ([below](#spirals)): left/right the DAC loads earlier/later (0.5 µs), up/down the turns; again: the test pattern |
| `@tilt` | tilted ellipses, an atom ([below](#tilted-ellipses)): left/right WAIT off/on for the cosine filter, up/down turning or standing; again: the test pattern |
| `@strokes` | lines lit only near their middle, against OFF and THIN ([below](#strokes-lit-only-where-the-beam-is-fastest)): left/right the window, up/down WINDOW's brightness; again: the test pattern |
| `?` | help |
| Pad **Start** | next clock face or game (digital, analog, crazy, WEATHER, CORE GUARD, BEAM RUNNER, RING DIVER, SID TUNES, WEB RADIO, COMICS, KIWI DES SCHICKSALS, VIDEO, GIANA SISTERS if it is loaded, TRAILER, BUBBLE BOBBLE, VECTREX, FROGGER, BOULDER DASH, THRUST, SNES TUNES if they are loaded, MOD TUNES with a server or a stick) |
| Pad d-pad left/right, **A**, **B** or up | play: left, right, fire (jump) |
| Pad **Menu** or **Select** | the menu, see below |
| **Encoder** | turned: the volume; pushed: the menu ([below](#with-the-encoder)) |

`make monitor` ([tools/monitor.py](tools/monitor.py), Python's standard library only) shows the console and passes the keys on, arrows included; Ctrl+C stops it, and after a restart of the Pico (`make flash`) it connects again by itself. `PORT=/dev/cu.usbmodem…` picks the port if more than one Pico is connected. `screen /dev/cu.usbmodem* 115200` works too (leave with Ctrl-A, K, y).

## Files

`src/` has four folders; each is searched for headers, so an `#include` names no folder.

| File | |
| --- | --- |
| **[src/system/](src/system)** | **the main loop, the settings, Wi-Fi, the pad** |
| [main.c](src/system/main.c), [app.h](src/system/app.h) | Core 0: the scenes, the menu, the keys and the pad's buttons; draws the scene at 50 Hz into a free display list and hands it over. `app.h`: what the console may see and do |
| [mode.c](src/system/mode.c), [mode.h](src/system/mode.h), [link/](link) | The modes: scenes with a machine of their own behind one interface, their variables in the same RAM ([below](#the-modes-shared-ram)) |
| [encoder.c](src/system/encoder.c), [encoder.h](src/system/encoder.h) | The rotary encoder on J2: its clicks by interrupt, its switch pushed or held; its test: [test/encoder_test.c](test/encoder_test.c) |
| [cards.c](src/system/cards.c), [cards.h](src/system/cards.h) | The pad's cards: each scene's, the menu's, `@cal`'s, `@letters'`, `@strokes'`, `@tilt`'s and `@spiral`'s |
| [console.c](src/system/console.c), [console.h](src/system/console.h) | The serial console's line after `@` (`@wifi`, `@tz`, `@cal`, `@radio`, ...) and the help |
| [roms.c](src/system/roms.c), [roms.h](src/system/roms.h) | The games from the USB stick or the server: their list, the choice in the menu, the file into the shared RAM; its test: [test/roms_test.c](test/roms_test.c); [crc32.c](src/system/crc32.c) checks it |
| [install.c](src/system/install.c), [install.h](src/system/install.h) | A SNES game from the server into the flash while the picture goes on ([below](#another-snes-game-into-the-flash), [test/install_test.c](test/install_test.c)) |
| [fetch.c](src/system/fetch.c), [fetch.h](src/system/fetch.h) | A file from a server in the home network into RAM, over HTTP; `@fetch` ([below](#files-from-a-server)) |
| [remote.c](src/system/remote.c), [remote.h](src/system/remote.h) | One kind of files from the server: its list, the chosen file and the next one ahead, trying again; for SID TUNES, SNES TUNES, MOD TUNES and COMICS ([test/remote_test.c](test/remote_test.c)) |
| [notes.c](src/system/notes.c), [notes.h](src/system/notes.h) | The scene, the station and the own menus' values, kept on the USB stick, the gamepad and the server |
| [keep.c](src/system/keep.c), [keep.h](src/system/keep.h) | The notes and the saves on the USB stick: when it is asked, and files that outlast a power cut; its test: [test/keep_test.c](test/keep_test.c) |
| [shelf.c](src/system/shelf.c), [shelf.h](src/system/shelf.h) | The programs beside the clock, by name: which are there, in the flash or on the server |
| [times.c](src/system/times.c), [times.h](src/system/times.h) | What these keep (best times, records, saved games), between the USB stick, the server, the gamepad's card and them ([../boot](../boot/README.md#what-a-game-keeps)); its test: [test/times_test.c](test/times_test.c) |
| [brightness.c](src/output/brightness.c), [brightness.h](src/output/brightness.h) | The tube's brightness: the DAC on the tube board, over I2C1 (GP14, GP15) |
| [settings.c](src/system/settings.c), [settings.h](src/system/settings.h) | The settings in the flash: the Wi-Fi network, the time zone, the server and the rest that rarely changes |
| [timesync.c](src/system/timesync.c), [timesync.h](src/system/timesync.h) | Wi-Fi, NTP and the clock |
| [pad.c](src/system/pad.c), [pad.h](src/system/pad.h) | The gamepad: search, pairing, HID over GATT (BTstack), the cards for its screen |
| [btstack_config.h](src/system/btstack_config.h), [clock_gatt.gatt](src/system/clock_gatt.gatt) | BTstack's settings (LE only) and the clock's own small GATT database |
| [lwipopts.h](src/system/lwipopts.h) | lwIP: DHCP, DNS, SNTP every hour |
| [led.c](src/system/led.c), [led.h](src/system/led.h) | The status LED |
| [viewer.c](src/system/viewer.c), [viewer.h](src/system/viewer.h) | The Mac viewer: the display list and the SID writes over USB, the packet format |
| **[src/output/](src/output)** | **the output to the circle generator** |
| [beam.c](src/output/beam.c), [beam.h](src/output/beam.h) | Core 1: the PIO state machines, their DMA, the refills; the three display lists shared with core 0 |
| [beam.pio](src/output/beam.pio) | The PIO programs: `orbit`, `dac_spi`, and `capture` for the self-check |
| [stream.c](src/output/stream.c), [stream.h](src/output/stream.h) | Display list to the two streams (platform-free, tested on the host) |
| [vfill.c](src/output/vfill.c), [vfill.h](src/output/vfill.h) | A video frame as the streams for the PIO: rings or lines at 16 MHz |
| [lines.c](src/output/lines.c), [lines.h](src/output/lines.h) | The lines to the circle generator and the SID board off while the power board is, so that the Pico on USB doesn't feed them |
| [selfcheck.c](src/output/selfcheck.c), [selfcheck.h](src/output/selfcheck.h) | Records GP2..GP19 with PIO1 (into a picture list that is free meanwhile) and compares with what was sent |
| [calib.c](src/output/calib.c), [calib.h](src/output/calib.h) | `@cal`: size, the circles' Y/X, the blanking's phase and the settle time, and their picture |
| [letters.c](src/output/letters.c), [letters.h](src/output/letters.h) | `@letters`: the same text with and without THIN, at four sizes, WINDOW's brightness, the list padded to 312 orbits |
| [spirals.c](src/output/spirals.c), [spirals.h](src/output/spirals.h) | `@spiral`: the turning spiral of `common/scope/spiral.c`, the DAC loads' shift (`quarter_shift`, not stored; 0 was best on the HM 412), the turns |
| [tilted.c](src/output/tilted.c), [tilted.h](src/output/tilted.h) | `@tilt`: the atom of `common/scope/tilt.c`, WAIT on or off, turning or standing, its orbits on the console |
| [strokes.c](src/output/strokes.c), [strokes.h](src/output/strokes.h) | `@strokes`: the same text and strokes OFF, THIN and WINDOW (`scope_dl_window`), each column's orbits, WINDOW's brightness, the list padded to 312 orbits |
| **[src/sound/](src/sound)** | **the SID board and what plays on it** |
| [sound.c](src/sound/sound.c), [sound.h](src/sound/sound.h) | The clock's own sounds with the shared driver ([../common/sound](../common/sound/README.md)): effects, BEAM RUNNER's music (the level's), chimes |
| [sid_bus.c](src/sound/sid_bus.c), [sid_bus.h](src/sound/sid_bus.h) | The SID board's bus (PHI2, the 595s on SPI1, CS#, OE#) and the timed queue of writes |
| [sidkick.c](src/sound/sidkick.c), [sidkick.h](src/sound/sidkick.h), [sidkick_card.c](src/scenes/sidkick_card.c) | `@sidkick`: new firmware for the SIDKick from USB to the SID's bus, and the card that shows it |
| [fill.c](src/system/fill.c), [fill.h](src/system/fill.h), [fill_card.c](src/scenes/fill_card.c) | `@fill`: the USB stick filled from the server, and the card |
| [sidtest.c](src/sound/sidtest.c), [sidtest.h](src/sound/sidtest.h) | `@sidtest`: voices, data bits and volume in turn, to find a bad bus line |
| [tunes.c](src/sound/tunes.c), [tunes.h](src/sound/tunes.h) | SID TUNES: the tunes from the server, the C64 emulator's play calls, the Sound scene's input |
| [digi_play.c](src/sound/digi_play.c), [digi_play.h](src/sound/digi_play.h), [digi_clip.S](src/sound/digi_clip.S), [digi/clip.raw](digi/clip.raw) | Sampled sound on the SID, for the radio and `@digi`: the test clip, played from the flash (`CLIP=1`) |
| [radio.c](src/sound/radio.c), [radio.h](src/sound/radio.h) | `@radio`: an MP3 stream over HTTP, decoded and played as digis |
| [stations.c](src/sound/stations.c), [stations.h](src/sound/stations.h) | The radio's stations: the list from the server, or its own |
| [vice.c](src/sound/vice.c), [vice.h](src/sound/vice.h) | VICE's SID over USB: taking the port's input and the SID, and giving them back |
| **[src/scenes/](src/scenes)** | **the menu and the scenes that need more than the shared picture code** |
| [loading.c](src/scenes/loading.c), [loading.h](src/scenes/loading.h) | The picture while a SNES game is loaded: its name, a turning coin, a bar; moved by core 1; the boot loader's, too ([../boot](../boot/README.md)) |
| [menu.c](src/scenes/menu.c), [menu.h](src/scenes/menu.h) | The menu's lines and what they do; the scenes (drawn by `scope_menu_draw` in [../common/scope](../common/scope/README.md)) |
| [volume.c](src/scenes/volume.c), [volume.h](src/scenes/volume.h) | The volume by the encoder, and its bar |
| [games.c](src/scenes/games.c), [games.h](src/scenes/games.h) | The clock's own games and KIWI DES SCHICKSALS as modes (the shared picture code does the rest) |
| [weather_scene.c](src/scenes/weather_scene.c), [weather_scene.h](src/scenes/weather_scene.h) | WEATHER as a mode: fetched from the server every 15 min while it is on (drawn by the shared picture code); its test: [test/weather_test.c](test/weather_test.c) |
| [comics.c](src/scenes/comics.c), [comics.h](src/scenes/comics.h) | COMICS as a mode: from the server (drawn by the shared picture code) |
| [giana.c](src/scenes/giana.c), [giana.h](src/scenes/giana.h) | GIANA SISTERS: the C64 game on the shared emulator (`make giana`); [c64load.c](src/scenes/c64load.c) brings its file, and the next four's |
| [bubble.c](src/scenes/bubble.c), [bubble.h](src/scenes/bubble.h) | BUBBLE BOBBLE, level 1: the same (`make bubble`) |
| [frogger.c](src/scenes/frogger.c), [frogger.h](src/scenes/frogger.h) | FROGGER: the same (`make frogger`) |
| [boulder.c](src/scenes/boulder.c), [boulder.h](src/scenes/boulder.h) | BOULDER DASH: the same (`make boulder`) |
| [thrust.c](src/scenes/thrust.c), [thrust.h](src/scenes/thrust.h) | THRUST: the C64's own screen as lines (`make thrust`) |
| [vectrex_scene.c](src/scenes/vectrex_scene.c), [vectrex_scene.h](src/scenes/vectrex_scene.h) | VECTREX: the shared Vectrex ([../common/vectrex](../common/vectrex/README.md)) with the ROMs from the server, its analog side on core 1, its lines and its sound |
| [mod_tunes.c](src/scenes/mod_tunes.c), [mod_tunes.h](src/scenes/mod_tunes.h) | MOD TUNES: the Amiga's modules and FastTracker's songs, by the SIDKick from its USB stick, else mixed on the clock ([../common/mod](../common/mod/README.md)) and played as the radio is |
| [clock_menu.c](src/scenes/clock_menu.c), [clock_menu.h](src/scenes/clock_menu.h) | The clock faces' own menu |
| [crazy_scene.c](src/scenes/crazy_scene.c), [crazy_scene.h](src/scenes/crazy_scene.h) | CRAZY CLOCK as a mode: the acts from the server ([../common/crazy](../common/crazy/README.md)) |
| [dac_menu.c](src/scenes/dac_menu.c), [dac_menu.h](src/scenes/dac_menu.h) | WEB RADIO's, MOD TUNES' and GAME BOY's own menus: the SIDKick's LED |
| [help.c](src/scenes/help.c), [help.h](src/scenes/help.h) | The setup pictures' own menus: their help, the calibration's RESET |
| [snes_tunes.c](src/scenes/snes_tunes.c), [snes_tunes.h](src/scenes/snes_tunes.h) | SNES TUNES: the songs from the server, their program on our sound processor ([../common/snes](../common/snes/README.md)), the sound from the SIDKick |
| [gameboy_scene.c](src/scenes/gameboy_scene.c), [gameboy_scene.h](src/scenes/gameboy_scene.h) | GAME BOY: the shared Game Boy ([../common/gameboy](../common/gameboy/README.md)) with the ROMs from the server, its screen as lines (vfill.c), or Super Mario Land as strokes ([../common/marioland](../common/marioland/README.md)) |
| [video.c](src/scenes/video.c), [video.h](src/scenes/video.h) | VIDEO: the frames over Wi-Fi (the packet format), their buffer, start and end |
| **Elsewhere** | |
| [third_party/minimp3](third_party/minimp3/README.md) | The MP3 decoder (public domain), one change: its scratch is static |
| [tools/serve.py](tools/serve.py) | The tunes, comics and SNES songs with an index, and the notes, over HTTP (`make serve`); its test: [test/serve_test.py](test/serve_test.py) |
| [tools/mode_ram.py](tools/mode_ram.py) | How much of the shared RAM each mode takes, after every build |
| [tools/weather.py](tools/weather.py) | The forecast for WEATHER, from Open-Meteo; serve.py serves it. By itself it prints it: `python3 tools/weather.py Berlin` |
| [tools/pack_comics.js](tools/pack_comics.js), [tools/comics.txt](tools/comics.txt) | Converts and packs the comics in the list (`make comics`) |
| [test/stream_test.c](test/stream_test.c), [test/vfill_test.c](test/vfill_test.c) | Host tests (`make check`) |
| [test/preview.c](test/preview.c) | The menu's, `@cal`'s and `@strokes'` pictures on the Mac (`make preview`) |

## How the output works

One orbit is 32 µs (31.25 kHz), 64 steps of 0.5 µs.

- **`orbit`** (PIO0, SM0) writes one byte per step to GP2..GP8: SIN_SQ, COS_SQ, SYNC, LDAC, BLANK, MUX_A0, MUX_A1. The cosine square leads the sine square by 90°. SYNC is high for the first 2 µs and LDAC low for the first 1 µs of every orbit; the mux changes together with LDAC. BLANK (high = beam on) follows the shape's octant mask; after the DACs or the mux change, the first `settle` steps stay dark (4 = 2 µs at the start). Octant 0 (a circle's leftmost point) starts at `blank_phase` (now step 48): the 74LVC2G04 and the bandpass filter on the circle generator both invert, so X follows +sin and Y +cos. Both are calibrated on the scope with `@cal` (below) and kept in the settings; the blanking moves in 0.5 µs (5.6°) steps.
- **`dac_spi`** (PIO0, SM1) waits for each LDAC pulse to end, then sends four words in SPI mode 0 at 9.4 MHz: the DAC8812's X and Y sizes (CS_SIZE, 18 bits: `01`/`10` + 16) and the MCP4922's X and Y centres (CS_POS, 16 bits). These are the next orbit's values; its LDAC pulse moves them to the outputs. They are done about 10 µs into the orbit.
- **The circle generator's transfer** ([src/output/stream.c](src/output/stream.c), `stream_trim`): its summers invert the position DACs (X_OUT = −2 (X_POS − 1.25 V)), so the centres go out as 4095 − code; the shape path inverts twice and stays. Without it the picture stood upside down (found on the first board). Then `@cal`'s SIZE (every shape's size, against the positions) and the circles' Y/X. The display list keeps the picture's own codes, as the simulator and the viewer read them.
- **DMA:** each state machine has two channels chained into a ring, each over a block of 32 orbits (1 ms). When both are done with a block, core 1 refills it from the display list (66 µs at most, measured with Wi-Fi, the pad and the games running) and points the channels back at it. The refill runs from RAM: from flash it waited on the XIP cache, which Wi-Fi and Bluetooth on core 0 keep filling, and took up to 650 µs. Core 1 does nothing else, so Wi-Fi and Bluetooth on core 0 can't upset the picture. If the data ever stopped, the pins would stay put and SYNC would stop: the circle generator's spot killer darkens the beam. A refill that comes late doesn't send random memory: the channels point at the block before it is filled, so its rest repeats the old lines.
- **Display lists:** three, so core 0 always has a free one: one shown, one waiting, one being drawn. At the end of the list it shows, core 1 takes the waiting one, or shows the same again (a short list repeats several times per 20 ms).

## Calibrating the circle generator

`@cal`, or CALIBRATE in the menu, shows a calibration picture instead of the test pattern; the arrow keys of the console or the pad's d-pad (held: repeats) work like the menu: up/down choose one of four values (the chosen one between arrowheads at the bottom), left/right change it. They take effect at once and are stored in the settings; the pad's card says which does what. Start on the pad, `@cal` again or any other scene leaves it; `@cal reset` sets all four back to the start. The Pico may have USB and the power board at the same time (D1 on the controller keeps them apart), so the console works at the scope too. The HM 412's settings: [11-circle-generator-test.svg](../../docs/hm412/11-circle-generator-test.svg).

![@cal's picture](docs/cal.png)

- **SIZE** (0.1 % a step, ±20 %; first): the square's sides should meet at the corners. A line's centre comes from the position DAC, exact from the reference; its length from the sine's amplitude, which the filters' trimming leaves a little off the 6 V the firmware assumes. Sides too short (corners open): right; crossing: left. Below 0 it makes every shape smaller; above 0 it moves the positions closer to the middle instead (`size` and `pos` in [stream.c](src/output/stream.c)), so the largest shapes (the clock face's rim at 0.95) keep their size and nothing runs past full scale: the whole picture comes out that much smaller, which the scope's gain makes up. Text and circles then sit right on their positions too. The first board needed +8.4 % (its sines about ±5.5 V).
- **The circles' Y/X** (0.1 % a step, ±20 %): the circle should touch all four sides of the square. The square is made of lines, sine on both axes, so it doesn't depend on the cosine filter; the circle's Y is the cosine filter's output, which a trimmed filter leaves a little off in amplitude. Too tall: left. Only circles and ellipses (mux COS) get the factor, in [stream.c](src/output/stream.c) (`cos_x`, `cos_y`). Above 1 the X sizes shrink instead, so no size runs past full scale. The scope's own X and Y gains change the square and the circle alike.
- **The phases of the filters** (RV1, RV2 on the board, no key): the cross of lines at ±45° (sine on X, sine and −sine on Y) is thin when the sine and cosine filters, the inverter and the scope's channels are in phase. Turn RV1 and RV2 until the circle stands upright and both lines are thin. A line opening into a flat ellipse is phase error; then set the Y/X again.
- **The blanking's phase** (PHASE, a 0.5 µs step, 5.6°): the two arcs on the outer circle, octants 0 and 4, should run from tick to tick (the left one from 9 o'clock up to half past 10, the right one from 3 o'clock down to half past 4). Right moves them clockwise. The start is step 48.

- **The settle time** (SETTLE, a 0.5 µs step, 0 to 4 µs; the start 2 µs): after each change of the DACs or the mux the beam stays dark that long, while they and the summers settle; otherwise it would draw a streak to the next shape. A shape drawn only once (a small circle, a letter's stroke) loses that piece of its orbit: with `blank_phase` 48 a gap clockwise from 12 o'clock, 22.5° at 2 µs. The row of small circles at the top shows it: as short as it gets without a streak between them. Longer shapes repeat and close the gap themselves. A long jump needs more: the position DAC (MCP4922) slews at only 0.55 V/µs, about 450 codes a step, so a jump across the screen takes some 4 µs. When a jump is longer than the settle time covers, the stream puts a dark orbit (32 µs) at the new place first and draws the shape whole after it ([stream.c](src/output/stream.c), `long_jump`). Before that, the first small circle (after the jump from the text at the bottom) and BEAM RUNNER's circle came out open at the top.

The self-check (`k`) knows all four values. SIZE since version 9 of the settings. `make preview` draws the picture (docs/cal.png).

## The letters' brightness

Every orbit takes 32 µs, and a shape gets at least one. Long shapes are repeated to get the same beam time per unit of length (`SCOPE_LREF`), but a stroke shorter than one orbit's worth (about 0.22 picture units for a line, which runs out and back) still gets a whole orbit: the short strokes of small text, dots and colons come out brighter than long strokes, by up to 4–5 times.

With `scope_dl.thin` above 1 ([scope.h](../common/scope/scope.h)), such a shape is shown on only one pass of the list in `every` (1/wanted orbits, at most `thin`); the stream ([stream.c](src/output/stream.c), `next_orbit`) leaves it out on the other passes, staggered by its place in the list so they don't all go dark on the same pass. Then it flickers at the list's pass rate divided by `every`: fine for a short list repeated a few hundred times a second, visible when the list is close to a whole frame (625 orbits, 50 Hz). On for text since 2026-12-18 (`SCOPE_TEXT_THIN` 4, `text_thin` in the list), in lists of at most 312 orbits (`SCOPE_THIN_MAX_ORBITS`, 100 Hz passes): judged on the HM 412 with `@letters`, it looked good up to there; in longer lists `scope_dl_thin_limit` (at the end of each list, main.c) shows every shape on every pass again. The menu is the exception (since 2026-12-28): its 300 to 430 orbits are nearly all short strokes, so thinned a pass has only 100 to 145 (over 200 a second), and it is drawn without WINDOW (below), which left the beam dark for 54 of 64 steps: calculated, 2.6 times the light per length. The clock faces and the games draw 40–100 orbits per pass, so their text has it everywhere; GIANA SISTERS, BUBBLE BOBBLE or VIDEO with long lists don't. Other short shapes (shots, sparks) stay as they were. The simulator and the viewer show every shape on every pass.

`@letters` is the test page for it (there the list isn't limited, so the flicker shows). The left column is drawn without THIN, the right one with it; left/right on the arrow keys or the d-pad choose THIN (off, 2, 3, 4, 6, 8), up/down pad the list with dark orbits to 200, 312, 416 or 625, so the passes come slower. The line at the bottom gives a pass's length on average and its rate. Start on the pad, `@letters` again or any other scene leaves it.

## Strokes lit only where the beam is fastest

An experiment (2026-12-20); for text in the scenes with `make build WINDOW=5` (below). A line is the circle generator's sine swinging out and back, so the beam slows down and stops at both ends: short strokes come out bright (THIN, above, shows them on fewer passes instead), and every line is brighter at its ends. `scope_dl_window` ([../common/scope](../common/scope/scope.h)) swings a line wider instead and lights only the part around its middle, where the beam runs fastest: w steps (of 64 an orbit, 0.5 µs each) on each side of the middle on the way back, the swing longer by 1 / sin(w·π/32) so those steps cover just the stroke. w times the orbits is chosen so the beam time per length matches a long shape's (`SCOPE_LREF`), with w near the one asked for: the beam within cos(w·π/32) of its top speed (5 steps: 88 % to 100 %). A line's mask carries it: 1 to 16 is the window, 0xFF the whole line as before (the ellipses' masks stay octants); [stream.c](src/output/stream.c) lights those steps, around step 48 after octant 0, clear of the settle steps at the orbit's start. The simulator draws it too ([beam.js](../../simulator/js/beam.js)).

The cost: only 2w of 64 steps are lit, so a windowed line takes 16/w times the orbits of a whole one: on the page about as many as OFF for the text, three times THIN's. The precision: the swing is scaled so the w steps cover the stroke exactly, but the window must sit on the swing's middle, so it depends on `@cal`'s PHASE (set in whole steps): one step off moves the stroke along its line by about a tenth of the swing. A stroke shorter than one step can light (under `SCOPE_LREF` / 32, 0.014) stays too bright and is thinned instead. Arcs can't be done this way (a short lit piece of a larger circle is an arc, not a dot); they stay thinned.

`@strokes` is the test page: the same three rows of text and five horizontal strokes (0.4 down to 0.02) in three columns, OFF (no thinning), THIN 4 (as text is drawn now) and WINDOW (lines windowed, arcs thinned), each column's orbits per pass at its foot. Left/right choose the window's steps (1 to 16; 16 is the whole sweep, one way), up/down WINDOW's brightness: its beam time per length ×1, 1.25, 1.5, 2, 2.5 or 3 (more orbits, the heading shows the factor). The list is padded to 312 orbits, as found best; it isn't limited, so THIN's flicker shows. Start, `@strokes` again or another scene leaves it. On the HM 412 (2026-12-20) a window of 5 looked best, with the list padded to 312 orbits.

**For text:** `make build WINDOW=5` (or `make flash WINDOW=5`; 1 to 16, the window's steps; kept in the build folder, `WINDOW=0`, the default, goes back) sets `text_window` on every list ([main.c](src/system/main.c) `list_begin`), so `scope_text` and the other glyph functions window the lines they draw, and the Bluetooth rune's; the arcs stay thinned. In the scenes, not in the menu (too dim with so many strokes, see above) and not on the setup pages (the test pattern, `@cal`, `@letters`, `@strokes`). The games' own lines stay as they are: windowing them all changed GIANA SISTERS' look (tried 2026-12-20), while small text reads much better windowed. Off by default.

**Brighter windowed text:** `make build WINDOW_BRIGHT=1.5` (kept in the build folder like `WINDOW`, 1 the default) gives windowed text that much more beam time per length (`text_bright`): more orbits, so a little more list time. Judge the factor on `@strokes` with up/down first.

![@strokes](docs/strokes.png)

## Tilted ellipses

Every orbit's pin bytes carry the cosine square wave, so it can run d of the 64 steps further ahead than the quarter orbit: Y then gets sin(t + 90° + d · 5.6°) and an ellipse comes out tilted ([stream.c](src/output/stream.c) `cos_steps`; `scope_ellipse_tilted` in [common/scope](../common/scope/README.md)). The orbit asks for its phase in sixteenths of a step (1/1024 orbit); `dither` gives each orbit a whole step and carries the remainder on to the next (first-order sigma-delta), so the steps average the phase and the filter, about six orbits long, follows the average. Whole steps alone made the turning atom's orbits jump about 4 times a second. Lines use only the sine and don't see it. The cosine filter (Q 20) takes about 200 µs to follow a new phase, so the display list waits before a shape on a new phase: lines in between count, dark orbits make up the rest.

`@tilt` shows the atom: three orbits 60° apart, each on its own phase, the nucleus and electrons upright. Right: WAIT on (the default), left: WAIT off, the phase changes with the orbit itself, so each orbit should start skewed and settle while it's drawn (an orbit is about 9 passes). Up/down: the atom turns or stands still. The console shows the orbits per pass and how many are dark (WAIT on: about 110 of 150). To look for: with WAIT on, clean ellipses with no smear; with WAIT off, how bad it is, and whether WAIT's tolerance (`SCOPE_PHASE_TOL`) could be looser. Seen on the HM 412 (2026-12-20): as in the simulator, WAIT off too.

## Spirals

A spiral's orbit (`scope_spiral`, flagged in px's bit 12) loads the DACs four times instead of once: LDAC low at the orbit's four zero crossings, `blank_phase` + 16 k steps (+ `quarter_shift`), each load changing only the axis that crosses zero there, X at the top and bottom, Y at the right and left ([stream.c](src/output/stream.c) `stream_spiral_ldac`, `spiral_spi`). Its four SPI words each wait for a load: the next load's size, a quarter of the way on to the next orbit's, and after the last the next orbit's first. The position DAC isn't touched (a spiral keeps its centre), so one word a load is plenty (2 µs of 8). The first orbit is dark up to its first load (the shape before is still on the DACs); the dark orbit after the last is the size the spiral runs to, and gets no word of its own (it would come too close to its load at step 0).

`@spiral` shows a turning spiral of 10 turns. If a load comes before or after its axis crosses zero, the beam jumps there: small steps in each turn at the top, right, bottom and left. Left/right move the four loads earlier or later in 0.5 µs steps (from −16 to +16; the console shows the steps), up/down the turns (2 to 30). The shift isn't stored: on the HM 412 (2026-12-20) 0 was best, the loads right at `blank_phase` + 16 k, so the DACs follow LDAC quickly enough to need no lead. A tube may want another.

## Menu

Menu or Select on the pad (or `m`) opens it over the picture; the game waits behind it. Up and down choose a line (held: repeats after 400 ms every 120 ms), left and right change a value, A picks a line (on a value it steps forward, so one button does it all), B or Menu/Select close it. The pad's screen shows the menu too ([below](#gamepad)). SETTINGS, the last line, opens a second page; there B goes back to the first, Menu/Select close the menu. It opens on the first page, or on the [scene's own](#a-scenes-own-menu), and closes by itself after 30 s without a key. The time isn't set by hand: NTP sets it (or `@18:30` or `@2026-12-24 18:30` on the console, if there is no Wi-Fi).

| Line | |
| --- | --- |
| DIGITAL CLOCK, ANALOG CLOCK | show it |
| CRAZY CLOCK | an analog clock that visitors from the games mess with ([../common/crazy](../common/crazy/README.md)), each a Lua script: ten built in, more [from the server](#files-from-a-server). Fire: the next visitor at once; left, right: the one before or after. Behind the menu it waits |
| WEATHER | the weather now and the next three days ([below](#weather)) |
| CORE GUARD, BEAM RUNNER, RING DIVER | play it, at once (Start on the pad shows it in attract mode) |
| KIWI DES SCHICKSALS | a kiwi; fire (A, B or up) asks it: the seeds spin, then a random answer of kiwidesschicksals.de (compiled in) stands for 30 s |
| C64 | left/right choose the game, GIANA SISTERS, BUBBLE BOBBLE, FROGGER, BOULDER DASH or THRUST, A starts it |
| GAME BOY | left/right choose the cartridge, A starts it ([below](#game-boy)) |
| GAMES | the programs of their own: left/right choose, for example MARIO KART, F-ZERO, MARIO WORLD, WOLFENSTEIN, JACK IN THE DARK or DOOM, A starts it. The one in the flash is always there and shown first; the others only while the server has them and answers ([by name](../boot/README.md#by-name): a new one needs nothing here). NO SERVER or NOT LOADED: there is none at all |
| SID TUNES | the tunes, see below |
| SNES TUNES | the SNES' songs, [below](#snes-tunes) |
| MOD TUNES | the Amiga's modules, [below](#mod-tunes) |
| TRAILER | ORBY SURROUND 1.0, a cinema's sound trailer for one SID and one loudspeaker, 44 s ([../common/scope/trailer.c](../common/scope/trailer.c)): the splash ORBY ATMOS 2Z, film leader, one orbit, three voices, a swarm, a huge chord, and Giana. Fire plays it from the start. 12 s after its end the scene before it comes back. It runs on behind the menu, and the quarter chimes wait for the next quarter. Not while VICE has the SID |
| SETTINGS | the second page: |

| SETTINGS | |
| --- | --- |
| BRIGHTNESS | the tube's brightness, 1 (just visible) to 10, with a tube board that has it over I2C (the DG7-74A's: the controller's J3 to its J7). NO I2C: none answers, and nothing is sent; the clock looks at its start, whenever the menu opens, and at OK on this line. Seen at once. It is kept in the DAC on the tube board, in its EEPROM when the menu closes, so it also holds in Doom, Mario Kart and the others, and after a power-off. The trimmer RV1 there stays the maximum. The steps are even in the grid's voltage, not yet in what the eye sees ([#8](https://github.com/BerndDA/arcade-scope-clock/issues/8)). Not with `make sidkick`, which needs the pins |
| SID CHIP | 6581 (the start) or 8580: the chip on the SID board. Sounds that use the filter (KIWI DES SCHICKSALS' squish) set its cutoff for that chip's curve, so they sound alike on both, and `@digi` and the radio take its level table. With a SIDKick (`SID=SIDKICK` or `make sidkick`) the SIDKick emulates that chip, and there is a third value, AUTO: each tune in SID TUNES plays on the chip its header asks for (an 8580, or else a 6581), everything else on a 6581 ([below](#without-the-sid-board-a-sidkick-pico)). A change is heard at once, also in a tune that plays on behind the menu; GIANA SISTERS and BUBBLE BOBBLE take it when the menu closes. The viewer's chip menu follows. Saved with the settings |
| SOUND | ON (the start) or OFF: OFF is silence, on the line out, too: no register reaches the SID any more, and the amplifier is off. What plays goes on unheard, and ON brings it back, with a SIDKick after half a second, as it is started anew. So a SIDKick can be flashed in the socket meanwhile. The viewer's page still sounds. Doom, Mario Kart, F-Zero and Mario World on the clock follow it. Saved with the settings |
| SPEAKER | ON (the start) or OFF: OFF shuts the SID board's amplifier down (AMP_EN, bit 14 of its 595s), for headphones or an amplifier on the line out, which plays on. Heard at once. With the [I/O board](../../hardware/io-board/README.md) its PT2259 sets the speaker's volume; SPEAKER stays the off switch. Nothing with `make sidkick` (no amplifier). Saved with the settings |
| TEST PATTERN | show it |
| CALIBRATE | the circle generator's calibration picture, as `@cal` ([below](#calibrating-the-circle-generator)); the pad's d-pad chooses and changes the values, Start leaves |
| DRIFT | burn-in drift |
| SCREEN | TUBE (the start): the picture is cut round at the tube's edge (`SCOPE_TUBE_R`, 1.3) and sized to the tube (the gain: 1 for the DG7-32; X 0.679, Y 0.697 for the DG7-74A, the default (`TUBE=DG7-32` for the other), [../common/scope](../common/scope/README.md)), and BEAM RUNNER shows as much of its level as fits in the circle; SCOPE: for the oscilloscope at 0.5 V/cm, sized to its 10 × 8 cm (`SCOPE_FIT_GAIN`, 0.77) and cut at its edges; there the test pattern marks the corners of the scope's screen ([12-scope-screen-corners.svg](../../docs/hm412/12-scope-screen-corners.svg)) |
| SCREEN EDGE | OFF (the start) or ON, for testing: the screen's edge drawn faintly in every scene, to see whether a picture stays inside. With SCREEN TUBE the tube's round edge (just inside 1.3, 67.7 mm on the DG7-74A), with SCOPE the 10 × 8 cm at 0.5 V/cm. It stays put while the picture drifts, so don't leave it on: it can burn in. Also in GAME BOY's, THRUST's and VIDEO's filled pictures (there drawn after each sweep), in Doom and in Mario Kart; not on the test pattern and the setup pages |
| WI-FI | the state, read only (a network is stored over serial: `@wifi`) |
| USB STICK | UPDATE: what is new on the server to [the stick](#from-a-usb-stick) on the SIDKick |

The shown scene (not the test pattern, VIDEO, TRAILER or GAME BOY), the web radio's station and what a scene's own menu sets are kept on the [server](#files-from-a-server). The drift, the screen and its edge, the SID chip, the speaker and the circle generator's calibration (`@cal`) are stored in the settings (version 10; older ones are read and kept): when the menu closes, or 5 s after the last Start or key, so stepping through the scenes doesn't write the flash each time (every write darkens the beam for about 50 ms). After a restart the clock shows the same scene again, once the server has said which. The encoder will drive the same menu: turning for up and down, pressing for OK.

![The menu](docs/menu.png) ![SETTINGS](docs/menu-settings.png)

### With the encoder

The rotary encoder on the controller's J2 works the menu, without the pad, and the volume. The games never get it, and Kart, Doom and the other programs of their own don't read it.

| | Menu closed | Menu open | While a value is changed |
| --- | --- | --- | --- |
| Turn | the volume, in every scene: a bar at the bottom shows it for 1.5 s (not over VIDEO, GAME BOY and THRUST, which draw themselves) | the line above or below | the value |
| Push | opens the menu, in every scene | picks the line; on one with values: turning changes the value from now on, arrows stand around it | C64, VECTREX, GAME BOY, GAMES: starts the one shown; a setting: keeps it |
| Hold (0.6 s) | opens it, too | as `m`: from a scene's own page to the clock's menu, from SETTINGS back, else it closes | ends changing it, without starting anything |

A value changes at once while turning, as with the pad; there is no going back to the one before. The bottom line says what push and hold do.

The volume needs a SIDKick ([how](#commands-usb-serial-115200), `@volume`). It is [kept on the gamepad and the server](#files-from-a-server), so after a start the clock is at its loudest until it has read it there, some seconds.

**Wiring** (a breakout as the KY-040, [J2's picture](../../hardware/controller/controller-J2.png)): CLK to pin 1 (GP10), DT to pin 2 (GP11), SW to pin 3 (GP12), GND to pin 4, and + to 3.3 V, J3's pin 2 ([picture](../../hardware/controller/controller-J3.png)), never to 5 V. If it turns the wrong way, swap CLK and DT. One click is expected to be a whole cycle of both contacts, as on the KY-040 and most EC11; on one that rests in the middle of a cycle, only every second click would count ([encoder.c](src/system/encoder.c)). Without an encoder the inputs are pulled up and nothing happens.

### A scene's own menu

What concerns only one scene isn't in SETTINGS but in a menu of the scene's own. Where there is one, Menu/Select (or `m`) opens it first, the second press leads on to the clock's menu, and the third closes; B closes it at once. In all other scenes the first press opens the clock's menu. Below its lines stands a short help. These have one:

| Scene | Its menu |
| --- | --- |
| DIGITAL CLOCK, ANALOG CLOCK, CRAZY CLOCK | FACE: DIGITAL, ANALOG or CRAZY; 12 HOURS: the digital face; CHIMES: OFF silences the quarter hours' chimes and the hour's strokes, in the games, too; SOUNDS: the crazy face's effects, OFF at first |
| SNES TUNES | ORDER: RANDOM or IN ORDER |
| WEB RADIO, MOD TUNES | SIDKICK LED: OFF keeps the SIDKick's LED dark while its DAC plays, where it flashes white with the sound. Each has its own value; for VIDEO's sound and VECTREX's samples the LED stays on ([how](#a-sidkick-pico-in-the-sid-boards-socket)) |
| GAME BOY | SIDKICK LED: OFF keeps it dark in this scene, while the SIDKick is the SID: its three voices light it red, green and blue, together white. Only the pad's MENU opens it, Select is the game's |
| SID TUNES | TUNES: ALL (all of HVSC's lists, if they are there) or CLASSICS (only `server/tunes/`) |
| The calibration (`@cal`) | What to look for with each value, and RESET, as `@cal reset`: it asks once more first |
| The other setup pictures (letters, strokes, tilted ellipses, spirals) | Only help: what the picture shows and what the arrows do |

![SNES TUNES' menu](docs/menu-own.png) ![The clock's own menu](docs/menu-clock.png)

The scenes' values are kept on the [gamepad and the server](#files-from-a-server) with the scene and the station, not in the flash. For another scene: a `struct menu_app` ([menu.h](src/scenes/menu.h)) with its lines and its help, in its `struct mode` (the setup pictures' are in [help.c](src/scenes/help.c), chosen in `own_menu()` in main.c), and its values in [notes.c](src/system/notes.c).

## Burn-in drift

The whole picture wanders slowly, so the tube doesn't burn the digits in: by up to 3 % of the half width (about 1 mm on the DG7-32) in X and Y, as in the simulator, `0.03 sin(t / 97 s)` and `0.03 sin(t / 131 s + 1)` (periods of about 10 and 14 minutes). The display list adds it to every centre. The test pattern stays still, as it is for setting up.

## Games

The three games from [../common/scope](../common/scope/README.md) run as scenes: each starts in attract mode (it plays itself) until fire. The main loop updates the game at a steady 50 Hz (dt 0.02 s) and draws it; their lists are small (13 to 142 orbits per frame, 625 fit in 20 ms). The sound effects they queue are dropped until the SID board is there.

## Files from a server

Tunes, comics, songs and games come from the [gamepad's SD card](#from-the-gamepad) or a server in the home network, fetched into RAM when they are chosen. The flash holds only the program and the settings. Without a server the clock has its faces, its own games, the radio, VIDEO and the trailer.

On the clock's console, once: `@server my-mac.fritz.box` (a name the router knows, or the address; stored). The server has to run when something is chosen; a game that has started doesn't need it any more. Without it, or without Wi-Fi, the scenes say so and try again every 5 s; Start on the pad skips the games that aren't there.

```sh
make serve                          # everything in the folders below, from this Mac; Ctrl+C stops
make serve FILES="a.sid folder"     # others
make serve PLACE=Berlin             # WEATHER's place, only once: it is kept
python3 tools/serve.py --write --out DIR   # only the folder, for any web server (a NAS)
```

| What | From (`server/` in the repo's root, never in git) |
| --- | --- |
| SID TUNES | `server/tunes/`, all folders in it; HVSC straight from its folder (`make hvsc`, [below](#sid-tunes)) |
| COMICS | `server/comics.bin` (`make comics`) |
| SNES TUNES | `server/spc/`, the songs [tools/snes_songs.txt](tools/snes_songs.txt) names |
| MOD TUNES | `server/mod/`, all folders in it: `*.mod` or the Amiga's `mod.*`, and `*.xm`, which it packs; up to 162 KB each |
| The C64's games | `server/c64/giana.c64`, `bubble.c64`, `frogger.c64`, `boulder.c64`, `thrust.c64` (`make giana` ...) |
| VECTREX | `server/vectrex/bios.bin` and `server/vectrex/carts/*` |
| GAME BOY | `server/gameboy/*.gb`, up to 128 KB each |
| CRAZY CLOCK's further visitors | [../common/crazy/more](../common/crazy/more), and `server/acts/*.lua` ([how to write one](../common/crazy/README.md#a-new-act)) |
| WEATHER | Open-Meteo, for the place in `server/weather.txt` ([below](#weather)) |
| WEB RADIO's stations | [tools/radio.m3u](tools/radio.m3u) in the repo ([below](#web-radio-radio)) |
| GAMES: those that aren't in the flash, and the clock after Doom | every `server/firmware/*.bin`: as last flashed, or by `make image` in the game's folder |

What is new in them the server finds at its next start, and the clock when its menu opens (unless it has the games' list from [the USB stick](#from-a-usb-stick)).

- **What goes out** is only `server/www`, which `make serve` writes anew from the folders above. The clock's notes, Mario Kart's best times, F-Zero's records and Mario World's saves are in its `state/`: the one thing there that can't be made again. In it for each kind an index, `tunes.txt`: `SCOPE1 <files>`, then a line for each file with its bytes, crc32 and name (`SCOPE1 <files> <lists>` in `tunes.txt`: there are further lists, HVSC's; `make serve` leaves those as they are). The file is at `tunes/<crc32>`, so a changed file has another address. A comic is a pack of its own; a SNES song's name is `GAME/TITLE`, a game's songs one after the other.
- **The games** have one list, `games.txt` (`c64/GIANA`, `vectrex/MINE STORM`, which is the BIOS, `gameboy/TETRIS`): the clock keeps it, up to 64 names, so the menu can show the cartridges ([roms.c](src/system/roms.c)). The chosen one's file goes behind the mode's own part of the [shared RAM](#the-modes-shared-ram) and stays there while it plays, so a new game starts at once. The programs beside the clock are in this list, too: `firmware/JACK`, the SHA-256 for the [boot loader](../boot/README.md), and the title for the menu.
- **The scene, the radio's station, the volume and the values of the [scenes' own menus](#a-scenes-own-menu)** are kept there, too, not in the flash ([notes.c](src/system/notes.c)), on the gamepad's card and on the server, and on [the USB stick](#from-a-usb-stick): 3 s after a change the clock sends them to the first two (`PUT /state/clock`), and one that isn't there or is busy gets them when it can be reached. Their first line is a number, the time of the change; after a start the clock asks both and takes the notes with the higher one, so an old copy on the pad can't bring back what was changed while the pad was away. What was chosen before they came stays, the rest is taken from them; and as long as it couldn't read them it stores nothing, so nothing is lost there. Until then, without a server, or if they are lost: the digital clock. The server takes up to 32 such notes of 4 KB; a server without PUT does as well.
- **What the games keep** is there, too ([../boot](../boot/README.md#what-a-game-keeps)): Mario Kart's best times, F-Zero's records, Mario World's saves (`state/kart`, `state/fzero`, `state/mworld`, each cartridge's 2 KB as they are; [times.c](src/system/times.c)). The clock fetches it for the game in the flash after its start, for another when it is chosen (LOADING, at most 15 s), and hands it over; what comes back it sends on, again every 5 s and later 30 s until the server has it. Is the server off since the clock's start, the game begins without them, and what was driven then is stored only if the server has none.
- **On the clock:** `@fetch http://192.168.178.141:8766/tunes.txt` on the console fetches any file into the modes' shared RAM and prints the time and the crc32, to test. The scene waits meanwhile and starts again after. The server has to say the length; after 5 s without an answer it gives up.
- **Measured** (2026-12-24, a tune of 56 KB from the Mac, 20 times): 0.1 to 0.9 s, half of them under 0.25 s, all without an error. In SID TUNES the next tune started 3 to 31 ms after the press, 24 times. The games from RAM, a frame on average: GIANA SISTERS 11 ms, BUBBLE BOBBLE 4, FROGGER 7, BOULDER DASH 7, THRUST 13, VECTREX 17, of 20, and Super Mario Land as strokes 1.7 and 4.7 for the drawing, of 16.7; no SID write dropped. 45 changes between all scenes at random, many in the middle of a fetch, without a restart.
- **No login:** whoever is in the home network can read what is served, and store notes.

### From a USB stick

SID TUNES, SNES TUNES, MOD TUNES, COMICS, CRAZY CLOCK's visitors and the games ask the USB stick on the SIDKick first ([../sidkick](../sidkick/README.md#a-usb-stick); [stick.c](src/sound/stick.c)): there the SIDKick runs the firmware that can read it. Its folder `scope-clock` holds what the server serves, lists and files under the same names. What it hasn't got comes from the gamepad or the server; without a stick, or if it fails, it isn't asked for a minute. The stick needs no Wi-Fi.

**The games** come from it, too ([roms.c](src/system/roms.c)), first of all places:

- **Their list** and the radio's stations are read right after the start, before the Wi-Fi is there. From then on the stick's list counts, not the server's: a game that only the server has isn't in the menu then. A changed stick is noticed after a restart of the clock. Without a stick, or without a list on it, the server's or the gamepad's list is taken; also if the stick couldn't be asked for 20 s because somebody plays.
- **A game's file** (the C64's games, VECTREX, GAME BOY) is fetched when its scene starts, about 4 s, nearly all of it the SIDKick's change to the SNES' sound chip and back; from the server it was 0.1 to 0.9 s. The stick's ring of 34 KB lies beside the file's place in the [shared RAM](#the-modes-shared-ram), for the largest in the scene's own variables, which get their initial values again afterwards ([spare.h](src/system/spare.h)).
- **The programs** (Jack in the Dark, Doom, ...) the boot loader reads from the stick itself: the clock only needs the list, and doesn't load them into the flash as it does with the server's.
- **SID TUNES, MOD TUNES and COMICS** ([remote.c](src/system/remote.c), `remote_sessions`): every time the stick is read costs 4 s without the SID, so as many files are fetched at once as fit, in the direction somebody steps: all 31 comics, or about ten tunes (67 KB), HVSC's lists, too (2027-01-02: 12 and 13 tunes, the first played 5 to 6 s after the scene was chosen). A tune starts when the SIDKick is a SID again. CRAZY CLOCK reads its list and visitors once, when it starts (3.9 s), while the built-in ones play. MOD TUNES only takes the list: [the SIDKick plays the songs itself](#mod-tunes), and with a firmware that can't, it gets the files this way, too. If the stick hasn't got their list but the server has, all files come from there, ahead of time and without pauses. Changing to one that is here takes no time; for another the song stops, and LOADING is shown. The stick's ring lies behind the files. Beside the largest songs (162 KB) only 5.7 KB are left: then it has 2 KB instead of 16, and the wire 500,000 baud instead of 3,000,000 ([stick.c](src/sound/stick.c), `stick_memory`).
- **Tried** (2027-01-02) with neither gamepad nor server: the 31 comics after 5.4 s; the games' list 3.2 s after the clock's USB was there; GIANA SISTERS, BOULDER DASH, THRUST, two cartridges and Super Mario Land after 3.7 to 4.1 s, FROGGER after 5.6 s, chosen right after other scenes; scenes changed in the middle of loading; Jack in the Dark running 18 s after it was chosen, and back; Doom; for SNES TUNES the list and three songs.


**New files without moving it** ([fill.c](src/system/fill.c), [#31](https://github.com/BerndDA/arcade-scope-clock/issues/31)): with `make serve` running, USB STICK in the menu's SETTINGS, or `@fill`, brings what is new on the server to the stick, and takes away what its lists don't name any more. The server says in `lists.txt` what each list is, so only those that changed are looked at. A file comes over the Wi-Fi into a ring and goes on over the SID's bus, 2.5 KB at a time; the SIDKick gives it its name when all of it is there and its checksum is right. The files first, then their list: if it breaks off (another scene ends it), no list names a missing file, and the next time goes on from there. What the clock keeps in `state/` isn't touched. No SID meanwhile, and the SIDKick needs the firmware for it (`make update` in [../sidkick](../sidkick/README.md)). Don't switch off while it copies: the stick's file system could be damaged. Tried (2027-01-02): a program of 1,136 KB in 14 s, 82 KB/s, its checksum on the stick right; nothing new: over after 3.4 s; the first time after `make stick` of an older version, without `lists.txt`, 11 s more to look at all 135 lists. For HVSC's 60,000 files the Mac is much quicker:

```sh
make stick STICK=/Volumes/NAME               # the stick in the Mac (FAT32, MBR): all that make serve serves, only what is new
make stick STICK=/Volumes/NAME ONLY=games    # only that list: the programs and the games' files
```

The [boot loader](../boot/README.md#from-the-usb-stick) asks the stick first, too: for Doom, and for the clock after it. So fill it again after `make flash`.

**What the clock and the games keep** is there, too, in `scope-clock/state` ([keep.c](src/system/keep.c)): the notes (`clock`) and each game's 2 KB (`kart`, ...), beside the server's and the gamepad's; the newest counts.

- **Silence:** for the stick the SIDKick has to be the SNES' sound chip, 3 to 4 s without the SID. So, but for a game's file, it is done on the digital or the analog clock's face only, while nothing sounds and the menu is closed: right after the start, 20 s after the last change of the scene, the volume or a menu's value, and when a game comes back. A game that is chosen waits for its saves (LOADING), if they aren't here yet; the scene goes to the clock for it. Whoever opens the menu or chooses a scene meanwhile ends it at once; the rest follows later.
- **The scene without a server:** it gets to the stick only from a clock's face. If the clock is switched off in COMICS, and neither server nor gamepad has it, it comes back with the clock.
- **Power cuts:** a file has two slots of 2560 bytes, written in turn, with a counter and a checksum, and its size never changes. So a cut can only hit the older copy, and the stick's file table isn't touched after the file was made once. The test cuts the power 7,000 times, at any sector.
- **No stick:** found out at the start and when a game is chosen, about 3 s of silence; not asked again in between.
- **Tried** (2027-01-02): Mario Kart's times and the notes stored and read again after a restart of the clock.

### From the gamepad

The ODROID-GO's SD card can hold all of it, so nothing has to run on the Mac. If a pad with a card is connected, the clock asks it first ([files.c](src/system/files.c)); what it hasn't got, or if it fails, comes from the server. Both work side by side.

```sh
make pad       # the card filled with what make serve serves: only what is new. The clock on USB, the pad connected
make pad PAD=192.168.178.142    # without the clock on USB: the pad's address
make pad CARD=/Volumes/NAME     # the card in the Mac's reader: for HVSC's 60,000 files
```

- **After `make flash` or `make image`: `make pad`,** if programs are on the card. The clock takes the pad's list as it is, and after Doom it gets the clock that is on the card, also an older one.
- **How:** the clock asks over Bluetooth and lends the pad its Wi-Fi login; the pad joins the home network (about 3 s), says its address and serves `/scope-clock` on the card as `serve.py` does. After 2 minutes without a request its Wi-Fi goes off and the login is forgotten; it is never stored there. The clock asks again when the last use is a minute ago.
- **The key:** Bluetooth's pairing doesn't say who the pad is, so login and address go encrypted and signed ([../common/pad/padlink.h](../common/pad/padlink.h)). The key is made at the first build, `build/pad/pad_key.h`, never in the repo: the clock, Doom and the pad have to be built on the same Mac, or with a copy of it. What `make pad` stores is signed, too. Reading is open to the home network, as with the server.
- **What the games keep** (`state/kart`, `state/fzero`, ...) go to both places, with a number behind the 2 KB for how new they are; the newest wins, and what one place missed it gets when it is back ([times.c](src/system/times.c)). The one written over stays beside it as `<name>-old`. The scene and the station go only to the place the clock uses at the time.
- **When the pad fails** (no card, no Wi-Fi, no answer for 5 to 9 s), the server is used for a minute, then the pad is asked again. `make pad` says what it was ("no SD card", ...) and when it can be tried again.
- **Measured** (2026-12-27, the pad at -73 dBm): 250 to 280 KB/s for a large file. F-Zero into the flash 13 to 14 s (8 to 9 from the Mac), Doom 29 to 32 s, back 27 s, all without a server. The buttons' reports, 20 a second for 14 s, came as evenly during a transfer as without one, none lost. The pad reset in the middle of loading Mario World: the boot loader took it from the server, and it ran 31 s after the choice.

## The modes' shared RAM

The code runs from the flash and takes no RAM, but every scene's variables did, all the time: 99.65 % of the 512 KB were in use. Only one of the big ones runs at a time, so their variables lie at the same addresses. RAM in use is 93.4 % now: each mode has 179 KB with its file from the server (GIANA SISTERS needs them), and 34 KB are free.

- **A mode** ([mode.h](src/system/mode.h)) is a scene behind a small interface: there, enter, leave, update, draw, its SID writes, its statistics. The main loop knows only the table in [mode.c](src/system/mode.c). Modes are all games (the clock's own in [games.c](src/scenes/games.c), the C64's, VECTREX, GAME BOY), COMICS, VIDEO, SNES TUNES, MOD TUNES and CRAZY CLOCK. SID TUNES, the radio (its stream and the MP3 decoder) and VICE's writes aren't modes, but have their part of the RAM, too.
- **The linker** ([link/modes.incl](link/modes.incl)) puts the variables of whole source files into parts of the shared RAM, so the files themselves (one is VICE's) need no change. Single variables get there with `MODE_VAR(part)`. VECTREX's 10 KB of code that has to run from RAM are in its part, too, and come from the flash when it is entered.
- **Where they lie:** all parts start at the same address, except what runs together. The C64 emulator with its 64 KB is at the bottom, its games above it. The sprite tracer is above the emulator, too, and GAME BOY's machine below it, because Super Mario Land uses the tracer. `mode_ram_rest()` gives what is left behind a mode's parts: VIDEO's frames, and a game's file from the server. A Game Boy's ROM lies at the very end, so a large one can take what the machine doesn't need of its 64 KB.
- **On entry** a mode's parts get their initial values: the initialised variables from the flash, the rest 0. So a mode starts as after a restart, and nothing in there outlasts it. What should (BOULDER DASH's zoom) belongs into the scene's own file in `src/scenes/`, which isn't shared.
- **Nothing runs beside a mode:** it stops `@radio`, `@digi` and `@sidtest` when it is entered, and the console refuses them while it runs. VICE sends the scene away first, and it comes back after it. The radio plays on beside the clock faces (not the crazy one, a mode because of Lua's 60 KB) and the test pictures.
- **The display lists' 96 KB** aren't in there: core 1 needs them all the time. VIDEO and GAME BOY's screen as a picture still get them from [beam.c](src/output/beam.c) while they play, because nobody draws a list then.
- **`make build`** prints the parts' sizes. The biggest is GIANA SISTERS, 179 KB with the emulator and the game's file (65 KB); SID TUNES has 151 KB with its files from the server (`remote`, 82 KB, COMICS' too), SNES TUNES 116 KB (42 of them code), MOD TUNES 167 KB (162 of them for the files), the radio 106 KB, VECTREX 51 KB and a cartridge, GAME BOY 65 KB and its ROM. The core's 292 KB are above all the display lists (96), lwIP's buffers, USB, the viewer and the beam's blocks.

**A new mode:** its two sections in `link/modes.incl` (always with an address, and its name in `__modes_end`), its part and its row in `mode.h` and `mode.c`. Nothing outside the mode may use its files: they hold another mode's data then. The link fails if the shared RAM and the ordinary variables overlap.

**Measured** (2026-12-23, old and new firmware one after the other, 7 to 8 s each): the frames of the C64's games, Super Mario Land and VECTREX take the same time within 2 %. VIDEO has its ten frames of a picture as before, and nine of shapes instead of six. Changes between all scenes at random, 55 in 30 s, an upload during a game, and a session with VICE's protocol: no restart, no late block, no SID write dropped. The first try had late blocks at the switch to GAME BOY's picture: without a frame yet, `vfill()` called `memcpy`, which is in the flash, while core 0 copied the ROM out of it. Now that path is in RAM, and the slowest refill there takes 237 µs of the 500 instead of 382 (before the change) to 462.

## GIANA SISTERS

The C64 game itself, without VICE or the Mac: the shared C64 emulator ([../common/c64](../common/c64/README.md), `C64_GAME`) runs the original program, [scopegame.c](../../vice/vice/src/video/scopegame.c) from the VICE submodule turns its screen into lines and circles ([how it is drawn](../../simulator/tools/orbit-game/README.md)), and its sound goes to the SID board. The simulator has it too, with the same code ([../common/giana](../common/giana/README.md)).

**The game:** it isn't in the repo. With your own disk image:

```
make giana D64="GIANA SISTERS.D64"   # D64= only the first time
```

Our own emulator loads the game on the Mac, without VICE, and runs it to its title (and on to stage 1, to see that it plays) in a fraction of a second ([how](../common/giana/README.md#from-the-disk-to-the-title)); the state of that C64 (registers and 64 KB of RAM, `server/c64/giana.c64`) is what the clock gets [from the server](#files-from-a-server). Without it the scene says "NOT ON THE SERVER", and Start on the pad skips it.

**To play:** chosen in the menu (C64) it shows the title, THE GREAT GIANA SISTERS rolling by, with its music; A starts the game, B one for two players. Left and right run, A or up jumps, B fires. The menu pauses it. Left alone it plays itself, silently, after a minute without a button, or at the title when its song has played twice (2:26): the title once, a minute of the game, the title again; A or B then goes straight to stage 1. When the clock comes to it by itself, it starts that way. (Game data from before the title was drawn starts at stage 1: run `make giana D64=...` again.) A high score gets the name CLOCK, as there is no keyboard; high scores last until the game starts anew. The status line isn't drawn; the stage stands below GET READY, the score comes at GAME OVER.

**Two players:** Giana and her sister Maria take turns, a life each, each with her own stage and score; you pass the pad on. Her name stands above GET READY and GAME OVER. When the first of them has lost her last life her GAME OVER comes, and after a button the other plays on. In the C64's game only the colours tell them apart, which the beam doesn't have: here Maria has pigtails instead of the bow, and after the first item a mohawk instead of the wild spikes.

**How:** the main loop runs one C64 frame (19,656 cycles) per pass ([src/scenes/giana.c](src/scenes/giana.c), [../common/giana/giana_game.c](../common/giana/giana_game.c)). Each row of characters and each sprite is taken at the raster line where the VIC-II reads it. SID writes go out 25 ms later at their own times, as in SID TUNES. `s` on the console shows the time a frame takes.

**Measured** (2026-12-16, with Wi-Fi and the pad on): a frame takes 8 to 9 ms of the 20, 6 of them the C64. In one minute 14 of 3,000 frames took longer than 17 ms, at most 25: an enemy sprite seen for the first time is traced then, later its strokes are kept. No SID write was lost, no output block late. RAM in use: 99.0 %, the tightest part.

**Stack:** core 0 has 4 KB (0x20081000 to 0x20082000), its interrupts (BTstack, Wi-Fi) included; right below it is core 1's stack, and nothing guards the border. The picture's pixel buffers are therefore static in `scopegame.c`: on the stack they took it to 3.4 KB, a report from the pad on top ran into core 1's, and that crashed with a hard fault on core 1 (2026-12-22). Now it is 2.0 KB at most, without the interrupts.

## BUBBLE BOBBLE

Level 1 of the C64 game, the same way: the original program on the shared C64 emulator, its sound on the SID board. The picture is the clock's own ([../common/bubble](../common/bubble/README.md#the-picture)): Ember, a hand-drawn dragon, follows the player's animation; monsters and fruit are traced from the game's sprites. The simulator has it too.

```
make bubble D64=Bubble_Bobble.d64   # your own disk image; D64= only the first time
```

That writes the state of a C64 at the start of level 1 to `server/c64/bubble.c64`, for the [server](#files-from-a-server). Without it Start on the pad skips it.

**To play:** C64 in the menu, left/right to BUBBLE BOBBLE, A. Left and right run, A or up jumps, B blows a bubble (the serial console's space does both). Catch a monster in a bubble, then burst it with a touch; three make the level. Then, or after the last life, the score shows and level 1 starts again. The menu pauses it. Left alone for a minute it plays itself, silently, until A or B. `s` on the console shows the time a frame takes: on the clock 5.7 ms on average while playing with sound (SIDKick), 11.5 ms at most, of the 20 ms there are; none of 1,348 frames over 17 ms, the SID writes at most 18 µs late and none dropped, about 210 orbits a picture, 0 late blocks. With the traced sprites (2026-12-20): 3.7 ms on average, 5.8 ms at most, none of 1,249 frames over 17 ms, 0 late blocks.

## FROGGER

The C64 game of 1983 (Interceptor Software, by Andrew Challis), the same way: the original program on the shared C64 emulator, its sound on the SID board, its picture as strokes and circles ([../common/frogger](../common/frogger/README.md#the-picture)). Not in the simulator.

```
make frogger D64=../vice/d64/frogger.d64   # your own disk image; D64= only the first time
```

The game is compiled BASIC and calls the C64's own BASIC and KERNAL ROM. Those are Commodore's and not in the repo: they come from our VICE's build ([../vice](../vice/README.md), `make vice`; `ROMS=dir` for another place) and go to the clock with the game, as one file, `server/c64/frogger.c64` (83 KB), [from the server](#files-from-a-server). Without it Start on the pad skips it.

**To play:** C64 in the menu, left/right to FROGGER, A. Each press of the d-pad is a hop, holding it doesn't repeat; A and B hop up, too. Five frogs over the road and the river into the five bays make a level. From level 2 a crocodile swims among the logs, from level 3 a snake is on the median. After the last life the score shows and a new game starts, without the game's title and hall of fame (which wants a name typed). The menu pauses it. Left alone for a minute it plays itself, silently, until A or B. The serial console has no "down".

**Measured** (2026-12-23, sound on the SIDKick, over the serial console): in play a frame takes 5.8 ms on average, 8.0 ms at most, of the 20 there are; in the demo, which plans its hops ahead, 6.7 ms and 9.1 ms. None of 1,907 frames over 17 ms, the SID writes at most 16 µs late and none dropped, about 470 orbits a picture, 0 late blocks.

## BOULDER DASH

The C64 game of 1984 (First Star Software, by Peter Liepa with Chris Gray), the same way: the original program on the shared C64 emulator, its music and sound on the SID board, its caves as strokes and circles ([../common/boulder](../common/boulder/README.md#the-picture)). Not in the simulator.

```
make boulder D64=../vice/d64/Boulder_Dash.d64   # your own disk image; D64= only the first time
```

Loading the game on the Mac needs the C64's ROMs, from our VICE's build as for [FROGGER](#frogger); they stay there. The state of the C64 at the game's title goes to the clock [from the server](#files-from-a-server) (`server/c64/boulder.c64`, 67 KB). Without it Start on the pad skips it.

**To play:** C64 in the menu, left/right to BOULDER DASH, A. At the title left and right choose the cave (A, E, I, M), up and down the level, A starts. The d-pad digs and pushes; A with a direction takes the earth or diamond there without a step. Above the cave stand the diamonds he has and needs, and the time; with enough of them it says EXIT and the way out opens. Stuck behind boulders: B held for a second gives up the life. VOLUME zooms in, from 17 tiles across to 12, then 9, then out again; the zoom stays until the clock restarts. The menu pauses it. Left alone for a minute it goes back to its title, silently, and shows its own demo of cave A, until A or B; there the view stays on Rockford and changes between the three zooms every 6 s. The serial console has left, right and A only.

**Measured** (2026-12-23, sound on the SIDKick, over the serial console): in cave A a frame takes 6.5 ms on average, 7.3 ms at most, of the 20 there are; at the title 7.2 ms and 7.9 ms. No frame over 17 ms, the SID writes at most 11 µs late and none dropped, about 300 orbits a picture, 0 late blocks. RAM in use: 99.65 %.

## THRUST

The C64 game of 1986 (Firebird), as it is: the original program on the shared C64 emulator, its sound on the SID board, and its own C64 screen, not redrawn as strokes ([../common/thrust](../common/thrust/README.md)). Not in the simulator.

```
make thrust D64=../vice/d64/Thrust.D64   # your own disk image; D64= only the first time
```

Loading it on the Mac needs the C64's ROMs, as for [BOULDER DASH](#boulder-dash); they stay there. The state at the title goes to the clock [from the server](#files-from-a-server) (`server/c64/thrust.c64`, 67 KB). Without it Start on the pad skips it.

**To play:** C64 in the menu, left/right to THRUST, A. A starts a game from the title. Left and right turn the ship, A or up thrusts, B fires, down is the shield and the beam that takes fuel and the pod. For a high score the game asks for a name: B ends that. The menu pauses it. Left alone for a minute at its title, which plays by itself, it goes silent until A, B or up. The serial console turns and thrusts only.

**The picture:** 200 lines, 78 times a second, the way GAME BOY's screen is drawn, each colour by its brightness ([c64pic.c](../common/c64/c64pic.c)). It is taken line by line while the emulator runs, so what the game changes under the beam comes out right. A step of the beam is two dots long in the middle, so the steps to the right and those back fall between each other: together they show the C64's 320 dots. The frames and tables (48 KB) are in the display lists' memory, as GAME BOY's; the viewer and the pad's card don't show it. The code that makes a line runs from RAM (2 KB): in the flash it and the emulator pushed each other out of the cache, and a frame took 18 ms.

**Measured** (2026-12-23, sound on the SIDKick, over the serial console): at the title a frame takes 14.1 ms on average, 16.6 ms at most, of the 20 there are, in play 13.6 ms and 16.0 ms; the picture is about 7 ms of it. No frame over 17 ms, a picture for each, SID writes at most 30 µs late in play and none dropped, 0 late blocks. Not yet looked at on the tube or the scope.

## VECTREX

A Vectrex on the clock: the shared emulator ([../common/vectrex](../common/vectrex/README.md), after Vectrex_EMU, GPL-3.0) runs the BIOS and a cartridge, its beam's lines go to the tube as they were drawn, and its sound plays on the SID: the AY's registers as the SID's ([how](../common/vectrex/README.md#the-ay-on-a-sid)), or, for a game that plays samples through the DAC, the samples as a digi, the way the radio's are.

The ROMs are your own files and aren't in the repo: `server/vectrex/bios.bin` (8 KB) and the cartridges in `server/vectrex/carts/`, [from the server](#files-from-a-server), each named by the title in its own header. Without the BIOS the scene is skipped by Start on the pad.

**To play:** VECTREX in the menu, left/right choose the cartridge (the first is the BIOS alone: Mine Storm), A starts it. The d-pad is the joystick, and SELECT, VOLUME, B and A are the buttons 1 to 4; in this scene SELECT doesn't open the menu, MENU does. On the console, left/right is the stick and space is button 4; `@vectrex` lists the cartridges and `@vectrex NAME` starts one. When the clock comes to it by itself, it plays in attract mode, silent until a button is pressed. The menu pauses it.

**How:** one Vectrex frame (30,000 cycles) per pass of the main loop. Its part of the [shared RAM](#the-modes-shared-ram) has the BIOS, the cartridge (up to 64 KB, behind the rest), the samples' ring (only for a game with samples) and the lines of two frames. Core 0 runs the 6809 and the VIA ([vectrex_scene.c](src/scenes/vectrex_scene.c)). Core 1 runs the analog side between the beam's refills (`beam_core1_job` in [beam.c](src/output/beam.c)). The lines are drawn with their brightness, and the BIOS's raster text as it is. While VECTREX runs, core 1 also sends the SID writes (`sid_bus_irq_here`, the bus's queue under a spin lock), and the emulator never runs ahead of real time: with samples, a frame waits when the sound is well ahead. `s` on the console shows the time a frame takes on each core, and the sound's writes, their lateness and, with samples, its gaps.

**Measured** (2026-12-22, Mine Storm with sound on the SID, Wi-Fi and the pad on): in attract mode 17.5 ms a frame on core 0 on average, 19 ms at most, of the 20 there are; core 1 about 13 ms. In play, with several mines, 23 ms, so there the game runs at about 85 % of its speed ([#16](https://github.com/BerndDA/arcade-scope-clock/issues/16)); the sound slows with it but doesn't break up. About 10 SID writes a second, at most 0.15 ms late. Clean Sweep (the first cartridge tried, from the original library) runs the same way: in play 19.9 ms a frame on average, 25.3 ms at most; about 70 SID writes a second (it sweeps a voice's pitch), no samples. Hyperchase: in play 20.4 ms a frame on average, 25.8 ms at most; the game itself takes longer than a 50 Hz frame for many of its own (about 40 a second, as in Vectrex_EMU), so its picture changes less often, as on a real Vectrex. Rip Off: in play 17.1 ms a frame on average, 23.9 ms at most; it sets a longer frame of its own (about 45,000 cycles, 33 a second, the same in Vectrex_EMU). About 130 to 470 lines a picture (at most 511, none dropped), no beam refill late. Only the BIOS has run on the clock so far, not yet any cartridge ([#15](https://github.com/BerndDA/arcade-scope-clock/issues/15)). The sound hasn't been checked by ear yet ([#17](https://github.com/BerndDA/arcade-scope-clock/issues/17)).

## GAME BOY

An ordinary Game Boy emulator: [Peanut-GB](../common/gameboy/README.md) runs the game, its sound plays on the SID, and its 160 × 144 screen with its four shades is drawn as lines, the way VIDEO draws a picture.

The ROMs are your own files and aren't in the repo: `server/gameboy/*.gb`, [from the server](#files-from-a-server), each named by the title in its own header. **Up to 128 KB:** more than that doesn't fit into the RAM, so `make serve` leaves larger ones out and says so.

**To play:** GAME BOY in the menu, left/right choose the cartridge, A starts it. The pad is the Game Boy's: d-pad, A, B, SELECT and START; only MENU opens the menu, and the game waits behind it. So Start doesn't lead to this scene from the others, nor out of it. On the console: the arrows, `x` or space for A, `z` for B, enter for Start, backspace for Select. **Saved games are lost** when the scene is left or the clock restarts: the cartridge's RAM isn't stored anywhere. The clock doesn't come back to this scene after a restart.

**The picture:** 144 lines, 108 sweeps a second. On the tube its corners reach the round edge; it wanders with the burn-in drift. If upright edges are double, the timing is off, as with `play.js --lines`: `@gameboy phase -2.0` and so on until they are single, then set `PHASE` in [gameboy_scene.c](src/scenes/gameboy_scene.c) to it (-1.2, VIDEO's value on the HM 412). The viewer and the pad's card don't show it, as VIDEO's.

**SUPER MARIO LAND is drawn as strokes** instead, like the clock's own games, from the game's tile map and sprites ([../common/marioland](../common/marioland/README.md)); the viewer and the card show it too. With SCREEN SCOPE its playfield fills the 10 × 8 cm. `@gameboy picture` shows its screen as the other games', `@gameboy strokes` draws it again (not stored).

**How:** while it plays, the frames and the dither tables are in the display lists' memory, and the Game Boy and its ROM in the [shared RAM](#the-modes-shared-ram); behind the menu the lists have theirs back. Drawn as strokes, a game leaves the lists alone. The main loop runs a frame when it is due, 59.7 a second; when it falls behind, the game keeps its speed and up to two pictures in a row are left out.

**The sound** is played on the SID from the Game Boy's sound registers ([gb2sid.c](../common/gameboy/gb2sid.c)): its two pulses and its wave channel have a voice each, and a drum borrows one for a moment. The writes go out 30 ms behind the emulator, each at its own time. Behind the menu the SID is quiet; the clock's chimes are off in this scene.

**Measured** (2026-12-23, Super Mario Land in play), of the 16.7 ms there are: as a picture 7 to 10 ms a frame on average, 13 ms at most, up to 5 % of the pictures left out; as strokes 4 ms for the game and 4.5 ms for the drawing on average (12 ms at most, when a level starts and its tiles are new), none left out in play. It never fell behind. `s` on the console shows the numbers.

## SID TUNES

Plays `.sid` files with the shared C64 emulator ([../common/c64](../common/c64/README.md)) on the SID board's bus and shows the clock's Sound scene with them: per voice the waveform, note and envelope, the filter, and a digi's samples. Left/right (pad or arrow keys) pick the tune, fire the next song in it. The tunes come in a random order, new each time the scene starts (left goes back to the one before); the log shows the place in that order, "tune 5/99". The picture needs no SID board: it comes from the register writes and an envelope model ([../common/sound/sid_env.c](../common/sound/sid_env.c)).

**From [the USB stick](#from-a-usb-stick)**, about ten at once, then 4 s of LOADING for the next ones, **or from the server** ([how](#files-from-a-server)): put `.sid` files in `server/tunes/` (it stays out of git: HVSC tunes belong to their composers). From the server the next one in the order is fetched while a tune plays, so it is there when you press right. The two share 72 KB, one at each end; if they don't fit together, or for the tune before, it shows "LOADING" for about a quarter of a second. Up to 1,024 tunes.

**All of HVSC, at random:** `make hvsc` (`HVSC=` its folder `C64Music`, `~/Downloads/C64Music` if not named) runs every tune of a local copy of the [High Voltage SID Collection](https://hvsc.c64.org) in the clock's emulator ([tools/hvsc.py](tools/hvsc.py), 2 minutes) and puts those that play straight into `server/www`; then `make serve` or `make pad`. Release 85: 60,228 of 61,157 tunes, 341 MB; the others are BASIC tunes (589), or stay silent or crash (340). The clock has room for one list of 1,024, so they are in 128 lists of about 470, `tunesaa.txt` ..., each a mixture of all, and the first line of `tunes.txt` says how many there are. On entry the clock takes one of all lists at random, `server/tunes/`'s own among them (or only those: TUNES in [its menu](#a-scenes-own-menu)), and plays it in a random order; after its last tune comes another list. The number on the console, "tune 5/470", is the place in the list.

**Random tunes:** `make random-tunes` ([tools/random_tunes.py](tools/random_tunes.py)) picks 20 tunes at random from the High Voltage SID Collection, downloads them from a mirror ([hafnium.prg.dtu.dk](https://hafnium.prg.dtu.dk/HVSC/C64Music/); `HVSC_MIRROR=...` for another) into `server/tunes/random/` (replacing the last ones), keeps only those the simulator's copy of the C64 emulator plays ([sid-check.js](../../simulator/tools/sid-check.js): not silent, not stuck; a warning such as "loads below $07E8" doesn't count). `make serve` has them with the ones in `tunes/` itself. `N=40` for more, `FROM=GAMES`, `DEMOS` or `ALL` instead of `MUSICIANS`. HVSC has no API: the list of every tune (`DOCUMENTS/Songlengths.md5`, 52,327 tunes, kept in `tunes/` after the first run) gives the paths. Each run brings a new set.

**Classics:** `make top-tunes` does the same with the list in [tools/top_tunes.txt](tools/top_tunes.txt), into `server/tunes/top/`: 100 well-known game tunes, by Rob Hubbard, Martin Galway, Jeroen Tel, Ben Daglish, Matt Gray, Chris Hülsbeck, Tim Follin and others, among them the most remixed (Remix64's statistics of RKO). There is no voted chart to download (HVSC's own Top 100 from 2000 isn't online, CSDb ranks releases, not single tunes), so the list is hand-picked; every path is checked against HVSC's list, and it's easy to edit. 99 play: Chris Hülsbeck's Shades stays silent in the emulator.

**How:** the emulator has the whole 64 KB of C64 RAM (no `C64_PAGED`), in the [shared RAM](#the-modes-shared-ram). The main loop runs the emulator 25 ms ahead of time, the play calls of each frame together (at most 16, so even a 16× multi-speed tune keeps up); a tune plays on behind the menu. Core 0's share, in the statistics: Rob Hubbard's Commando (a play call 50 times a second) 2 to 4 %, Martin Galway's Arkanoid (real time, with digi drums) 18 to 21 %. The ESP32 needed 7 and 38 % for them. The output stayed clean (0 late blocks, the self-check passes), and in over a minute of Arkanoid the Pico logged no drop of the pad's link (on the ESP32 it dropped after 13 to 20 s; still to confirm with buttons pressed). 
**Timing** ([src/sound/sid_bus.c](src/sound/sid_bus.c)): every write goes into a queue with its due time, the period's start plus its cycle stamp, and a hardware alarm sends each at that moment, as a C64 would space them: a digi's volume writes all through the period, not in a burst at frame time. A write takes about 4 µs: 16 bits at 10 MHz into the two 595s, the latch, then CS# low for 2 µs (a whole PHI2 cycle). The statistics show the writes, how late the latest went out, the queue's peak and dropped writes. Measured: at most 28 µs late (the interrupt's own latency), Arkanoid about 2,200 writes a second with up to 250 waiting, nothing dropped, also across tune changes. Two things hold core 0's interrupts and make writes late: a settings save (about 30 ms, after a scene or option change) and the self-check (`k`, about 90 ms). The bus works without the SID board, so the scope shows it: [CS# on J4 pin 8](../../docs/hm412/10-controller-sid-writes.svg). The picture runs the 25 ms ahead of the sound.

## SNES TUNES

Plays `.spc` files, the SNES' counterpart to `.sid`: a snapshot of the console's sound side, with the program that plays the song and its samples. The program runs on the clock's Pico; the sound comes from the SIDKick, which is the SNES' sound chip meanwhile. So it needs a SIDKick with our second firmware in its flash ([../sidkick](../sidkick/README.md)) and a build with `SID=SIDKICK`; else Start skips the scene.

![SNES TUNES](docs/snes-tunes.png)

**To play:** right the next song, left the one before, A another game. The songs come at random (ORDER in the [scene's menu](#a-scenes-own-menu): RANDOM, the start), in an order that is new each time the scene starts, each once before one comes again; the number shown is the song's in the list. With IN ORDER they come as the list has them, a game's together, A is the next game, and the scene goes on where it was left. The switch works at once, the song plays on. A song plays as long as its file says, fades out, and the next one follows (a file without a length: 2:30). It plays on behind the menu. After SOUND OFF it begins again.

**The picture** ([../common/scope/snes.c](../common/scope/snes.c)): a score that runs to the left, the last four seconds. A note's height is its pitch; at the front each of the eight voices is a ring, as large as it is loud, and as far left or right as the song puts it (also if only one side is connected: the SIDKick mixes to mono). Drums and noise, which have no pitch, are strokes below. The chip only knows how fast a sample is played, so each sample's own pitch is measured when it is first heard ([../common/snes/svoices.c](../common/snes/svoices.c)). `make snes-still SONG=file.spc AT=20` draws it on the Mac.

**From the server** ([how](#files-from-a-server)): the songs [tools/snes_songs.txt](tools/snes_songs.txt) names, in its order, each its `.spc`, straight into the sound RAM; so there is no room for the next one ahead. A song comes in 0.1 to 0.3 s and plays about 2.3 s after the press (measured 2026-12-24). `@snes N` plays song N of `http://<server>/spc.txt`. For other songs: change the list, `make serve` again. Now 273 songs of 28 games, among them the ones snesmusic.org's visitors load most.

**Songs:** your own files, in `server/spc/` in the repo's root, never in the repo.

**The switch** (`sid_bus_snes` in [sid_bus.c](src/sound/sid_bus.c)): on entry the clock starts the SIDKick anew and says the word its loader waits for; on leaving it starts it anew without, and it is the SID again. That takes 0.7 and 0.5 s; whoever comes in between waits for his turn. With the SIDKick's wire back ([../sidkick](../sidkick/README.md#the-way-back)) the first ends as soon as it says it is up, and `s` shows how it is; if it says nothing, it is started anew, up to three times. Without the wire nothing is known: if the second firmware is missing, the scene shows the song, and the SIDKick makes noises or nothing.

**How** ([snes_tunes.c](src/scenes/snes_tunes.c)): first the song's 64 KB of sound RAM go over the bus, 1.7 s ("LOADING"), then its registers, and the program starts, 25 ms ahead of the sound as in SID TUNES. The sound processor's code and memory are in the [shared RAM](#the-modes-shared-ram). The [viewer](#on-the-mac-the-viewer) on the Mac plays it, too.

**Tested on the Mac** (`make check`): the scene and `sid_bus.c` as they are, with simulated hardware and a SIDKick's model. The songs sound as they do with the chip beside the processor, at most 1,748 of the queue's 2,048 writes wait, and after 300 times in and out at random moments, also from the radio, the SIDKick is always what it should be. `s` on the console shows the time a frame takes and the bus's numbers.

**Measured** (2026-12-24, Aquatic Ambiance, DK Island Swing, Fear Factory): a frame of the song takes 2.4 ms on average, of 16.7, and up to 8 ms when a new sample's pitch is measured; no write dropped, at most 1,655 waiting, 1 to 1.5 ms late at most while a song plays. The picture has 140 to 280 orbits (625 fit in 20 ms) and is never late. The chosen scene is stored on entry, while the SIDKick starts: 5 s later, as for the other scenes, it stopped the song for up to 0.2 s.

## MOD TUNES

Plays the Amiga's `.mod` files, notes and 8-bit samples, usually four channels, and FastTracker 2's `.xm`. Who plays them ([../common/mod](../common/mod/README.md) either way):

- **The SIDKick, with [a USB stick](../sidkick/README.md#a-usb-stick):** it reads the song from the stick into its own RAM and plays it, 16 bits, mono, 32 kHz. The clock only says which song, how loud, whether it waits and whether the LED is dark, in one request that it repeats with every change (`stick_song` in [stick.c](src/sound/stick.c)), and draws what the SIDKick tells it every 20 ms ([told.h](../common/mod/told.h)). The scene stays in one session with the stick, so the SID comes back only when it is left. Any `@` command but `@volume` ends the session: the song then starts anew after some seconds.
- **The clock**, if there is no stick, the song isn't on it, or the SIDKick's firmware is older: the song comes from the stick, the gamepad or the server, and is played as the radio is: 8 bits, 44.1 kHz through the SIDKick's DAC mode, or as digis on a real SID at 32 kHz. Without a stick, and if the SIDKick has our newer firmware, [in 11 bits](#sampled-sound-digi).

**On the clock** (2027-01-02): the first song 4.3 s after the scene was chosen, another 0.12 to 0.22 s after the key, where it took over 4 s before. With 18 channels the SIDKick's core 1 is busy 14 to 28 %, the sound never late.

![MOD TUNES](docs/mod-tunes.png)

**To play:** left/right the song, A from its start. At its end a song fades out over 6 s, while it begins again, and the next one follows. It plays on behind the menu; with SOUND OFF it waits.

**The picture** ([../common/scope/tracker.c](../common/scope/tracker.c)), after the trackers of the time: an oscilloscope for each channel, and below them the pattern, moving up through the two lines in the middle. The row there plays: each channel's note, and its sample's number (up to four channels). `make mod-still MOD=file AT=20` draws it on the Mac.

**Songs:** your own files in `server/mod/` in the repo's root, never in the repo; `make serve` lists them by name, and says which it leaves out: over 162 KB, a `.mod` with 15 samples, or packed. `@mod N` plays song N of `http://<server>/mod.txt`. The next song is fetched while one plays, if both fit into the 162 KB.

**FastTracker 2's songs** (`.xm`, up to 32 channels) play from the same folder. `make serve` packs each with [tools/xm.py](tools/xm.py): it plays the song's notes through, keeps only what is heard, turns 16-bit samples into 8 bits, and packs the patterns. If a song is still too large, samples get 4 bits (ADPCM), first those that lose least by it, and only as many as it takes; `make serve` says how many. Of 13 songs from 19 to 683 KB, 8 fit into the 162 KB with 8 bits, and three more with 3, 6 and all 18 of their samples in 4: their noise is 34, 34 and 21 dB below the music (2026-12-25). Two stay too large, at 247 and 305 KB; `make serve` names what it leaves out. `make xm-same` compares a song before and after by libxmp, with 16-bit samples left as they are: the same to the sample (2026-12-25), but for one made by ModPlug, which libxmp plays by other rules than any copy. With more than 8 channels the picture shows a stroke for a note, higher for a higher one, instead of its name.

**Loudness:** two channels at their loudest fill the 8 bits. A song that gets louder is turned down at that moment, and stays so: no compressor as for the radio, which would pump.

**Tested on the Mac** (`make check`): the scene, `digi_play.c` and `remote.c` as they are, with a simulated bus, server, stick and SIDKick: what goes to the DAC is what the player makes, no gaps, 400 times in, out and on at random. `s` on the console shows what the mixing takes of core 0, and gaps in the sound.

**Measured** (2026-12-25, Axel F with 113 KB and 10:37, Stardust Memories with 150 KB): mixing takes 4 to 5 % of core 0; while a song plays no gaps, also behind the menu, no write dropped, at most 1,617 of the queue's 2,048 waiting, 72 µs late at most. The picture has 170 to 330 orbits (625 fit in 20 ms), never late. At a song's start it is silent for some 70 ms, while its length is found.

## WEATHER

![now and the next three days](docs/weather.png)

The weather now, and below it the next three days with their highest and lowest temperature. Pictograms, and text only for temperatures (°C) and weekdays ([../common/scope/weather.c](../common/scope/weather.c)). They move a little: rays turn, rain and snow fall, fog drifts. At night a moon takes the sun's place in the picture for now.

![the pictograms](docs/weather-icons.png)

Clear, partly cloudy, cloudy, fog, drizzle; rain, showers, snow, thunderstorm, and clear and partly cloudy at night.

**From the server** ([how](#files-from-a-server)): `make serve PLACE=Berlin` once, the place is kept in `server/weather.txt`; where a name isn't enough, `PLACE="52.52 13.41"`. At its start the server says which place it found. It asks [Open-Meteo](https://open-meteo.com) (no key, free for private use, CC BY 4.0) when the clock asks, at most every 10 minutes; only the place goes out. The clock asks every 15 minutes while the scene is on, always the server, as the gamepad's card would have an old one. Without an answer it tries again every 10 s and shows the last forecast for up to 3 hours, then why there is none.

The server's answer, `/weather`, is a few lines of text ([tools/weather.py](tools/weather.py)), so the clock needs neither TLS nor JSON.

## COMICS

xkcd comics on the tube ([../common/scope/comic.c](../common/scope/comic.c)): for each a title page with the number, the title and the credit the licence asks for ("by Randall Munroe, xkcd.com, CC BY-NC 2.5"), then its pages, each the whole picture (of a strip: the panel) with the next speeches in the clock's font, at most 625 orbits, so 50 Hz. A page stays 4 s and 0.06 s more for each character on it (at most 15 s), then the next; after the last comic the first again. Left/right (pad or arrow keys) go to the comic before or after, fire to the next page.

**From the server** ([how](#files-from-a-server)): the comics come one by one, in their numbers' order, the next one ahead; the scene goes on where it was, until the clock restarts. For new comics: the list below, `make comics`, and `make serve` again.

**Comics:** list them in [tools/comics.txt](tools/comics.txt), one a line, the number and options for the converter if a comic needs any, and run `make comics`. [tools/pack_comics.js](tools/pack_comics.js) converts each on this Mac with [simulator/tools/comic.js](../../simulator/tools/comic.js) (`--trace --pages --font`: autotrace's centre lines, the text apart from the picture with macOS's text recognition, see [../common/scope](../common/scope/README.md)), prints the pages and their orbits, packs them in the format comic.c describes (lines and ellipses as 16-bit coordinates, the text as strings: about 1 to 4 KB a comic) into `server/comics.bin`; the server takes it apart again. The conversions stay in `build/comics/xkcd-N/` with their preview pictures (`pages.png`); delete one to convert it again. A strip of several panels, each with its own border (2219), comes panel by panel: each without its border, as large as the round screen allows, with its own speeches on its own pages; the title page comes once, before the first panel. (The whole strip at once would get too small to read; `--panels whole` in the list keeps it whole anyway.) The text recognition can misread a word (2347's "A PROJECT" comes out "A PROTECT").

The simulator plays the same pack: its Comics scene, `server/comics.bin` loaded or dropped on the page.

## A SIDKick pico in the SID board's socket

`make flash SID=SIDKICK`. Jumpers and how it goes in: [the SID board's README](../../hardware/sid/README.md#a-sidkick-pico-in-the-socket). It has the SIDKick's features described in the next section (SID CHIP with AUTO, `@digi ... dac|sid`, the DAC mode for the radio). Different from a real SID on the board ([src/sound/sid_bus.c](src/sound/sid_bus.c)):

- **PHI2** runs at 986.8 kHz, as the SIDKick paces its audio for a PAL C64, and the tunes' frequencies are scaled to it.
- **No reset:** RES# stays high. The SIDKick doesn't clear its registers on a short reset, and a long one reboots it or changes its settings, so silence is 0 in every register. It counts a reset in PHI2 cycles: RES# is low on the board while the Pico boots, but PHI2 stands still then.
- **CS#** is low for exactly one PHI2 high half, as in a C64, so each write is taken once. A config byte taken twice would also set the one after it.
- **Started late:** if the SIDKick gets its 5 V after the clock, it misses the volume and the chip sent at the start. Going into SID TUNES and out again sends both.

- **Its LED dark in the DAC mode** (SIDKICK LED in the [menus of WEB RADIO and MOD TUNES](#a-scenes-own-menu)): config byte 51 of its firmware, 0 dark, 1 its colours, sent over the bus and not stored in its flash. It is in no release note or published source: found in the code of 0.31 beta ([sid_bus.c](src/sound/sid_bus.c), `send_led`). It works at once, while samples play. The way out of the DAC mode doesn't reset it, so the clock turns the LED on again each time the SIDKick becomes the SID. Doom and Wolfenstein leave it on. The same byte darkens it as the SID, which GAME BOY uses (`sid_bus_sid_led`; seen on the chip, 2026-12-29).
- **Its LED steadily white:** RES# has been low for 8 s or more with PHI2 running, so the board's 595s don't drive it: a loose wire of J1's pins 1 (+3V3), 9 (OE#), 11, 12 or 13. Unplug the SID board's 5 V before fixing it: when RES# goes high after that long, the SIDKick restores its factory settings.

`@sidtest` sounds right on the hardware (2026-12-16), over eight single wires.

### New firmware for the SIDKick

![The update card](docs/sidkick.png)

`make update` in [../sidkick](../sidkick/README.md#updates-over-the-bus), with the clock on USB; the SIDKick's own USB isn't needed. The card isn't in the menu: it comes with the update (or with `@sidkick`) and goes by itself, and the scene from before is back. While it writes, neither the pad nor the keys change the scene.

- **The clock only passes on** ([sidkick.c](src/sound/sidkick.c)): the packets go from USB to the bus byte by byte, so it needs no memory for them, and the checksum is the Mac's all the way to the SIDKick. The answers come over the wire back and go to USB as lines. What is sent and whether it is right the Mac decides ([bus.py](../sidkick/tools/bus.py)).
- **Meanwhile the bus is taken** (`sid_bus_take` in [sid_bus.c](src/sound/sid_bus.c)): no sound of the clock gets in between, and the speaker is off. Afterwards the SIDKick is started anew and is the SID.
- **Only with** `SID=SIDKICK` and the wire back.
- **Tested on the Mac** (`make check`, [test/sidkick_test.py](test/sidkick_test.py)): `bus.py`, the clock's end and the updater as they are, with simulated hardware: 32 KB in 1.3 s, with lost writes, cut off, and with the Mac gone in the middle of a packet. On the clock (2027-01-01): a sector there and back, 0.6 s each with the comparing.
- `make sidkick-stills`: the picture above.

## VICE's sound on the SID board

The C64 emulator VICE (our fork, [../../vice](../../vice)) plays on the clock's SID board, over the clock's USB. Only the sound: the clock keeps its own picture.

```
cd ../vice && make vice              # once, and after a change in ../../vice; what it needs: ../vice/README.md
make vice-run ARGS=game.d64          # x64sc with the clock as its SID
```

VICE finds the clock by its USB name, "Arcade Scope Clock", and can be started before the clock. Close `make monitor` and the viewer's page: only one program can have the port. The chip, the options and how it works: [../vice](../vice/README.md#the-sid); the receiving end is the same code ([../common/vice](../common/vice/vice_link.h)), here behind [src/sound/vice.c](src/sound/vice.c).

- **While VICE runs** it has the SID: no chimes, no game sounds. SID TUNES, WEB RADIO, TRAILER and the modes (all games, COMICS, VIDEO) are skipped: they need the SID, or the [shared RAM](#the-modes-shared-ram), where VICE's writes wait. From one of them the clock changes to the digital face, and back when VICE ends.
- **With `-scopevideo`** (`make vice-scope`, `make vice-game`) the picture goes to VIDEO, so the sound comes from the Mac: one or the other.
- **The console's lines** go to VICE's log meanwhile (`-verbose`), with the link's statistics every minute. Settings changed meanwhile are stored when VICE ends, as writing the flash would hold the notes up.

Measured (2026-12-16, SIDKick on the SID board): a tune with samples, 208,319 writes without one late or lost, each played within 0.1 ms of its time. Opening COMICS stops the main loop for about 40 ms, which can make one note late.

## Without the SID board: a SIDKick pico

Without the circle generator and the SID board, a **SIDKick pico** (an RP2040/RP2350 SID replacement, made to plug into a C64's SID socket) plays everything the board would: the clock's sounds, SID TUNES, @digi and the web radio. The controller's J4 has too few pins for it without the 595s, so it goes on a **bare Pico 2 W** with this firmware, built with `SID_BUS=PARALLEL` (`make sidkick`, `make flash-sidkick`; its own build folder, so `make build` stays for the controller). The circle generator's pins (GP2–8, GP16–19) are left alone; the picture is in the viewer.

![The SIDKick's pins and where each goes](docs/sidkick-wiring.png)

The picture comes from [tools/sidkick_wiring.py](tools/sidkick_wiring.py) (labels over [docs/sidkick-photo.png](docs/sidkick-photo.png)). The left row has no pins 1–4 (the filter caps, which the SIDKick doesn't need); the line-out header sits there, and that gives the numbering. Check: pin 14 and the line-out's middle pin beep to each other.

| SIDKick (SID pin) | Pico 2 W GPIO (board pin) |
| --- | --- |
| D0–D7 (15–22) | GP0 (1), GP1 (2), GP9 (12), GP10 (14), GP11 (15), GP12 (16), GP13 (17), GP14 (19) |
| A0–A4 (9–13) | GP15 (20), GP22 (29), GP26 (31), GP27 (32), GP28 (34) |
| PHI2 (6) | GP20 (26) |
| CS# (8) | GP21 (27) |
| R/W (7) | GND: write-only, so the SIDKick never drives the bus |
| RES# (5) | open (the SIDKick has a pull-up) |
| VCC (25), GND (14) | VBUS (40), GND (38): the USB's 5 V; both together take well under a USB port's 500 mA |

**On a breadboard** the Pico's GP names are underneath, out of sight. [docs/pico-top-label.pdf](docs/pico-top-label.pdf) has them seen from the top, with the SIDKick signal on each pin: a card at 1:1 to print at 100 %, cut out and lay on the Pico (USB tab to the USB), and the same at 3× to read. From [tools/pico_top_label.py](tools/pico_top_label.py).

![The Pico 2 W's pins from the top, with the SIDKick signals](docs/pico-top-label.png)

The SIDKick has no level shifters, so its pins are the RP2350's: the Pico's 3.3 V is right, and nothing on the bus may see 5 V. Its USB stays unplugged while it gets 5 V on pin 25 (its README).

**What's different from the board** ([src/sound/sid_bus.c](src/sound/sid_bus.c)): the SIDKick polls the bus once per PHI2 cycle, a little after the rising edge, and reads the data again shortly after. A write puts address and data on the pins, holds CS# low for 1.4 µs (always past one rising edge) and keeps the data 0.3 µs after it; a write may be taken twice, which changes nothing. Its emulation steps once per PHI2 cycle, but it times its audio for the clock set in its config (PAL, 985,248 Hz, by default). So PHI2 runs at 150 MHz ÷ 152 = 986.8 kHz here, and the emulator rescales the frequencies to that (`C64_OUT_CLOCK_HZ`, [../common/c64](../common/c64/README.md)): within 3 cents of the tune's pitch. RES# isn't a reset on the SIDKick: held low for 2,500 cycles it reboots, for seconds it changes its timing or restores its factory settings. So the bus clears the SID by writing 0 to every register, and a tune's writes above $18 aren't sent ($FF to $D41F opens its config mode).

**Its commands:** the SIDKick has no documentation of its bus commands; they are in its source, [Source/SKpico.c](https://github.com/frntc/SIDKick-pico/blob/main/Source/SKpico.c) (also in the submodule [../sidkick-pico](../sidkick-pico/Source/SKpico.c)) (it says v0.22; the tags `SKpico_v0.30` and `SKpico_v0.31b` hold the same file, so the source of those releases isn't published, and the commands are the same in all of them). All are writes, so R/W stays on GND. The firmware sends two kinds, marked `SID_BUS_CMD` so that a tune can't:

- **The chip** ([src/sound/sid_bus.c](src/sound/sid_bus.c) `sid_bus_model`): $FF to $D41F opens the config mode, $00 to $D41E points at config byte 0 (the first SID's type), $00 (6581) or $01 (8580) to $D41D, then $FE to $D41D applies it. Not $FF: that would also write the SIDKick's flash, so its own saved setting stays and the clock sets its chip at every start. Sent when the chip changes (the menu, a tune with AUTO, `@digi 8580`); the queued writes wait 10 ms after it (a guess: the source doesn't say how long applying takes).
- **The DAC mode** (`@digi` by default, and the radio if the SIDKick can't do [11 bits](#sampled-sound-digi); `sid` for the SID's digis): $FC to $D41F, then each write to $D418 is an unsigned 8-bit sample, held until the next; the SIDKick's SID emulation is off meanwhile. It ends with a restart of the SIDKick ([below](#leaving-the-dac-mode)). The same encoder as the SID's digis, with 256 even levels as its table, so the noise shaping (`s0`–`s2`) works as there. 8 bits instead of a 4-bit volume: about 24 dB less noise, no level table to get right. Its defaults, by ear on the radio: 44.1 kHz and no noise shaping (`44 s0`); the differences to 32 kHz and to `s1`/`s2` were hard to hear. The viewer, whose SID has no DAC mode, gets the SID's digis meanwhile (a second encoder, which runs only while a viewer is connected).

<a id="leaving-the-dac-mode"></a>**Leaving the DAC mode:** the SIDKick has $FA to $D41F for it, but then it emulates every cycle since the mode began in one go, and takes no notice of the bus until it is done: after some minutes of radio it hung, for a time that grew with them. So the clock sends $F9 instead, which restarts it (firmware 0.22 or newer, and only in the mono DAC mode). Half a second later it gets the chip and the registers' latest values; what plays meanwhile isn't heard, and the speaker's amplifier is off against the pop. The clock does the same at its own start and when streamed sound begins, with $FC before it, so that it works from the SID mode, too.

**Testing the wiring:** `@sidtest` ([src/sound/sidtest.c](src/sound/sidtest.c), 14 s, not in SID TUNES, WEB RADIO or a game) names each step on the console as it plays:

1. **Voices:** 440 Hz on voice 1, 2 and 3 in turn. A missing or wrong voice: an address line.
2. **Data bits:** a sawtooth whose frequency's high byte has one bit set, D0 to D7: an octave ladder from 15 Hz (a buzz) to 1.9 kHz. A missing bit leaves its step silent; a bit stuck at 1 shifts every step.
3. **Volume:** a 440 Hz triangle while $D418 counts down from 15 to 0. Missing D0–D3 bits make steps repeat or jump.

Nothing at all: power, PHI2, CS#, R/W, or D0 (the gate bit in every note). Only part 2 silent: D5 (sawtooth); only parts 1 and 3: D4 (triangle). It works on the SID board as well, and in the viewer.

**Sound:** the SKpico2350DAC has a line out on the three pins in its top-left corner (right, GND, left, top to bottom). The SKpico2350PWM has only PWM on pin 27, made for the C64's own filter: it needs a low-pass and a coupling capacitor before an amplifier.

## Sampled sound (@digi)

The first step towards web radio: the SID plays sampled sound, one write to `$D418` per sample ([../common/sound/digi.c](../common/sound/README.md#sampled-sound-digis)). `@digi` plays a 15 s test clip from the flash, if the firmware was built with it (`make flash CLIP=1`; it takes 474 KB): speech, plucked chords, a sine sweep from 100 Hz to 7.5 kHz. `@digi` again stops it; so does entering SID TUNES, which has the SID. The clock's sounds wait meanwhile.

- **Rate:** 32 kHz by default (44.1 kHz in the SIDKick's DAC mode), 16, 22 (22.05), 32 or 44 (44.1) kHz to compare; 44 is the radio's MP3 rate, so the radio needs no resampling there (no aliasing, none of the linear interpolation's treble loss), at about 30 % of core 0 for the writes. The clip is 16 kHz, interpolated up. At 32 kHz the second-order noise shaping has room above speech: about 12 dB less noise below 4 kHz than at 16 kHz (the host check in `common/sound`). Each write is an interrupt of about 6 us on core 0: some 20 % of it at 32 kHz.
- **Table:** `6581` or `8580`, the level tables measured on the simulator's SID model; by default the menu's SID CHIP. The viewer's chip menu follows the Pico's chip by itself: they are right for the viewer, not for a real chip yet (each gets its own, measured once the SID board is there).
- **Noise shaping:** `s0` none, `s1` first order, `s2` second (default on the SID; `s1` at 16 kHz; on the SIDKick's DAC `s0`).
- **DAC:** only on the SIDKick (`make sidkick`): its 8-bit DAC mode instead of the SID ([above](#without-the-sid-board-a-sidkick-pico)), the default there, for `@digi`, `@radio` and the WEB RADIO scene: it sounds far better. `sid` plays on its SID instead, to compare (`@radio 3 sid`). `fine` is the DAC in 11 bits instead of 8, and the radio's default (`@radio 3 dac`: 8 bits): our own firmware on the SIDKick takes the samples, one a write as well, three of the bits in the address ([../sidkick](../sidkick/README.md#songs-and-samples)). Noise shaping 1 is its default. The SIDKick starts anew for it, and again afterwards. The clock repeats the request every 0.5 s, and if the SIDKick doesn't say that it takes samples, it goes on in the 8-bit mode after 1.5 s, and doesn't try again until the SIDKick says that it can. In the WEB RADIO scene the SIDKick stays so from one station to the next. On the clock (2027-01-02): the radio for 20 s, no gaps.

`make clip` makes the clip again ([tools/make_clip.py](tools/make_clip.py): macOS `say`, the chords and the sweep, at 16 kHz, 16-bit); `make flash CLIP=1` takes it into the firmware.

## VIDEO

Live TV (ARD, ZDF) or any video from the Mac, as filled rings or lines, 50 pictures a second with greys. The Mac decodes and dithers it ([tools/play.js](tools/play.js), Node and ffmpeg), and sends the pictures and the sound over Wi-Fi: the sound plays on the clock's SID, in step with the picture. With `--mac` it shows the same in a window, and the scope follows the window's clock; `--no-sound` leaves the sound in the window. [simulator/video.html](../../simulator/video.html) shows the same rings in the browser, without the clock.

```
make ard                             # or make zdf; the clock switches to VIDEO by itself
make ard ARGS="--lines --wide"       # lines instead of rings: the whole 16:9 picture
make play V=clip.mp4                 # a file; the options: the top of the Makefile, all of them in tools/play.js
```

- **The scene** shows "waiting for the Mac" and the clock's address until frames come. The player finds the clock with a broadcast; its question opens VIDEO from any other scene ([video.c](src/scenes/video.c), `video_called`), once the menu is closed. Only a sender that is new or was quiet for 3 s does that: VICE asks all the time it runs, and a scene chosen while it or the player goes on sending stays. While VICE has the SID, VIDEO can't open. When the Mac stops (or after 8 s without data) the clock goes back to the scene before. VIDEO isn't kept for the next start.
- **The gamepad is off while it plays** (`pad_sleep`): it shares the radio. It connects again by itself when the video ends or the menu opens (`m` on the console). The status LED stays as it is, and the signal strength isn't asked for: a command to the radio chip waited up to half a second among so many packets, and the picture with it.
- **Rings:** each frame is up to 256 concentric rings, each one orbit of 32 µs whose steps BLANK switches on or off. They are drawn out and back: 256 rings take 16.4 ms, 61 sweeps a second; `--rings 128` gives 122, with less flicker and less detail. The inner rings light fewer of their steps, so the picture is equally bright everywhere. Grey is error diffusion along and across the rings, with the dots in new places in every frame, so the eye averages them ([ringvideo.js](../../simulator/js/ringvideo.js)).
- **Lines** (`--lines`): each orbit is a very flat ellipse, the beam runs to the right and back a little lower, so 256 orbits give 512 lines. The timing has to fit more exactly than with rings: an error shows as a double image. Play `V=grid ARGS=--lines`, press the left or right arrow key until each upright line is single, and pass the printed value as `--phase`. The default, -1.2°, was set this way on the HM 412 (2026-12-18; before: -3.4°); after a new `@cal` PHASE or on the tube, set it again. It holds for the rings too, where it turns the picture upright.
- **Data:** 6.7 Mbit/s, 600 UDP packets a second, each with its own 22 rings; a lost packet leaves those as they were for one frame. 150 ms of buffer, or less if the sender asks for it in the header (VICE). Anyone in the network can send a picture while the scene is open. With the statistics (`s`) comes the last second's count.
- **Sound** (by default; `--no-sound`: not): 8 bits, mono, 44.1 kHz, 44 KB/s, in packets of 1024 samples, each timed like the frames ([video.h](src/scenes/video.h)). On the clock a ring of its own (16 KB, 370 ms) feeds `digi_play` as the radio does: on the SIDKick its DAC mode, on a real SID its digis at 44.1 kHz. Each time it reads, it compares its place with the picture's time and plays up to 1 % faster or slower to follow it (more than 60 ms off: a jump); a lost packet is silence. The statistics give how far it is off (on the HM 412 with the SIDKick: within a few ms). Two things it took: the main loop also feeds the SID in the wait between frames, a few samples at a time, as 20 ms of writes in one go held up the frames; and the player times the frames by their time in the video, as ffmpeg hands them over in bursts once it writes the sound too, and frames timed as they came were due together (45 instead of 50 a second). Not with ffmpeg's own pictures (`life`, `test`, `grid`), which have none.
- **Output:** core 1 changes over from the display list to [src/output/vfill.c](src/output/vfill.c): 512 steps of 62.5 ns per orbit instead of 64. `@cal`'s values hold here too; the rest of the phase, finer than PHASE's 5.6°, is the player's `--phase`.
- **Memory:** ten frames of 16 KB: six in the display lists (beam.c), borrowed while it plays, four in the [shared RAM](#the-modes-shared-ram). So the main loop draws no list then (`video_playing()`), and leaving the scene gives the memory back first.

### VICE

The C64 emulator VICE (our fork, [../../vice](../../vice)) sends its picture to the scene itself, without ffmpeg or the player: `src/video/scopevideo.c` there takes each finished picture from the emulation, dithers it as [ringvideo.js](../../simulator/js/ringvideo.js) does, and sends it from a thread of its own, so a slow network never holds the emulation up.

```
cd ../vice && make vice              # once; what it needs: ../vice/README.md
make vice-scope ARGS=game.d64        # x64sc; the clock switches to VIDEO by itself
```

The sound comes from the Mac. The clock's SID board can't play it at the same time ([above](#vices-sound-on-the-sid-board)).

In VICE (F10, or fn+F10): Video settings, Oscilloscope clock. It switches the output on and off and has lines or rings, the contrast, the delay, gamma, phase and the clock's address. F10's menu is on the scope as well. VICE's own options start with `-scopevideo`.

- **Lines** (the default): one orbit per line of the C64's screen, 216 with a narrow border, to the right and back over the same line. 512 steps per orbit are about two C64 pixels each in the middle of the screen and finer towards the sides. **Rings** show the whole picture inside the circle, smaller.
- **Contrast:** light blue on blue drowns in the dithering, so the darkest colour on the screen becomes dark and the brightest full, following slowly. Off: the colours' own brightness.
- **Delay:** 40 ms instead of 150, to play by; the same as for the SID. The clock compares the two machines' times anew when it changes.
- **Paused or in its menu** VICE repeats the last picture 25 times a second, so the clock stays in the scene. With another scene open VICE sends no pictures, only a question every second. When VICE ends, the clock goes back to the scene before.

Measured (2026-12-16, 80 s each): 5.7 Mbit/s, 50 pictures a second; at 40 ms 99.6 % arrived whole, at 20 ms 98.4 %. With `-verbose` the clock's statistics are in VICE's log.

#### Games as shapes

A game VICE knows can come as strokes and ellipses instead of a dithered picture, like a vector arcade game: The Great Giana Sisters so far ([how it is drawn](../../simulator/tools/orbit-game/README.md)).

```
make vice-game ARGS=giana.d64        # in ../vice; the clock switches to VIDEO by itself
```

The same in VICE's menu: Oscilloscope clock, "Shapes". Play with VICE's joystick keys on the Mac; the sound comes from the Mac, as above. Title screens, the pause between two lives, VICE's menu and all other games come as lines, as before; the clock changes over by itself.

- **In VICE:** `src/video/scopegame.c` makes the shapes from the screen's characters and the sprites, each read at the raster line where the C64's video chip reads it. The clock only draws them, so another game needs rules there and no new firmware.
- **On the clock:** a second kind of packet ([video.h](src/scenes/video.h)), one or two a frame (up to 8 for the largest). The main loop draws them into an ordinary display list, with the tube's edge, the drift and `@cal` as everywhere. At most 1024 shapes a frame (`S_MAX` in [video.c](src/scenes/video.c); 512 until 2026-12-21, too few for [GTA's city](../../simulator/tools/gta-city/README.md) in a wide view): a line or an upright ellipse is one item of the display list, which takes 2048, and at 32 µs an orbit the beam couldn't draw many more in 40 ms anyway. The frames wait in the C64's 64 KB, 10 KB each, so 6 of them: enough for VICE's 40 ms of delay at 50 Hz, or 60 ms at 25. On a scope (SCREEN SCOPE) the round picture is made to fit its ±1; a sender may mark its shapes as wide, then they fill the 10 × 8 cm. The answer to "SVU?" says whether the clock is set to a scope.
- **A dim background** (since 2026-12-26): a sender marks shapes as background (0x80), and they get a third of the usual beam time per length, ellipses two thirds. A line under about 0.22 units would still take a whole orbit and come out as bright as the foreground, so it is lit for its share of the orbit only ([a window](#strokes-lit-only-where-the-beam-is-fastest), `scope_dl_window_short`). That works on every pass, so nothing flickers in the long lists games have, where THIN is off, and it takes no more orbits. It holds for every sender (Doom, GTA, Mario Kart from the Mac). Seen on the clock with Super Mario World (2026-12-26): it works.
- **Sound by the SID** (since 2026-12-23, for [Super Mario Kart](../../simulator/tools/mario-kart/README.md)): a sender can put writes to the SID beside its shapes or pictures ("SVR1" in [video.h](src/scenes/video.h)), each with its time, so they play in step with the picture. Every packet repeats the last ones: one lost is not heard. The clock's own sounds are off meanwhile. When none comes for 0.4 s, the volume goes to 0.
- **Samples with shapes** (since 2026-12-24, Super Mario Kart with `SOUND=pcm`): "SVA1" plays beside shapes, too, as beside pictures. For a sender with a delay under 100 ms only 12 ms are queued ahead (else 40), so a packet may come later. While samples play, their interrupt (one a write, 32,000 a second) runs on core 1, before the beam's refill (`sid_bus_core1`). Measured with the race's strokes: a frame's drawing on core 0 takes about 460 us instead of 550, no write more than 20 us late on either core, no gaps, no picture lost to it. So core 0 could do it as well; it has a sixth more time this way. The statistics give the drawing's time, samples lost and late, and gaps.
- **Bright dots in pictures with sound** (fixed 2026-12-27): a block of VIDEO's picture lasts 512 µs, and with 44,100 samples a second on the same core its refill took 430 to 630 µs, so 1 to 15 a second came late and the beam ran on random memory. The SDK's alarm code waited for the flash, busy with Wi-Fi. Now the alarm is set and answered from the RAM (`alarm_set`, `alarm_irq` in [sid_bus.c](src/sound/sid_bus.c)), and the fill loop is shorter: 292 µs at most, the samples 1 to 2 µs late instead of 15. Only when the main loop stands still for longer than the 40 ms queued ahead a refill may still be late. The sender's status line shows it ("beam: 0 refills late").
- **The SIDKick starts anew** when a sender's sound begins (`sid_bus_restart`), half a second: it was found silent after a power cut. $F9 alone is obeyed only in the DAC mode, so $FC goes first, also at the clock's own start.
- **The gamepad sleeps** here too. Awake, its search for the pad held the frames up by as much as a second.

Measured (2026-12-16, one minute of stage 1 with four lives lost): 49 to 50 frames a second, every frame of shapes whole, 10 to 32 KB/s instead of 700; at 40 ms of delay mostly 10 to 37 ms to spare, once 19 ms late.

## Web radio (@radio)

**WEB RADIO** is a scene, after SID TUNES (Start on the pad, or the menu): it plays the station last chosen (kept in the settings) as soon as Wi-Fi is up. Left/right on the pad change the station, fire stops and plays. The picture ([../common/scope/radio.c](../common/scope/README.md)): the station, the song from the stream (artist and title), the waveform and the spectrum of what was just played, the station's number between two arrows, or what the radio is doing (connecting, buffering with a bar, no Wi-Fi). In the viewer the picture waits for the sound, as in SID TUNES.

`@radio` lists the stations (80s80s and 90s90s channels, YOU FM, GAY FM, MP3 at 128 kbit/s); `@radio 2` plays the second, `@radio http://...` any MP3 stream over plain HTTP, `@radio off` stops (so do `@digi`, SID TUNES and every game). The `@digi` options can follow: `@radio 2 16 s1`. It needs Wi-Fi (`@wifi`).

- **The stations** come from the server or the gamepad's card: [tools/radio.m3u](tools/radio.m3u), a playlist (M3U) to edit, up to 32 stations, a name (`#EXTINF:-1,NAME`) and an address each. `make serve` checks it at its start and serves it as `radio.txt`; the clock fetches that after its start and whenever the menu opens ([stations.c](src/sound/stations.c), [roms.c](src/system/roms.c)). For the pad's card: `make pad`. What plays goes on if its address is still in the new list, and the chosen station is remembered by its name, so the order may change. Without a server or a card the clock takes the eight it has built in. Only MP3 over plain `http://`, also where an address sends on to: the clock has no TLS.
- **Network:** lwIP's raw TCP in the CYW43 driver's background context, HTTP/1.0, redirects followed (the stations' short addresses send on to their stream servers, with a session key: keep the short ones). After a lost connection it connects again in 3 s.
- **Buffer:** 64 KB, 4 s at 128 kbit/s: in the [shared RAM](#the-modes-shared-ram), idle while the radio plays. TCP data is acknowledged only while the ring has room for a whole window more, so the station sends no faster than the ring empties. Playback starts at 1 s of stream; when it runs dry the SID is silent until 1 s is back.
- **Sound:** [minimp3](third_party/minimp3/README.md) decodes a frame at a time in the main loop, mixed to mono, through a compressor (instant attack, about 0.5 s release: loud and even, as the SID's few levels want it, up to 18 times; on the SIDKick's DAC at most 2 times, as more pumps and lifts the stream's own noise), resampled to the write rate (linear), then the digi encoder as for `@digi`.
- **Song:** the stream's ICY metadata (`icy-metaint`): taken out before the ring, `StreamTitle` as the title (Latin-1 made UTF-8), and a `radio: now ...` line in the log when it changes.
- **Status:** every 10 s a line: the state, the bitrate, the buffer, how much of core 0 the decoding takes, underruns, and the sound's gaps: how often the SID's queue had run dry, and the longest time between two passes that fill it.
- **Behind the menu** it plays on. The main loop fills the queue once a pass, 40 ms ahead (the other digis 25), as a pass with the menu takes up to 28 ms. And the menu is drawn only when it changes, else ten times a second: its 400 shapes and the pad's card on every pass, with the viewer on, left the radio too little of core 0 (2026-12-23: 316 gaps in 10 s, a fifth of the sound; now none).

## Time

The time is UTC as an offset to the Pico's microsecond timer, shown in the time zone from the settings (summer time switches by itself). No battery: after a power cut it is unknown (the digital clock shows `--:--`) until NTP answers or it is set by hand.

With a network stored, the Pico connects at start-up and stays connected. The first join after a start often fails ("network not found", "wrong password?", "failed"; with the pad's search running and without it), the next one works. lwIP's SNTP asks `pool.ntp.org`, `time.google.com` or `time.cloudflare.com` at once and then every hour, which keeps the crystal's drift (a few seconds a day) out of sight. So the clock joins as soon as the radio is on, while it still waits 1.5 s for a serial monitor, and a failed or lost connection is tried again after 0.3, 1, 3, 5 and 10 s, then every minute. The 0.3 s are for the chip, which reports the end of the old connection a little late. Measured (2026-12-28, ten starts): connected 4.1 to 9.2 s after the start, 7.8 on average. A join that works takes 3.1 to 4.8 s, the address included; in 7 of the 10 the first one failed after 3.2 s ("wrong password?", "failed"). The pad's search isn't the cause: begun only after the join, 4 of 8 failed, and the pad was there after 8.5 s instead of 6.4. Without management frame protection (802.11w), which the driver otherwise offers to the router ([../common/cyw43/no_mfp.cmake](../common/cyw43/no_mfp.cmake): a changed copy of one of its files, the SDK stays as it is; the boot loader, too), 3 of 10 failed and the clock was connected after 6.2 s on average. Too few starts to be sure that this is why; the failures' cause isn't known. The console says how long each join took. The Wi-Fi driver runs in the background on core 0 (`pico_cyw43_arch_lwip_threadsafe_background`); `timesync_poll()` in the main loop walks through the connection's steps, so drawing never waits on the network.

**Settings** (network, time zone, server, 12 hours, drift and the rest) live in one 4 KB flash sector with a checksum, below the two sectors of BTstack's storage (unused: no pairing is stored); the flash's last sector stays free (erratum RP2350-E10: a UF2 copied onto the drive may write there). Settings from the earlier place (the last sector) or of the earlier version 1 (network and time zone only) are taken over on the first start. Nothing may read the flash while it is written, so a save stops the output first: core 1 stops the state machines with the beam dark (BLANK low, LDAC and the chip selects high), then waits in RAM with its interrupts off; core 0 erases and writes with its interrupts off; then the output starts again. The beam is dark for about 50 ms; the self-check passes after a save. `beam.c` provides the SDK's flash safety helper for this, so everything that goes through `flash_safe_execute` stops the output.

### Another SNES game into the flash

The flash has room for one game beside the clock ([../boot](../boot/README.md)). When another is chosen, the clock loads it itself ([install.c](src/system/install.c)): it is in the Wi-Fi already, which the boot loader would have to join first. That takes 8 to 9 s from the choice to the game's start instead of 19 to 20 s (2026-12-27; F-Zero, 1.9 MB: erased 3.2 s, written 4.0 s, waited for the network 0.5 s).

- **Two at a time:** the next pieces come into a ring of 128 KB in the [shared RAM](#the-modes-shared-ram) while a block of 64 KB is erased and written. The server may send only as much as fits.
- **The picture goes on.** Nothing can read the flash while it is written, and core 0 stands still with its interrupts off. Core 1's refills of the beam and all they read lie in the RAM, and its main loop waits there (`beam_hold`). No refill came late.
- **It moves, too:** core 0 can't draw meanwhile, so core 1 changes the coin and the bar in the list itself, each time it begins it (`beam_animate`, [loading.c](src/scenes/loading.c)). How far it is comes only with each block, about four times a second; between two the bar glides on to the next mark in the time a block took so far. So it is guessed by up to a block and never ahead of it.
- **A power cut leaves no half game:** its first 4 KB are written last, after the checksum of all that is in the flash is right, the page it starts by at the very end. Until then the clock starts.
- **If it fails** (the server gone), the boot loader takes over and tries for up to 90 s. It also does it while VICE plays, and always for Doom, which needs the clock's room.

## Gamepad

The ODROID-GO gamepad ([../odroid-go-gamepad](../odroid-go-gamepad/README.md)) is a BLE HID device; the Pico is the central, with BTstack's HID host (HID over GATT) on the Wi-Fi chip's radio, next to Wi-Fi. `pad_poll()` in the main loop prints its log lines, `pad_get()` gives the stick (left, right, up, down) and the buttons.

- **Search:** an active scan for the name `Scope Clock Pad` (it may only be in the scan response), so no other HID device nearby gets picked.
- **Pairing:** "Just Works", nothing to confirm, anew at every connection (0.3 to 0.7 s) and without bonding: nothing about the pad is stored. "Just Works" proves nothing about the pad, so stored keys would add no protection, and every flash write darkens the beam for a moment. `pad.c` gives BTstack an empty storage instead of the SDK's in the flash, so BTstack's own keys are made at every start and not written either. The pad offers only legacy pairing; BTstack allows only Secure Connections by default, so `pad.c` turns that off (otherwise: `pairing failed (0x05, reason 3)`).
- **Timing:** the Pico asks for a connection interval of 7.5 to 15 ms, latency 0 and a 4 s supervision timeout; the log shows what the link got (`link 7.50 ms, latency 0`) at the connection and after every change. With BTstack's default (10 to 30 ms, latency 4) the pad asks for 30 to 45 ms, its fix meant for macOS ([../odroid-go-gamepad](../odroid-go-gamepad/README.md)).
- **Again:** after a start the Pico searches (connected about a second later when the pad is on). While it runs it keeps the pad's address in RAM: after a lost link it connects to it directly, twice, then searches again.
- **The mark on the screen:** while the pad is connected, a small Bluetooth rune, with waves on its right for the Wi-Fi: three while it is connected, one, two, three in turn while it connects or waits to try again, none without a network. Without the pad a dot stands in the rune's place. It travels round the picture's edge, one lap an hour (against burn-in), from just left of 12 o'clock after a start: on the tube at 1.17 of its 1.3 edge, on a scope along its screen's border, 0.07 inside. Its short strokes (five, and an orbit for each wave) are drawn like text's, on one pass of the list in up to 4 (`text_thin`, [../common/scope](../common/scope/README.md)), else each would get a whole orbit every pass and the rune would be far brighter than the picture; in lists over 312 orbits (GIANA SISTERS, BUBBLE BOBBLE) it is on every pass, as text is. Not in the test pattern, not on the pad's card.
- **The pad's screen:** when the scene changes, the Pico writes a card to the pad: what the scene is and how to play it. SID TUNES sends one for every tune and song (title, author, released, song, chip), WEB RADIO one for the station and each new title. `pad_card_begin()`, `pad_card_line()`, `pad_card_send()` in [src/system/pad.c](src/system/pad.c) build it, the scenes' texts are in [src/system/cards.c](src/system/cards.c); the format is in [../odroid-go-gamepad/src/screen.cpp](../odroid-go-gamepad/src/screen.cpp). After the HID service is up, the Pico looks for the pad's card characteristic (`screen found (MTU 255)` in the log; a pad without it gets no cards). The card goes out as writes without response in chunks of the MTU; the same card twice is sent once, and after a reconnect the latest is sent again. Sending only queues it for BTstack, so the scene starts at once; the pad draws in a task of its own.
- **The picture on the card:** a snapshot of one frame's display list, the shapes back in picture units (`scope_orbit_shape`), 10 bytes each, at most 1,024 (a frame at 50 Hz has at most 625). The games, COMICS, KIWI and the test pattern take their first frame; SID TUNES and WEB RADIO a frame a second in, when the spectrum moves (the card waits for it, so text and picture arrive together); the clock faces have none (the time would stand still on the pad). `pad_picture_later()`, `pad_picture_none()`, and in the main loop `pad_picture_take()` after the frame is drawn, not while the menu is open.
- **The menu on the pad:** while the menu is open, the pad shows it too: the page's title, its lines with their values in a second column, the chosen one on a green bar (a value that left/right change between arrowheads, as on the clock), the hints; the pad redraws only the lines that changed. The main loop builds this card every frame (`menu_lines()` in [src/scenes/menu.c](src/scenes/menu.c), `card_menu()` in [src/system/cards.c](src/system/cards.c)) and hands it to `pad_overlay_send()`: only a change goes out (a new line chosen, a value changed, the Wi-Fi state), at once, without a picture, so the pad follows each step (a card of about 400 bytes, two or three chunks). The scene's cards meanwhile are kept aside (SID TUNES may go on to the next tune); `pad_overlay_end()` sends the latest again, with its picture, when the menu closes.
- The report is 6 bytes after the report ID: buttons, X and Y (0, 16384 or 32767), and a hat byte. The buttons are A `0x01`, B `0x02`, Select `0x04`, Start `0x08`, Menu `0x10`, Volume `0x20`.

## LED

The Pico's LED (on the Wi-Fi chip) shows the state, most urgent first:

| LED | |
| --- | --- |
| one short flash every 2 s | time unknown, no Wi-Fi network stored (`@wifi`) |
| fast blink | time unknown: connecting to Wi-Fi or waiting for NTP |
| two short flashes every 2 s | time known, the pad isn't connected (searching) |
| on | all fine; off for a moment on each pad button |

## Watchdog

If core 0 hung (the Wi-Fi driver, BTstack, a flash write), core 1 would go on showing the last picture: a clock that stands still, without the burn-in drift. So the RP2350's watchdog is on once start-up is done (after the Wi-Fi setup and the first scene): the main loop feeds it every 20 ms, and after 4 s without that the Pico starts again and reconnects. The slowest step in the loop, a settings save, takes about 50 ms. A debugger that stops the cores pauses the watchdog. After such a restart the serial log says `started again by the watchdog: the main loop had stopped`. The beam itself doesn't depend on it: if core 1 stopped, SYNC would stop and the spot killer would darken the beam (see How the output works).

A hard fault (either core) doesn't wait for it: the SDK's handler would stop at a breakpoint, which without a debugger locks the core up for good. [main.c](src/system/main.c) `isr_hardfault` instead notes the core, the PC and the LR in the watchdog's scratch registers 0–3 and starts the Pico again at once. The serial log then says `started again after a hard fault: core 0, pc 1000xxxx, lr ...`; `arm-none-eabi-addr2line -e build/scope_clock.elf <pc>` gives the line, as long as the build folder still holds that firmware.

## On the Mac: the viewer

Without the circle generator and the SID board, the Pico can show its picture and play its sound on the Mac: `make viewer` serves [simulator/pico.html](../../simulator/pico.html) on localhost and opens it in Chrome (Web Serial: Chrome or Edge, not Safari or Firefox). **Connect to the Pico** and pick its port. The page turns the stream on (byte 0x02; 0x03 or closing the port turns it off), and each frame the Pico sends its display list (16 bytes per shape) and every SID write with its due time: SID TUNES, and the clock's own sounds ([src/sound/sound.c](src/sound/sound.c): the effects, BEAM RUNNER's theme while a game runs, the chimes). When the stream starts, the SID's registers as they are come first, so a theme already playing is heard. [src/system/viewer.h](src/system/viewer.h) has the format. The page draws the shapes with the simulator's phosphor renderer, as the DG7-32, the DG7-74A or the scope would show them (it follows the Pico: each frame says its SCREEN setting and the tube it was built for, `VIEWER_ROUND`, `VIEWER_DG7_74A`; a screen picked on the page stays until that changes; the same for the SID chip: each frame says the chip the Pico plays on, SID CHIP or with AUTO the tune's, `VIEWER_CHIP`, `VIEWER_8580`, and the page's chip menu follows it), with the simulator's beam controls (brightness, focus, glow, persistence; sharper and with less glow by default) and the circle generator's faults, plays the writes on the simulator's SID model at their times, and shows the log. The sound plays as little behind the Pico as the arrival of the packets allows: just more than their jitter over the last 3 s (at least 12 ms), so no write is late; the statistics under the screen show how far the sound is behind, the browser's audio output included (Bluetooth headphones add 150 ms and more). During SID TUNES (each frame says so, `VIEWER_TUNES`, not while the menu is open) the page holds the picture back by just as much, so the Sound scene matches what is heard; it eases in at half speed and drops at once when the tune scene ends. Games and the menu are never held back: the picture answers the pad as soon as it arrives. This is only the viewer's: on the clock the SID board plays the effects at once, and the tunes 25 ms behind their picture ([src/sound/tunes.c](src/sound/tunes.c)). It used to be a fixed 60 ms, and an effect waited for the page's own driver tick on top: the jump sounded late. Keys typed on the page go to the Pico as from `make monitor`; the pad works as always. After a restart of the Pico (`make flash`) it connects again by itself. The log shows only whole lines of plain ASCII: a piece of a packet read out of step (when it joins in the middle of one) is dropped. `make monitor` turns the stream off when it connects and drops packets in the same way.

<a id="lending-the-port"></a>**Lending the port:** only one program can have the USB port, so the viewer's page gives it away by itself while `make monitor` runs (Doom's `tools/say.py`, too), and takes it again right after. While such a tool runs, it answers on 127.0.0.1:8764 ([tools/port_loan.py](tools/port_loan.py)); the page asks there once a second and has the port back when the answer ends, also if the tool crashed. It works for the page from `make viewer` and for the file opened in Chrome. `make flash` needs no port. VICE doesn't ask: disconnect the page for it.

**The SNES' sound** (SNES TUNES, and Mario Kart built with `SOUND=SNES`): the page also gets every write to the SIDKick as the SNES' sound chip, and plays them with the SIDKick's own firmware, compiled for the page ([../sidkick/src/player.c](../sidkick/src/player.c) and what it needs, as `js/sidkick-wasm.js` by [simulator/wasm](../../simulator/wasm/README.md)); only the bus and the DAC are replaced. Both sides play the same, as on the chip. A page that comes in the middle of a song hears it properly after about 3 s: the clock repeats the sound RAM faster then (`slink_again`). The same when the page's sound is switched on again. The page plays also without a SIDKick in the socket, if the firmware is built for one (`SID=SIDKICK`); with SOUND OFF in the menu both programs send nothing. `make check` plays a song this way and compares it with what the SIDKick gets ([snes-check.js](../../simulator/tools/snes-check.js)).

What it is not: the circle generator's analog faults (filter phase, third harmonic) and the DACs' settling don't show; the picture is the display list. The chimes come every quarter hour (CHIMES in the [clock's own menu](#a-scenes-own-menu) turns them off).

Measured: about 48 frames a second, 10 to 180 KB/s (a game about 10 KB/s, the digital clock 45, SID TUNES with Arkanoid 155 to 180 KB/s and 2,100 writes a second), no bad packets. The output stays clean (0 late refills); SID bus writes come at most 64 µs late instead of 28 µs, as sending holds core 0 a little. The SDK's USB serial moves 64 bytes a millisecond, too little: [CMakeLists.txt](CMakeLists.txt) gives it 4 KB transfers and buffers (the receive buffer must be at least as big as a transfer, or keys stop arriving). A packet goes out only when it fits into the transmit buffer whole: if the page falls behind, a frame is skipped (the statistics count it) instead of a packet being cut. And no byte 0xFF is sent: Chrome opens the port with PARMRK, under which macOS doubles every 0xFF, and Chrome didn't reliably undo it (the page showed pieces of packets as text). Packets start with 0xFE and escape 0xFD..0xFF inside.

### Tried: the viewer over Wi-Fi

In December 2026 the Pico served `pico.html` itself (gzipped from the flash, 69 KB) at `http://scope-clock.local/`, with the stream over a WebSocket instead of USB. It worked, but the sound wasn't steady enough, and the finished clock doesn't need it, so it was taken out again. The code is in the git stash ("Controller: viewer over Wi-Fi"). What the tests showed:

- **Jitter:** the frames arrived late in bursts: in 20 s typically 25 ms, 1 % more than 100 to 150 ms, the latest 200 to 280 ms, now and then over 1 s (a lost segment: lwIP checks for resends only every 500 ms). The page's sound follows the arrival jitter (at most 100 ms), so the music slowed down and sped up. Following the jitter over 10 s, with jumps for more delay and a slow return, stuttered more. Pings to the router stayed under 14 ms: the delays come from the Pico.
- **Throughput:** SID TUNES is 70 to 85 KB/s. Sending once a frame with an 11.7 KB TCP send buffer let the queue run full (90 frames of 1,000 skipped); sending on each ACK with a 23 KB buffer brought that to 6, at 95.5 % of the RAM (the queue and lwIP's heap: 13 % more).
- **Wi-Fi power saving** (PM2) delayed the ACKs by up to 150 ms (pings to the Pico up to 720 ms); it had to be off while a page was connected.
- **The pad:** with its link (15 ms) the queue still ran full; with the pad off nothing was skipped and the latest frame came after 200 ms instead of 280. Bluetooth takes part of Wi-Fi's air time, but most of the jitter stays without it. The pad lost no connection while the page streamed.
- **mDNS:** lwIP's responder sends no NSEC, so a Mac waited 5 s for an IPv6 address at every lookup; a small responder of its own (A, and NSEC for AAAA) answered in 6 ms.
- **UDP** wasn't an option: a page gets no UDP (Direct Sockets is only for installed Isolated Web Apps; WebTransport and WebRTC need TLS 1.3 or DTLS and SCTP on the Pico), and the resends were rare anyway.

## On the scope before the circle generator

The Pico's own pins carry the orbit signals at 3.3 V, so the scope shows them without the circle generator (J1 stays silent: its buffers get their 5 V from the generator):

- [the square waves](../../docs/hm412/08-controller-squares.svg) in Y-t mode: SIN_SQ (GP2) and COS_SQ (GP3), one orbit 32 µs, and SYNC, LDAC, BLANK on GP4..GP6;
- [a circle](../../docs/hm412/09-controller-rc-circle.svg) in XY mode: each square wave through two RC low-passes (1 kΩ/10 nF, then 10 kΩ/1 nF) leaves mostly its 31.25 kHz fundamental, 90° apart: a circle about 4 cm across, slightly square-ish. Sizes and positions need the generator's DACs.

## Self-check

`k` shows a test list of eight different shapes, records GP2..GP19 with PIO1 at 37.5 MHz for three orbits and compares:

- each orbit's length (from LDAC to LDAC),
- each step's seven pins against what `stream.c` builds for that shape (square waves, SYNC, LDAC, blanking with settling, mux),
- the four SPI words after each LDAC pulse: chip, bit count and value, which must be the next shape's,
- that the shapes come in order.

The expected orbits come from `stream.c` too, with the dark orbit it puts before a long beam jump: the list's last shape is far from its first, so a recording can catch one (until December 2026 the check took that for an error now and then).

It needs nothing connected: the pins are read back inside the RP2350. Result on the first board: `orbit 32000 ns, SPI done 9946 ns after the orbit starts`, `all as sent`.

Without the circle generator the ribbon's 74HCT541 buffers have no 5 V (it comes from the generator through J1), so nothing leaves J1; the Pico's own pins carry the 3.3 V signals.
