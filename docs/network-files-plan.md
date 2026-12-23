# Plan: files and firmwares from a server

Status 2026-12-24: all five steps are done: tunes, comics, songs, games and Doom come from the server, the file system in the flash is gone, and the scene and the station are kept there ([controller README](../firmware/controller/README.md#files-from-a-server), [boot loader](../firmware/boot/README.md)). What is left is under [Open](#open). Numbers marked "guess" have to be measured.

## Goal

- Tunes, comics, games and ROMs come from a server in the home network when they are chosen, not from the flash.
- Switch between the clock, Mario Kart and Doom from a menu, without `make flash` on the Mac.
- No new hardware.

## Decisions

- **Into RAM, not into the flash,** wherever a file fits. No automatic cache in the flash.
- **HTTP for everything,** if the loader with TCP fits beside Doom; otherwise TFTP for the loader alone. The clock has a small HTTP client already (`controller/src/sound/radio.c`). A script writes an index file, because the menu needs a list.
- **In the end the flash holds only the programs and the settings the clock needs to run and that rarely change** (the owner, 2026-12-24): Wi-Fi, time zone, server, calibration, screen, SID chip and speaker, 12 hours, drift. No files, no favourites. Without the server the clock has its faces, its own games and the radio. **Done.**
- **What changes often is kept on the server** (the owner's idea, 2026-12-24): `PUT /state/<name>`, up to 4 KB. If it is lost, it doesn't matter. The scene and the radio's station: done.
- **Clock and Kart lie in the flash side by side,** a bootloader only chooses. Doom needs nearly the whole flash, so it is loaded from the server each time, and the clock and Kart after it.
- **The CYW43 blob once, in a fixed slot** (231 KB; the SDK's `pico_use_wifi_firmware_partition`), shared by all firmwares and the loader, never overwritten.

## What goes where

As planned; how it came out, and what each takes, is in the [controller README](../firmware/controller/README.md#the-modes-shared-ram): a mode has 179 KB with its file, 34 KB more are free.

| File | Mode uses | Left | Place |
| --- | --- | --- | --- |
| Comics, 1 to 4 KB each (sent one by one, not as today's pack) | little | plenty | RAM |
| SID tunes, up to about 64 KB | the C64 emulator | enough | RAM, the next one ahead |
| C64 games: a state with 64 KB; FROGGER 83 KB with the ROMs | up to 114 KB | 105 KB | RAM, behind the game's own part: every new game starts from it |
| Vectrex, usually up to 32 KB | 83 KB | 136 KB | RAM |
| SNES songs, about 66 KB as one `.spc` (an album is too large) | 116 KB | 103 KB | RAM |
| Game Boy up to 128 KB | 75 KB | 144 KB | RAM |
| Game Boy 256 KB to 1 MB | 75 KB | too little | open: a slot in the flash would go against the rule above |
| Doom, about 4 MB | | | flash, at each switch |

Writing the flash makes the beam dark for about 50 ms per 4 KB, so only behind a "LOADING" card.

## Steps

Each is useful by itself.

1. **Server and index; SID tunes and comics into RAM.** No bootloader needed. The server's address as a setting. Without the server: a short message, and it tries again. **Done.**
2. **SNES TUNES, and what changes often.** Each song by itself, fetched straight into the sound RAM. **Done.**
3. **The games into RAM:** the C64's, Vectrex, Game Boy up to 128 KB. The flash's file system is gone, with the upload over USB. **Done.**
4. **Bootloader, clock and Kart side by side.** The Wi-Fi firmware once, the choice in the menus, the way back: [firmware/boot](../firmware/boot/README.md). No new link addresses: the RP2350 maps the chosen partition to the start of the flash. **Done,** but for Kart's best times on the server (below).
5. **Doom from the server.** The loader runs from RAM. It checks that the server and the whole image are there before it erases anything, checks the SHA-256 before the start, and begins again after a power cut. USB flashing stays as the rescue. While it erases, loads and writes, the LED pulses (the owner, 2026-12-24): the screen may be dark then, and the LED is on the Wi-Fi chip, which this loader starts anyway. **Done.**

## The flash today

| Firmware | Place |
| --- | --- |
| Clock and Kart | side by side behind the loader: [firmware/boot](../firmware/boot/README.md) |
| Doom | from the server over the clock and Kart, 0x51000 to 0x3F8000; its WAD 0x87000 behind its start |
| All | settings (with the Wi-Fi password) at 0x3FC000, then BTstack's two sectors (unused since the pad's pairing isn't stored) and a free one: every firmware leaves them alone, and so must the loader |

- `make flash` of each program leaves the loader and the blob alone.
- Doom has about 2 KB of RAM left: it can only leave a note (in registers of the power manager, which a restart keeps) and restart.
- The Kart image has the ROM in it: only on the home server, never in the repo.
- HTTP without a login: anyone in the home network can read the files or pose as the server.

## Measured (2026-12-24)

- **Clock program:** 1.09 MB.
- **Doom beside the loader:** the loader with TCP is 76 KB. Doom fits with 11 KB to spare, all songs in it, since its program is built for size (549 KB).
- **HTTP into RAM:** 56 KB in 0.1 to 0.9 s, median 222 KB/s, the scene waiting. Still to measure: with the pad surely connected and played.

## Open

- **Kart's best times** are written to the flash after a race. They should go to the server, too, but Kart has no Wi-Fi (`pico_cyw43_arch_none`) and 25 KB of RAM left. With the bootloader it could leave them in RAM that a restart keeps, and the clock sends them on and hands them back.
- **Large Game Boy games** (256 KB and more): leave them out, or one slot in the flash after all.
- What runs the server: a NAS, a Raspberry Pi or the Mac (which must not sleep then)?

## Looked at and put aside

- **SD card at the clock:** GP0, GP1, GP9 and GP13 are free (J5 on the SID board): enough for SPI by PIO. The owner has no reader yet. The same pins take an SPI flash module (W25Q128). Still possible if the clock must work without a server.
- **SD card in the ODROID-GO:** over BLE slow, over its own Wi-Fi the clock would lose the home network, and the pad's firmware grows.
- **Bluetooth Classic:** a second Bluetooth stack on the pad, no smaller loader.
