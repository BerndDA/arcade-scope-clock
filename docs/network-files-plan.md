# Plan: files and firmwares from a server

Status 2026-12-24: discussed with the owner, nothing built or tested. Written in a cloud session without the Mac, the clock or the builds: numbers marked "guess" have to be measured.

## Goal

- Tunes, comics, games and ROMs come from a server in the home network when they are chosen, not from the flash.
- Switch between the clock, Mario Kart and Doom from a menu, without `make flash` on the Mac.
- No new hardware.

## Decisions

- **Into RAM, not into the flash,** wherever a file fits. No automatic cache in the flash.
- **HTTP for everything,** if the loader with TCP fits beside Doom; otherwise TFTP for the loader alone. The clock has a small HTTP client already (`controller/src/sound/radio.c`). A script writes an index file, because the menu needs a list.
- **The file area in the flash stays, but smaller,** for favourites the owner puts there with `make put`; they play without the server. The menu shows them together with the server's.
- **Clock and Kart lie in the flash side by side,** a bootloader only chooses. Doom needs nearly the whole flash, so it is loaded from the server each time, and the clock and Kart after it. The favourites have to come back then, too.
- **The CYW43 blob once, in a fixed slot** (231 KB; the SDK's `pico_use_wifi_firmware_partition`), shared by all firmwares and the loader, never overwritten.

## What goes where

A mode has 116 KB of shared RAM, and 106 KB more are free ([controller README](../firmware/controller/README.md#the-modes-shared-ram)): 222 KB for a mode with its file. Check with `make build`.

| File | Mode uses | Left | Place |
| --- | --- | --- | --- |
| Comics, 1 to 4 KB each (sent one by one, not as today's pack) | little | plenty | RAM |
| SID tunes, up to about 64 KB | the C64 emulator | enough | RAM, the next one ahead |
| C64 games: a state with 64 KB; FROGGER 83 KB with the ROMs | up to 114 KB | 108 KB | RAM, the state straight into the emulator |
| Vectrex, usually up to 32 KB | 83 KB | 139 KB | RAM |
| SNES songs, about 66 KB as one `.spc` (an album is too large) | 116 KB | 106 KB | RAM |
| Game Boy up to 128 KB | 75 KB | 147 KB | RAM |
| Game Boy 256 KB to 1 MB | 75 KB | too little | one slot in the flash, written only when another one is chosen |
| Doom, about 4 MB | | | flash, at each switch |

Writing the flash makes the beam dark for about 50 ms per 4 KB, so only behind a "LOADING" card.

## Steps

Each is useful by itself.

1. **Server and index; SID tunes and comics into RAM.** No bootloader needed. The server's address as a setting. Without the server: a short message, and the favourites.
2. **The other small files into RAM:** C64 games, Vectrex, SNES songs, Game Boy up to 128 KB. The scenes take a pointer from `store_data()` today; it has to be able to point into RAM, and a restart of a game must not need what was overwritten. Then the slot for large Game Boy games.
3. **Bootloader, clock and Kart side by side.** The blob's slot, new link addresses, the choice in the menus, the way back.
4. **Doom from the server.** The loader runs from RAM. It checks that the server and the whole image are there before it erases anything, checks the SHA-256 before the start, and begins again after a power cut. USB flashing stays as the rescue.

## The flash today

| Firmware | Place |
| --- | --- |
| Clock | program 0.95 MB from 0; files 0x150000 to 0x3FC000 (`src/system/files.h`) |
| Kart | program 0.6 MB from 0; ROM at 0x100000, tracks at 0x190000 (0.3 MB); best times 0x3F8000 to 0x3FC000, inside the clock's file area |
| Doom | program from 0; WAD from 0xDA000, may reach to 0x3FC000 |
| All | settings (with the Wi-Fi password) and the pad's pairing from 0x3FC000 on: every firmware leaves them alone, and so must the loader |

- Clock and Kart are both linked to address 0, so at least one has to move. The file area shrinks to roughly 1.5 MB (guess), and Kart's best times need a place of their own.
- `make flash`, `make backup` and `make restore` must not harm the loader or the blob.
- Doom has about 2 KB of RAM left: it can only leave a note (the watchdog's scratch registers; 0 to 3 are used for crashes, 4 to 7 are the bootrom's) and restart.
- The Kart image has the ROM in it: only on the home server, never in the repo.
- HTTP without a login: anyone in the home network can read the files or pose as the server.

## To measure first, on the Mac

- `make ls` in `firmware/controller`: how much the files take now.
- `make build` there: the RAM really free per mode.
- `make wad` in `firmware/doom`, then `ls -l build/scope_doom.bin ../../build/doom/wad/flash.bin`: Doom's room for the loader. Loader: 60 to 100 KB (guess), without the blob. The songs (201 KB) could be thinned.
- The speed of an HTTP fetch into RAM with the pad connected.

## Open

- What runs the server: a NAS, a Raspberry Pi or the Mac (which must not sleep then)?
- Which files stay in the flash as favourites?

## Looked at and put aside

- **SD card at the clock:** GP0, GP1, GP9 and GP13 are free (J5 on the SID board): enough for SPI by PIO. The owner has no reader yet. The same pins take an SPI flash module (W25Q128). Still possible if the clock must work without a server.
- **SD card in the ODROID-GO:** over BLE slow, over its own Wi-Fi the clock would lose the home network, and the pad's firmware grows.
- **Bluetooth Classic:** a second Bluetooth stack on the pad, no smaller loader.
