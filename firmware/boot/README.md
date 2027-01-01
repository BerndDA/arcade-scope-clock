# The boot loader

The clock and a game, [Super Mario Kart](../kart/README.md), [F-Zero](../fzero/README.md), [Super Mario World](../marioworld/README.md), [Wolfenstein 3D](../wolfenstein/README.md) or [Jack in the Dark](../jack/README.md), lie in the flash side by side, and the menu switches between them (its line GAMES; back by START or SELECT held for a second and a half, MENU, too, but in Mario World; in Wolfenstein and Jack in the Dark by QUIT in its menu). There is room for one game: the others come into the same place from [the USB stick](#from-the-usb-stick) or [the clock's server](../controller/README.md#files-from-a-server) when they are chosen. The clock [loads them itself](../controller/README.md#another-snes-game-into-the-flash), with a picture and in half the time; the loader does it if that fails. [Doom](../doom/README.md) needs the room of both, so the loader fetches it, and the clock again after QUIT GAME. The Wi-Fi chip's firmware is in the flash once, for all.

```
make flash     # once for a Pico: the loader, the Wi-Fi firmware, the clock. The settings stay
make build     # only build; TALK=1: it tells over USB what it loads
make check     # on the Mac: main.c and load.c with a simulated flash, stick and server, crashes and power cuts
```

After that, `make flash` in [../controller](../controller), [../kart](../kart), [../fzero](../fzero), [../marioworld](../marioworld), [../wolfenstein](../wolfenstein), [../jack](../jack) or [../doom](../doom) writes only that program, a game into the game's place. For the clock and the games it also keeps a copy in `server/firmware/` (not in git: the games have their ROMs in them), which `make serve` offers, a running one at once: what comes back after Doom is what was flashed last.

| From | Size | What |
| --- | --- | --- |
| 0x000000 | 92 KB | The loader (89 KB) with the partition table ([partitions.json](partitions.json)) |
| 0x017000 | 4 KB | Its record: what was loaded over the whole flash |
| 0x018000 | 228 KB | The Wi-Fi firmware (227 KB) |
| 0x051000 | 1724 KB | The clock (0.9 MB) |
| 0x200000 | 2016 KB | Kart, F-Zero, Mario World (1.8 to 1.9 MB with the game and its tracks or backgrounds), Wolfenstein (1.7 MB with its data) or Jack in the Dark (2.0 MB with its data) |
| 0x051000 | 3740 KB | Or Doom, over both (3.7 MB with its WAD) |
| 0x3F8000 | 16 KB | Free (Kart's best times until 2026-12-24; now on the server) |
| 0x3FC000 | 4 KB | The clock's settings, outside the partitions; then two unused sectors and a free one |

## From the USB stick

The stick on the SIDKick is asked first ([../sidkick](../sidkick/README.md#a-usb-stick)), then the gamepad, then the server; when one fails, the next. It needs no Wi-Fi, and unlike the gamepad it is there after a power cut, too. The Wi-Fi stays as the fallback: there is room for both.

- **Filling it:** `make stick STICK=/Volumes/NAME` in [../controller](../controller/README.md#from-a-usb-stick); `ONLY=games`: the programs.
- **Old programs:** the loader takes what the stick has. After `make flash` or `make image` the stick has the build before: after Doom the clock would be back as that. So fill it again.
- **How** ([src/stick.c](src/stick.c)): the clock's way to the SIDKick doesn't fit here (`sid_bus.c`, `stick.c`), so this is a short one of its own, without interrupts and queue. The SIDKick is started as the SNES' sound chip, which takes 0.1 s, or 1.3 s to find out that it can't. The DMA puts aside 0.4 s of what comes while the flash is written; what is lost is asked for again.
- **Tried** (2027-01-02): to Doom in 23.5 s from the command to its USB, the picture smooth; back in 17 s with neither the gamepad's card nor a server, so from the stick alone, no refill of the beam late. With a stick without programs both came over the Wi-Fi, the way back in 17 s, too.

## By name

No list of the games is kept anywhere: not in the loader, the clock, its server's script or the gamepad. A program is known by its target's name in CMake: `scope_jack` is JACK, 8 letters and digits at most. The SDK puts that name into every image, with the text of `pico_set_program_description()`, which people see (JACK IN THE DARK, 16 letters at most). [programs.h](../common/boot/programs.h) reads both, from the flash or a file.

| Where | How it knows |
| --- | --- |
| The clock's menu, GAMES, and `@jack` | the game in the flash, and all that is in the server's list ([shelf.c](../controller/src/system/shelf.c)) |
| The server | every `server/firmware/*.bin`, under its file's name ([serve.py](../controller/tools/serve.py)) |
| The loader | the name in the note; the server's list |
| What it keeps | under its name, too ([below](#what-a-game-keeps)) |

A program of up to 2016 KB goes into the game's place. A larger one takes the room of both, and only the loader can load it.

**A new game** is linked as if alone, without the Wi-Fi firmware (as [../jack/CMakeLists.txt](../jack/CMakeLists.txt)), with its target named `scope_...` and a description; its `make flash` is `make -C ../boot load N=2 BIN=...`, its way back `boot_into(BOOT_CLOCK)`. Nothing else has to be changed or flashed.

## What a game keeps

2 KB for each game, on the server and on the gamepad's card as `/state/<name>`: best times, records, saved games. The games have no Wi-Fi, so the clock fetches it, leaves it at the top of the RAM, which a restart keeps ([carry.h](../common/boot/carry.h)), and stores what comes back ([times.c](../controller/src/system/times.c)). A game builds [saves.c](../common/boot/saves.c) and calls `saves_begin()` and `saves_load()` at its start, `saves_frame()` each frame, and leaves when `saves_done()`; the clock needn't know that it keeps something. There are places for three: the one that starts, and two that couldn't be stored yet. Mario Kart, F-Zero and Mario World use it; Wolfenstein ([#22](https://github.com/BerndDA/arcade-scope-clock/issues/22), [#23](https://github.com/BerndDA/arcade-scope-clock/issues/23)) and Jack in the Dark ([#25](https://github.com/BerndDA/arcade-scope-clock/issues/25)) don't yet.

**Builds from before the names** (2026-12-29) go on working with this loader and clock: the SDK's name was in them already, the numbers they note after a crash mean "the game that lies there", and the three that keep something find it in their old places. The other way round it doesn't: this clock with the old loader starts itself again when the loader is needed, so flash the loader first.

## How it works

- **Choosing:** a program notes the next one in a register that a restart keeps (`boot_into()` in [../common/boot/boot.h](../common/boot/boot.h)) and restarts. The note counts once: after a power cut, or if a game hangs, the clock starts, or Doom while that is in the flash. If a game crashes, it starts again. The note has the program's name, and the game in the flash [tells its own](#by-name) (`boot_game()`). One that is there starts as it is, also if the server has a newer build of it. Without a program that starts, the Pico shows its USB drive.
- **Loading** ([src/load.c](src/load.c)): the loader runs from RAM, with the Wi-Fi and the server from the clock's settings. It erases nothing before it has the list with all it needs, for Doom also the clock for the way back. Then it writes the record, loads, and compares the SHA-256 of what is in the flash with the list's.
- **A power cut between two records:** the record's sector is erased before it is written anew. Until 2027-01-02 a cut in just that moment made the loader take a half-loaded program for the clock. Now a record that is right stays, and without one the program in the clock's place is known by its own name. The test found it with other random numbers; it runs with eight sets of them since.
- **Another game** (when the clock couldn't load it) goes into the game's place without the record, as the clock stays whole: its first 4 KB are written last, after the SHA-256 of all is right, the page it starts by at the very end. So a power cut or a reset meanwhile leaves no game there, and the clock starts; choosing a game loads it again. If it isn't done after 90 s, the clock starts and says why. After Doom only the clock comes back; a game is loaded again when it is chosen.
- **When it doesn't work:** no Wi-Fi, no server or no file within 45 s: the program that was there starts again, and the clock says why on its console. Once it has begun with Doom, or the way back, it tries until the server is back, also after a reset or a power cut; it then begins the file again. The rescue is USB, always.
- **From the gamepad:** the clock and Doom leave the pad's address in a register (`BOOT_FROM`) if its [SD card has the files](../controller/README.md#from-the-gamepad); the loader asks it after the stick, before the server. It has no Bluetooth, so it can't wake the pad itself: after a power cut in the middle of loading Doom, or the way back, only the server (or USB) helps.
- **The LED:** a slow blink, it looks for the Wi-Fi and the server; a fast one, it loads; two short flashes, it waits to try again.
- **The picture** ([src/show.c](src/show.c)): the program's name, a turning coin, a bar, and below it what the loader is doing: LOOKING FOR THE STICK, CONNECTING TO WIFI (a piece of the bar goes to and fro), LOADING (it fills), WAITING FOR THE SERVER. It is the clock's own [loading picture](../controller/README.md#another-snes-game-into-the-flash) with the clock's beam on core 1, its calibration and TUBE or SCOPE from the settings; all in RAM, so it goes on while core 0 writes the flash. The code that draws lines and letters (20 KB) doesn't fit beside the loader: the shapes, and each letter for the names, are drawn on the Mac at the build ([tools/pictures.c](tools/pictures.c)) and only put together and scaled here. `make build` stops if the loader grows over its 92 KB. No sound: the SID's bus would take 7 KB more. The clock's console says at its start if the beam was ever late.
- **Addresses:** the RP2350 maps the chosen program's place to the start of the flash, so all are linked to 0x10000000 as if they were alone. What lies outside they read through `XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE`; writing always goes by the place in the chip.
- **Writing the flash:** after `flash_range_erase()` and `flash_range_program()` the SDK sets the flash's reading up again with a routine the boot ROM left in its RAM. For a program started by this loader that routine holds zeros: one bit at a time at 1/256 of the clock, so all code in the flash runs some 300 times slower until the next restart (measured 2026-12-25; the clock and Doom hung after a changed setting). So a program puts the QMI's `timing`, `rcmd` and `rfmt` back itself, from RAM: `write_page()` in [settings.c](../controller/src/system/settings.c).
- **The Wi-Fi partition is in the table twice,** as an A/B pair over the same space, as in the SDK's own table: the boot ROM checks an image only if there are two to choose from, and the SDK's driver takes only a checked one. Without the second the radio doesn't start.
- **Bluetooth's patch** (7 KB) is still in each program: the SDK shares only the Wi-Fi firmware.
- **The Wi-Fi driver** is the clock's, without management frame protection ([../common/cyw43/no_mfp.cmake](../common/cyw43/no_mfp.cmake)): the first join fails less often ([numbers](../controller/README.md)).
- **No login:** the loader starts what the server gives it. Only for the home network.
- **Measured** (2026-12-24): from the menu to Kart 1 s, back about 2.5 s, the pad connected 1 to 3 s after that; the loader takes 5 to 10 ms of it. From the clock to Doom 26 s, back with both programs 24 s. With the server stopped for 8 s and then a reset, both while it loaded Doom, Doom still came up whole. Without the server Doom started again after 47 s, nothing erased. The other game by the loader (2026-12-25): 19 to 20 s from the menu, 33 s right after the clock's start, with the wait for the Wi-Fi. With the server gone for 8 s in the middle it came up whole, once 9 s after the break, once 47 s (why isn't known). With the server gone for good the clock was back 98 s after the choice, and the game loaded at the next one. By the clock (2026-12-27): 8 to 9 s; with the server switched off in the middle the loader took over and Kart ran 24 s after the choice. With the picture (2026-12-27): to Doom 29 to 30 s, back 24 to 26 s, no refill of the beam late on the way back (the way there isn't recorded). An interrupted load of Doom taken up again, the server cut off in the middle for 12 s: Doom ran 20 s after it was back.
