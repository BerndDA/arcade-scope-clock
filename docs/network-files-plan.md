# Plan: files and firmwares from a server

Status 2026-12-24: SID TUNES plays from the server ([controller README](../firmware/controller/README.md#files-from-a-server)); the comics are next. Numbers marked "guess" have to be measured.

## Goal

- Tunes, comics, games and ROMs come from a server in the home network when they are chosen, not from the flash.
- Switch between the clock, Mario Kart and Doom from a menu, without `make flash` on the Mac.
- No new hardware.

## Decisions

- **Into RAM, not into the flash,** wherever a file fits. No automatic cache in the flash.
- **HTTP for everything,** if the loader with TCP fits beside Doom; otherwise TFTP for the loader alone. The clock has a small HTTP client already (`controller/src/sound/radio.c`). A script writes an index file, because the menu needs a list.
- **No files in the flash in the end** (the owner, 2026-12-24; before, favourites were to stay): once every kind comes from the server, the file area goes, but for a slot for a large Game Boy game. Without the server the clock has its faces, its own games and the radio. Until then each kind plays from the flash as long as it isn't moved.
- **Clock and Kart lie in the flash side by side,** a bootloader only chooses. Doom needs nearly the whole flash, so it is loaded from the server each time, and the clock and Kart after it.
- **The CYW43 blob once, in a fixed slot** (231 KB; the SDK's `pico_use_wifi_firmware_partition`), shared by all firmwares and the loader, never overwritten.

## What goes where

A mode has 151 KB of shared RAM, and about 65 KB more are free ([controller README](../firmware/controller/README.md#the-modes-shared-ram)): 216 KB for a mode with its file. Check with `make build`.

| File | Mode uses | Left | Place |
| --- | --- | --- | --- |
| Comics, 1 to 4 KB each (sent one by one, not as today's pack) | little | plenty | RAM |
| SID tunes, up to about 64 KB | the C64 emulator | enough | RAM, the next one ahead |
| C64 games: a state with 64 KB; FROGGER 83 KB with the ROMs | up to 114 KB | 105 KB | RAM, the state straight into the emulator |
| Vectrex, usually up to 32 KB | 83 KB | 136 KB | RAM |
| SNES songs, about 66 KB as one `.spc` (an album is too large) | 116 KB | 103 KB | RAM |
| Game Boy up to 128 KB | 75 KB | 144 KB | RAM |
| Game Boy 256 KB to 1 MB | 75 KB | too little | one slot in the flash, written only when another one is chosen |
| Doom, about 4 MB | | | flash, at each switch |

Writing the flash makes the beam dark for about 50 ms per 4 KB, so only behind a "LOADING" card.

## Steps

Each is useful by itself.

1. **Server and index; SID tunes and comics into RAM.** No bootloader needed. The server's address as a setting. Without the server: a short message, and it tries again. **SID TUNES: done.**
2. **The other small files into RAM:** C64 games, Vectrex, SNES songs, Game Boy up to 128 KB. The scenes take a pointer from `store_data()` today; it has to be able to point into RAM, and a restart of a game must not need what was overwritten. Then the slot for large Game Boy games.
3. **Bootloader, clock and Kart side by side.** The blob's slot, new link addresses, the choice in the menus, the way back.
4. **Doom from the server.** The loader runs from RAM. It checks that the server and the whole image are there before it erases anything, checks the SHA-256 before the start, and begins again after a power cut. USB flashing stays as the rescue.

## The flash today

| Firmware | Place |
| --- | --- |
| Clock | program 1.09 MB from 0; files 0x150000 to 0x3FC000 (`src/system/files.h`) |
| Kart | program 0.6 MB from 0; ROM at 0x100000, tracks at 0x190000 (0.3 MB); best times 0x3F8000 to 0x3FC000, inside the clock's file area |
| Doom | program from 0; WAD from 0xDA000, may reach to 0x3FC000 |
| All | settings (with the Wi-Fi password) and the pad's pairing from 0x3FC000 on: every firmware leaves them alone, and so must the loader |

- Clock and Kart are both linked to address 0, so at least one has to move. Kart's best times need a place of their own.
- `make flash`, `make backup` and `make restore` must not harm the loader or the blob.
- Doom has about 2 KB of RAM left: it can only leave a note (the watchdog's scratch registers; 0 to 3 are used for crashes, 4 to 7 are the bootrom's) and restart.
- The Kart image has the ROM in it: only on the home server, never in the repo.
- HTTP without a login: anyone in the home network can read the files or pose as the server.

## Measured (2026-12-24)

- **Files on the clock:** 112, 748 KB of the 2.67 MB free.
- **Clock program:** 1.09 MB, 229 KB below the files.
- **Doom's room for the loader:** 52 KB below the WAD and 19 KB above it, not in one piece. A loader of 60 to 100 KB (guess, without the blob) doesn't fit: thin the songs (201 KB), or TFTP.
- **HTTP into RAM:** 56 KB in 0.1 to 0.9 s, median 222 KB/s, the scene waiting. Still to measure: with the pad surely connected and played.

## Open

- What runs the server: a NAS, a Raspberry Pi or the Mac (which must not sleep then)?

## Looked at and put aside

- **SD card at the clock:** GP0, GP1, GP9 and GP13 are free (J5 on the SID board): enough for SPI by PIO. The owner has no reader yet. The same pins take an SPI flash module (W25Q128). Still possible if the clock must work without a server.
- **SD card in the ODROID-GO:** over BLE slow, over its own Wi-Fi the clock would lose the home network, and the pad's firmware grows.
- **Bluetooth Classic:** a second Bluetooth stack on the pad, no smaller loader.
