# The boot loader

The clock and a game, [Super Mario Kart](../kart/README.md), [F-Zero](../fzero/README.md) or [Super Mario World](../marioworld/README.md), lie in the flash side by side, and the menu switches between them (its line SNES; START or SELECT held for a second and a half in the game, MENU, too, but in Mario World). There is room for one of the three games: the others come into the same place from [the clock's server](../controller/README.md#files-from-a-server) when they are chosen. The clock [loads them itself](../controller/README.md#another-snes-game-into-the-flash), with a picture and in half the time; the loader does it if that fails. [Doom](../doom/README.md) needs the room of both, so it comes from the server, too, when DOOM is chosen in the menu, and the clock and Kart again after QUIT GAME. The Wi-Fi chip's firmware is in the flash once, for all.

```
make flash     # once for a Pico: the loader, the Wi-Fi firmware, the clock. The settings stay
make build     # only build; TALK=1: it tells over USB what it loads
```

After that, `make flash` in [../controller](../controller), [../kart](../kart), [../fzero](../fzero), [../marioworld](../marioworld) or [../doom](../doom) writes only that program, a game into Kart's place. For the clock and the games it also keeps a copy in `server/firmware/` (not in git: the games have their ROMs in them), which `make serve` offers, a running one at once: what comes back after Doom is what was flashed last.

| From | Size | What |
| --- | --- | --- |
| 0x000000 | 92 KB | The loader (76 KB) with the partition table ([partitions.json](partitions.json)) |
| 0x017000 | 4 KB | Its record: what lies in the flash |
| 0x018000 | 228 KB | The Wi-Fi firmware (227 KB) |
| 0x051000 | 1724 KB | The clock (0.9 MB) |
| 0x200000 | 2016 KB | Kart, F-Zero or Mario World (1.8 to 1.9 MB with the game and its tracks or backgrounds) |
| 0x051000 | 3740 KB | Or Doom, over both (3.7 MB with its WAD) |
| 0x3F8000 | 16 KB | Free (Kart's best times until 2026-12-24; now on the server) |
| 0x3FC000 | 4 KB | The clock's settings, outside the partitions; then two unused sectors and a free one |

- **Choosing:** a program notes the next one in a register that a restart keeps (`boot_into()` in [../common/boot/boot.h](../common/boot/boot.h)) and restarts. The note counts once: after a power cut, or if a game hangs, the clock starts, or Doom while that is in the flash. If a game crashes, it starts again. Which game is in Kart's place tells its cartridge's title in the flash (`boot_game()`). One that is there starts as it is, also if the server has a newer build of it. Without a program that starts, the Pico shows its USB drive.
- **Loading** ([src/load.c](src/load.c)): the loader runs from RAM, with the Wi-Fi and the server from the clock's settings. It erases nothing before it has the server's list with all it needs, for Doom also the clock for the way back. Then it writes the record, loads, and compares the SHA-256 of what is in the flash with the list's.
- **Another game** (when the clock couldn't load it) goes into Kart's place without the record, as the clock stays whole: its first 4 KB are written last, after the SHA-256 of all is right, the page it starts by at the very end. So a power cut or a reset meanwhile leaves no game there, and the clock starts; choosing a game loads it again. If it isn't done after 90 s, the clock starts and says why. After Doom, Kart comes back, not the others.
- **When it doesn't work:** no Wi-Fi, no server or no file within 45 s: the program that was there starts again, and the clock says why on its console. Once it has begun with Doom, or the way back, it tries until the server is back, also after a reset or a power cut; it then begins the file again. The rescue is USB, always.
- **The LED:** a slow blink, it looks for the Wi-Fi and the server; a fast one, it loads; two short flashes, it waits to try again. The beam is dark meanwhile.
- **Addresses:** the RP2350 maps the chosen program's place to the start of the flash, so all are linked to 0x10000000 as if they were alone. What lies outside they read through `XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE`; writing always goes by the place in the chip.
- **Writing the flash:** after `flash_range_erase()` and `flash_range_program()` the SDK sets the flash's reading up again with a routine the boot ROM left in its RAM. For a program started by this loader that routine holds zeros: one bit at a time at 1/256 of the clock, so all code in the flash runs some 300 times slower until the next restart (measured 2026-12-25; the clock and Doom hung after a changed setting). So a program puts the QMI's `timing`, `rcmd` and `rfmt` back itself, from RAM: `write_page()` in [settings.c](../controller/src/system/settings.c).
- **The Wi-Fi partition is in the table twice,** as an A/B pair over the same space, as in the SDK's own table: the boot ROM checks an image only if there are two to choose from, and the SDK's driver takes only a checked one. Without the second the radio doesn't start.
- **Bluetooth's patch** (7 KB) is still in each program: the SDK shares only the Wi-Fi firmware.
- **No login:** the loader starts what the server gives it. Only for the home network.
- **Measured** (2026-12-24): from the menu to Kart 1 s, back about 2.5 s, the pad connected 1 to 3 s after that; the loader takes 5 to 10 ms of it. From the clock to Doom 26 s, back with both programs 24 s. With the server stopped for 8 s and then a reset, both while it loaded Doom, Doom still came up whole. Without the server Doom started again after 47 s, nothing erased. The other game by the loader (2026-12-25): 19 to 20 s from the menu, 33 s right after the clock's start, with the wait for the Wi-Fi. With the server gone for 8 s in the middle it came up whole, once 9 s after the break, once 47 s (why isn't known). With the server gone for good the clock was back 98 s after the choice, and the game loaded at the next one. By the clock (2026-12-27): 8 to 9 s; with the server switched off in the middle the loader took over and Kart ran 24 s after the choice.
