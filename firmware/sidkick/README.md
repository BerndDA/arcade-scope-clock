# The SIDKick pico as the SNES' sound chip

The SIDKick pico in the SID board's socket (an RP2350 with 2 MB of flash, the DAC version) keeps its own firmware, the SID, and gets a second one: the sound chip of the SNES, for Super Mario Kart ([../kart](../kart)). The clock switches between them over the SID's bus. State and what is open: [#19](https://github.com/BerndDA/arcade-scope-clock/issues/19).

**On the chip so far** (2026-12-24): the tryout firmware reads all writes of the clock's `@sidtest`, each once and in order, and the sound chip calculates the same as on the Mac: a second of its hardest sound in 0.85 s at 150 MHz; the DAC plays a tone. The second firmware is written, tested on the Mac, and runs from the RAM: in races on the clock none of 670,000 writes lost, core 1 busy 40 to 49 %, the sound never late. Loader and second firmware are in its flash, the game switches it over, and the clock's own firmware back to the SID, whose tunes and radio sound as before. Since 2026-12-25 its own firmware is 0.31 beta ([below](#its-own-firmware)): the switching works both ways with it, three times of three, no write lost. **Not yet tried:** `make unflash` on the chip.

| Where in the flash | What |
| --- | --- |
| `0x10000000` | The SIDKick's own firmware, as and where it was: it writes its settings to fixed places. Only its start address leads to the loader (three bytes), and its image block no longer to a second one (three more, [below](#updates-over-the-bus)) |
| `0x10100000` | Ours, up to 960 KB |
| `0x101F0000` | The loader ([src/loader.c](src/loader.c)), one sector |
| `0x101F1000`, `0x101F2000` | Two notes, a sector each: the SID is whole, ours is |
| `0x101F3000` | The updater ([src/updater.c](src/updater.c)), up to 52 KB |

All of it is on the chip, this loader (version 3) since 2027-01-02. On the clock then: SNES TUNES, a file from the stick, SID TUNES, `@sidkick own`, and from there SNES, MOD TUNES and the SID again. Not yet tried: what starts after ours hung (only in the emulator).

**Which one starts:** ours, at once, after power on and after any restart (loader version 3). It is the SID until the clock wants something else; then it only changes, without a restart. The SIDKick's own firmware starts:

- **if ours isn't whole**, for example after an update that was cut off;
- **if ours hung:** its watchdog starts the chip anew after 8 s, and the loader sees that in the chip's reason;
- **if the clock says `OWNS`**, by `@sidkick own` on its console, to compare the two. Until the power goes, or something asks for the SNES, a song or the stick.

After a restart the loader looks at the bus for 60 ms: `SNES` ours, `UPDT` the updater, `OWNS` its own. The clock starts the chip anew by `$FF`, `$FB` to `$D41F` (`$FC`, `$F9` only sets firmware 0.30 and 0.31 up anew, without the loader: found in their code). Ours doesn't obey these, only the word. The clock sends `$FC`, `$F9` too, as it did for ours from before it was the SID, but 5 ms later: right behind `$FF`, `$FB` they overtook them, and in 4 of 6 tries its own firmware set itself up anew and stayed the SID (2026-12-28). The games say `SNES` for 0.65 s at their start (`SID_BUS_SNES` in [sid_bus.c](../controller/src/sound/sid_bus.c); the clock's SNES TUNES by `sid_bus_snes`). Back: `$FC`, `$F9`.

**The protocol** is in [slink.h](../common/snes/slink.h), both ends of it, tested on the Mac (`make check` in [../common/snes](../common/snes)). Nothing comes back over the bus: a lost write is noticed by the count in the address, and everything is repeated within 11 s.

## The way back

A wire from the SIDKick's `A8/IO`, one of the two pads on its top (meant for a second SID's select, which the clock has no use for), to the clock's GP1: J4 pin 4 on the controller, or J5 pin 3 on the SID board. No resistor. Fitted and measured on 2026-12-25 with the tryout firmware: at 1 Mbaud 57,000 bytes, none wrong; 3 Mbaud arrives as well, but faster than the clock always reads it.

- **What it says:** every 20 ms 16 bytes ([sback.h](../common/snes/sback.h)): how long it has been up, how busy core 1 is, gaps in the writes, writes lost, sound late. [src/back.c](src/back.c) sends it by UART1; the clock's UART0 keeps two of them, so no interrupt is needed there.
- **What it is for:** the clock knows when our firmware is up instead of waiting 0.65 s, and after a lost write it repeats the sound RAM in 3 s instead of 11. In the clock's test, simulated: up in 77 ms instead of 660, writes lost made good in 1.4 s instead of 7. On the clock (2026-12-25): three times to the SNES and back, and Mario Kart, no write lost; the clock went on some 10 to 20 ms after our firmware listened. Mario Kart starts the chip a second time after power on only if it hears nothing.
- **Without the wire** all goes as before.
- **Neither drives the other without power:** the SIDKick sends only while it sees the clock's PHI2; the clock's pin is always an input. Its pull-up has to be there before PHI2 runs: the SIDKick's own firmware takes a low on `A8` for a second SID's select. A program for the clock from before the wire has no pull-up: Doom's sound was garbled with one (2026-12-25).
- **Not in the SID mode:** its own firmware says nothing there; that needs its source, and 0.31's isn't published.

## Updates over the bus

New firmware without USB and boot mode: the clock sends it over the SID's bus, the SIDKick answers over the wire back ([#27](https://github.com/BerndDA/arcade-scope-clock/issues/27)). **So far** both are on the chip (2027-01-01): the new loader switches between SID and SNES as before, three times of three. The updater over the clock: the first call was answered, all checksums right, and a sector of ours changed and changed back, 0.6 s each; then the SNES played, no write lost. The SIDKick's own firmware to 0.30 and back to 0.31: 23 sectors, 5.4 and 4.2 s, the settings unchanged. Three packets had to be said again: about one write in 100,000 was lost, because the clock's code for it ran from the flash (`bus_write` in [sid_bus.c](../controller/src/sound/sid_bus.c); it is in the RAM now: none lost in 800 packets, 3.3 million writes).

- **How to, without USB:** `make server` puts our firmware, tested, where the clock's server has it; then SIDKICK in the clock's menu, SETTINGS ([the clock's end](../controller/README.md#new-firmware-for-the-sidkick)).
- **Or from the Mac:** `make update`, with the clock on USB ([tools/bus.py](tools/bus.py); [the clock's end](../controller/README.md#new-firmware-for-the-sidkick)). That is our firmware; `make update-sid` is the SIDKick's own. `make look` only compares and writes nothing.
- **The SIDKick's own firmware:** its settings stay as it saved them (the same place and layout in 0.30 and 0.31), or with `DEFAULTS=1` the file's. It is replaced only if it is one we know, 0.30 or 0.31, or what a cut-off update left; otherwise nothing is written. From 0.30 to 0.31: 23 sectors, 92 KB. Until it is whole again only ours starts.
- **How it starts:** as the SNES does, only the word is `UPDT`. It starts the chip anew when told, or after 10 s without a packet.
- **How it goes:** a sector of 4 KB at a time into the RAM, its checksum compared, written, read again, answered. The updater tells the checksum of each sector, so only what differs is sent (from 0.30 to 0.31: 24 sectors) and the SIDKick's settings can stay. The protocol: [sload.h](../common/snes/sload.h); the rules, without hardware: [src/update.c](src/update.c).
- **Nothing half written starts:** before anything changes, the part's note is erased, and written again when all is there. Without ours its own firmware starts, without its own ours, without both the updater, also after power on; then the update is done once more.
- **What is left to USB:** the first sector, which the boot ROM needs. While it is replaced (only with another version of the SID) the power must stay, else the chip comes up in its boot mode, and `make flash` goes on. In the test that is 2 of 406 steps. For this its image block points to itself: as released it points to a second one at the firmware's end, and the boot ROM would have found nothing while that was being replaced.
- **What it can't write:** loader, notes and updater, and a first sector that doesn't lead to the loader. So a new loader or updater needs `make flash`.
- **The LED** ([src/pulse.c](src/pulse.c)), from the updater's first moment: blue, breathing, while it waits; orange, like a heart, while it writes: don't switch off; green for 0.7 s when all is whole; red, blinking, when something failed. Core 1 does it, because core 0 stands still while a sector is erased.

## Its parts

[src/bus.pio](src/bus.pio) looks at the bus once each PHI2 cycle and hands over what comes with CS# low; [src/bus.c](src/bus.c) gives each write its time. [src/dac.c](src/dac.c) plays 32,000 stereo samples a second. [src/player.c](src/player.c) makes samples of the writes, each heard 4 ms after it came, so that their distances stay; [src/main.c](src/main.c) has it on core 1, bus and USB on core 0 (from the flash the host for [a stick](#a-usb-stick), from the RAM the keys of `make run`). It is silent when no write comes for 0.3 s, and when what comes isn't our protocol but a SID's notes. Both sides play the same, half left, half right, until `m` (from the RAM): only one may be connected. The RGB LED glows with the music, calmer than the SID firmware's ([src/glow.c](src/glow.c)): it wanders through the colours of the SNES' buttons, 12 s each, and swells with the sound over about a second, at most 40 of 255; dark in silence. The PIO sends it ([src/led.c](src/led.c)), so no interrupt waits. Pins: [src/pins.h](src/pins.h), found on the chip. `player.c` also runs in the clock's viewer page, as WebAssembly: after a change, `make` in [../../simulator/wasm](../../simulator/wasm). **Not those of the published source**, which is for another board: it has an output where this one has PHI2.

## Commands

| Command | What |
| --- | --- |
| `make loader` | To `build/`: `start.bin` (the first 4 KB with the new start address), `loader.bin`, and `original.bin` (the first 4 KB as they were). Nothing is sent |
| `make image` | `build/flash.bin`: the whole flash as it shall be, its own firmware, ours, the loader, the notes and the updater. Nothing is sent |
| `make check-loader` | The loader's code in an emulated processor ([test/loader.py](test/loader.py)): which firmware starts in which case, pins and clocks left as they were; the DAC mode's loudness; the updater's rules with the power cut off at each step ([test/update.py](test/update.py)); and `flash.py` against a file, cut off at each write. Its parts run side by side, 20 s |
| `make flash` | Ours, the loader and the updater into the flash, the SIDKick in its boot mode ([tools/flash.py](tools/flash.py)). It writes only if the flash is as expected, the start address last, and reads all again. Only the SIDKick's settings (`0x3000`, which it saves itself) may be others: they stay. `SKPICO=0.30`: with its own firmware as it came |
| `make server` | Ours for the clock's server (`server/sidkick.bin`), after the tests: SIDKICK in the clock's menu takes it from there |
| `make update` | Ours over the SID's bus, by the clock on USB, after the tests; only what differs |
| `make update-sid` | The SIDKick's own the same way, 0.31 beta or with `SKPICO=0.30` that; `DEFAULTS=1`: with the file's settings. Keep its USB at hand for the first sector ([above](#updates-over-the-bus)) |
| `make look` | Asks the updater the same way what differs; writes nothing |
| `make unflash` | Out again: only its own firmware left, 0.31 beta or with `SKPICO=0.30` the flash as in the backup |
| `make tryout` | Loads [src/tryout.c](src/tryout.c) into the SIDKick's RAM (in its boot mode) and starts it; its flash stays untouched, and switched off and on it is the SID again. Over USB, a letter each: `d` and `p` the pins, `w` the bus' writes, `t` a tone on the DAC, `s` the sound chip's speed, `a` and `A` the way back at 1 and 3 Mbaud (the clock: `@sidline`), `5` 1 kHz on `A5/A6`, to find a wire on the wrong pad, `b` back to the boot mode |
| `make run` | Loads the sound chip into the RAM and starts it, the flash untouched as well; if one from the RAM is running, it is sent to the boot mode first (the one in the flash has no USB to the Mac). Over USB: `s` writes, losses, load, loudest sample since the last `s`; `m` one side or two; `+` `-` the volume; `b`; `?`. From the RAM it ignores the clock's call back to the SID: it would be gone |
| `make sidtest` | Is it fast enough for the SID beside ours ([#33](https://github.com/BerndDA/arcade-scope-clock/issues/33))? Loads [src/sidtest.c](src/sidtest.c) into the RAM, the flash untouched: the SID of our [fork](../sidkick-pico/README.md) behind [sidchip.h](src/sidchip.h). `tools/sidtest.py FILE.reg ...` times pieces of tunes at any clock, its tables in the RAM or the flash, and compares the samples with the Mac's; `--say "l 1 4"`: live, what the clock plays. [test/sidtest.py](test/sidtest.py): the same code in an emulated processor, without the SIDKick |
| `make stick-file TO=/Volumes/NAME` | A test file, `SCOPE.BIN`, 1 MB, onto the stick, and its checksum (the clock: `@stick SCOPE.BIN`) |
| `make check-stick` | Both ends on the Mac, the stick an image: whole files, also with bytes lost or wrong on the wire; no file, no FAT; writing: in place, nothing elsewhere, and the Mac finds the file system whole |
| `make check-tracker` | [Songs and samples](#songs-and-samples); part of `make check` and `make update` |
| `make check` | The game in our console, the clock's end ([../kart/src/sound_snes.c](../kart/src/sound_snes.c)), the bus with its times and `player.c`, beside a chip told directly; `WAV=1`: to be heard, `build/player.wav`. The LED's colours: never a flash, dark in silence, also at the constant level a SID rests at (until 2027-01-02 it glowed dimly there); the updater's: at most three flashes a second. And the checksum the tryout's `s` must report |

[tools/image.py](tools/image.py) checks the backup first: the right firmware, nothing in the upper half, no hash or signature over the start address.

## A USB stick

Files for the clock from a stick, without the Mac. Our SNES firmware reads it, beside the sound: the SIDKick's own USB is the host there. The clock's SNES TUNES asks it for its songs ([how](../controller/README.md#from-a-usb-stick)), and `@stick NAME` gets any file and says how long it took.

**On the clock** (2027-01-02, a Samsung stick of 128 GB): 1 MB arrives whole, its checksum right, no packet lost, in 3.6 s at 3 Mbaud (292 KB/s) and in 10.6 s at 1 Mbaud (98 KB/s). The wire is the limit. What it can do ([src/fast.c](src/fast.c) gives the UART 150 MHz instead of 48, `@stick BAUD NAME`): 394 KB/s at 4 Mbaud, 490 at 5, 588 at 6, 727 at 7.5, 10 times 1 MB each at the last two without an error; at 9.4, the most, nothing comes through. It stays at 3: the large files go into the clock's flash, which takes about 270 KB/s, and for the small ones in the RAM it would save 0.2 s, but need rings twice as large. SNES TUNES with this firmware: a minute, no write lost, the sound never late, core 1 busy 37 to 55 %. SNES TUNES plays its songs from the stick, without the server. Not yet tried: a file while the SNES plays, and the games with its sound.

- **TinyUSB 0.22.0**, not the SDK's 0.18: `make` fetches it into `build/tinyusb`, for this program alone. The older host driver for this chip reads a stick through the "interrupt" endpoints, one packet of 64 bytes a millisecond: 62 KB/s at either baud rate. FatFs is still the SDK's.
- **The start:** the first byte comes after 2.6 s when the SIDKick is the SID before. 2.06 s of that is the stick itself: with the SIDKick it starts anew, and so long this one takes until it says that it is ready. About 0.3 s are the driver's waits, mostly those USB prescribes. While our firmware runs on, the next file begins after 0.02 s. After the stick was filled on the Mac the same one took 3.7 s, every time (why isn't known), and the clock had given up at 3.5. So the firmware says whether there is no stick, then the clock gives up after 2.5 s, or one that isn't ready, then it waits up to 12 s.
- **Wiring:** a USB-C socket, D+, D− and GND to the SIDKick, VBUS to the SID board's JP4 **pin 3**. The jumper stays on 1–2, so the stick's 5 V comes from the SID board's USB-C (J6) through its own fuse, and nothing of it from the power board. Never a charger in the new socket.
- **J6 out before the clock goes off:** a stick with power feeds the switched-off SIDKick through D+.
- **The stick:** FAT32 with an MBR, not exFAT or GPT.
- **It writes** only what the clock keeps, in `scope-clock/state` ([why two slots](../controller/README.md#from-a-usb-stick)): a file is made once, at its full size; after that only its own sectors and its line in the folder change. Everything else on the stick is only read, unless the clock [fills it](../controller/README.md#from-a-usb-stick): then whole files come in parts into `scope-clock/new.tmp`, and get their name when they are complete and right (`SFILE_PART` in [sfile.h](../common/snes/sfile.h)).
- **How it goes:** [sfile.h](../common/snes/sfile.h). The clock asks over the SID's bus, from any place in the file on, and the file comes over the wire back in packets of 1 KB with checksums; if one is missing the clock asks again from there. Core 0 reads 8 KB at a time ([src/stick/stick.c](src/stick/stick.c)), the DMA sends; core 1 has the sound and picks the requests out of the writes. Meanwhile the wire says nothing of [the SNES firmware's state](#the-way-back). The clock's end is [stick.c](../controller/src/sound/stick.c).

## Songs and samples

Besides the SNES' sound our firmware plays two other things, for the clock's [MOD TUNES](../controller/README.md#mod-tunes) and its sampled sound. Both are requests like those for a file ([sfile.h](../common/snes/sfile.h)); the wire back says that the firmware has them.

- **Trackers' songs** (`SFILE_SONG`, [src/tracker.c](src/tracker.c)): core 0 reads the file into 240 KB of the RAM, core 1 mixes it with [../common/mod](../common/mod/README.md), 512 samples ahead instead of 128. The request is complete, song, volume, pause and LED, and the same song again only changes how it sounds; so a lost one doesn't matter. Every 20 ms the clock gets what the picture shows, how busy core 1 is and how often the sound was late.
- **Samples by the bus** (`SFILE_DAC`, `dac_run` in [src/player.c](src/player.c)): each write to `$08`-`$0F` is a sample of 11 bits, at any rate. They go straight into the DAC's ring and are heard 10 ms later. The two chips' clocks are never quite the same: the DAC's divider follows by steps of 73 ppm, by how many samples are waiting, so each sample is played once and none is made up. Below 32,000 a second (Doom, Wolfenstein, Jack in the Dark) the DAC runs at 2, 3 or 4 times the rate, with even steps in between: so the 10 ms stay (at 11,025 they would be 40), and the DAC isn't run slower than it is made for. Its own firmware's DAC mode takes 8 bits and holds each until the next write.

- **The volume** of all it plays, the SNES' sound, too, is its own: in 16 bits right before the DAC, by 15 even steps, gliding over 8 ms. One write to `$D41F` says it, which fits between any others (`SLINK_LOUD` in [slink.h](../common/snes/slink.h)). The wire back says what it has, so the clock repeats a lost one within about 20 ms, and it knows an older firmware, which has no volume: then who sends scales, as before. As the SID it is its own firmware's volume.

`make check-tracker` has both with the bus and the DAC simulated: three songs, the same as the player's own output to half a step of 16 bits, at half volume to one; samples for 90 s, each once, with the clocks up to 120 ppm apart, requests in between, a pause, noise on the bus, and both ways out.

For 2 s after a request the LED shows the stick, otherwise the music:

| LED | |
| --- | --- |
| blue | no stick |
| violet | something is plugged in but doesn't say what it is; if it stays: D+ and D− swapped, or a bad contact |
| green | a stick it can read |
| yellow | a file is on its way |
| red, flashing | 2 the stick doesn't answer, 3 no FAT |

## Its own firmware

0.31 beta (`SKpico_v0.31b`, 2026-10-24): the DAC with 32 bits, better and faster filters. Its source isn't published either, and we don't need it: only the start address in the finished file is changed, as before, and one mistake made good (below). The file is `U64_C64U/UF2/SKpico2350_DAC_RGB.uf2` of [the release's zip](https://github.com/frntc/SIDKick-pico/releases/tag/SKpico_v0.31b), to be put to `build/sidkick/SKpico2350_DAC_RGB-0.31b-U64.uf2` (not in the repo).

- **The right one of 56:** the same file of 0.30 is what the chip came with, all but the settings; no other is. The name in the code (`UDAC64`) is the same for other boards, so [tools/version.py](tools/version.py) takes only the file with the known checksum. A newer version: compare as before, then add its checksum there.
- **Its DAC mode is silent as released:** the sound has 32 bits now, but the DAC mode (the web radio, VIDEO's sound, samples) still makes 16-bit samples, `(x - 128) << 7`, 90 dB too quiet. [tools/version.py](tools/version.py) makes that `<< 22` in its three places, as loud as 0.30; [test/dac.py](test/dac.py) runs the firmware's own code with all 256 values in an emulated processor, 0.30 and 0.31 before and after. A later version may have it right: look first.
- **Its LED can be off:** config byte 51 (0 dark, 1 its colours, 2 and 3 one colour), read by its sound loop itself, so it works at once and without `$FE`. `$D41E` chooses 64 config bytes at a time, not one; only 224 + n starts at byte n, up to 31, so the clock writes 31 to 50 as they are and then 51 (`send_led` in [sid_bus.c](../controller/src/sound/sid_bus.c)). [test/led.py](test/led.py) runs that through the firmware's own code.
- **What the clock needs is the same** in the code of both: the commands to `$D41F` (`$FF`, `$FB`; `$FC`, `$F9` to `$FB`), the settings' place and layout, their defaults.
- **Its settings were the defaults** when 0.31 came, its sector empty; it has saved its own there since. On 2027-01-01 they were those of the backup in all that is known of them, 7 and 11 among them: so these seem to be its defaults on this board, not the published source's 3 and 12. What follows here was written before. The chip came with 6581 and with bus timings of its own (7 and 11, the defaults are 3 and 12), which are in the backup: should it misread the bus, those can be tried, but with care: since 0.31 with the defaults the web radio crackles less on high tones (by ear, 2026-12-25). Why isn't known: the timings, or the DAC's other data clock in 0.31 (samples skipped or repeated less often). To find out: 7 and 11 in 0.31.
- **Back to 0.30:** `make flash SKPICO=0.30`, boot mode as always. While one version replaces the other the first sector is empty: cut off there, the chip comes up in its boot mode, and the same command goes on.

## Is there time for the SID?

One firmware instead of two ([#33](https://github.com/BerndDA/arcade-scope-clock/issues/33)) needs the SID of [our fork](../sidkick-pico/README.md) beside ours. Measured on the chip from its RAM (`make sidtest`, 2027-01-02), on both models, one SID, core 0 doing the rest:

| clk_sys | steps of 4 cycles | of 5 | of 8 |
| --- | --- | --- | --- |
| 150 MHz (ours today) | 165 % of the time, 183 at most | | 101 %, 113 at most |
| 200 MHz | 124 %, 137 | | 76 %, 85 |
| 300 MHz, 1.30 V (as its own firmware) | 84 %, 94 | 73 %, 82 | 52 %, 56 |

(On average, then the worst tune. Steps of 4 and 5 at 300 MHz: 35 tunes; the rest: four each. 300 MHz with `-O3`, which saves 3 %.)

- **So 300 MHz, and only there.** Steps of 5 leave a fifth of the core at worst. A step costs about the same however long it is (850 to 1000 cycles), so after a delay longer steps catch up.
- **The combined waveforms' tables stay in the flash** (60 KB): no difference in time, also with tunes that use them all the while. They were read where its own 0.31 has the same ones.
- **The samples are the Mac's:** the sums of each 10 ms are equal.
- **RAM:** about 50 KB for the SID, 8 of it a table that can be calculated. All in one firmware: 481 of 520 KB, 240 of them the room for a tracker's song. The SNES' sound RAM (64 KB) is the end of that room, as the two never sound together.
- **Live**, SID TUNES on the clock: no write lost, no sample late, at most 24 us behind.

## The SID in our firmware

Our firmware is the SID, too ([#33](https://github.com/BerndDA/arcade-scope-clock/issues/33)): [src/sidplay.c](src/sidplay.c) gives the bus' writes to the SID at their cycle, 0.4 ms later, on core 1, where the SNES' sound is otherwise. It is one of the two at a time. **In the flash** since 2027-01-02, beside 0.31. Ours is it [from power on](#the-sidkick-pico-as-the-snes-sound-chip).

- **The clock needn't know.** It says what starts the other firmware when there are two (`SNES` to `$19`-`$1C`; `$FC`, `$F9` to `$1F`), and ours only changes what it is. Also for its model, volume, LED and 8-bit samples the SID mode obeys the commands of the SIDKick's own firmware, as far as the clock uses them. `UPDT` starts the chip anew, for the loader.
- **On the clock:** SID TUNES and SNES TUNES in turn, also faster than they start, and web radio by the 8-bit samples: no write lost, no sample late; core 1 busy 63 to 76 % as the SID, 20 to 60 % as the SNES.
- **With the stick:** 1 MB in 3.5 s at 3 Mbaud, as before; SNES TUNES, MOD TUNES, web radio in 11 bits and SID TUNES in turn, their files from the stick.
- **300 MHz and 1.30 V** from the start, for all it does ([src/fast.c](src/fast.c)); the bus is looked at as long after PHI2's edge as before.
- **Left out** of its own firmware: a second SID, FM, digi detection, the config tool, paddles, reading registers.
- `make check-sid`: a tune beside the SID told directly, and the clock's commands, on the Mac.

## Backup and boot mode

The whole flash as it came (SKpico 0.30, whose source isn't published) is in `build/sidkick/sidkick-original.bin`, not in the repo. **Boot mode:** the BOOT jumper on when the SID board gets its power, the SIDKick on USB (its 5 V pin stays open); afterwards jumper off, power off and on. Without the jumper only from a program in the RAM (`python3 tools/boot.py`): ours in the flash has no USB to the Mac, and the clock doesn't send the command yet (`SLINK_BOOT`). Back with `picotool reboot --ser FE07A113D0193951`. It is in the chip's ROM, so no firmware can lock it. The SID firmware itself doesn't use USB.

Always name the chip to picotool, since the clock is a Pico, too, and never `-f`: `picotool load -v build/sidkick/sidkick-original.bin -t bin -o 0x10000000 --ser FE07A113D0193951` writes everything back.
