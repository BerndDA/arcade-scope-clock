# The boot loader

The clock and [Super Mario Kart](../kart/README.md) lie in the flash side by side, and the menu switches between them (MARIO KART there, START, SELECT or MENU held for a second and a half in the game). The Wi-Fi chip's firmware is in the flash once, for both.

```
make flash     # once for a Pico: the loader, the Wi-Fi firmware, the clock. The settings and Kart's best times stay
make build     # only build
```

After that, `make flash` in [../controller](../controller) or [../kart](../kart) writes only that program. [Doom](../doom/README.md) needs the whole flash and writes over the loader: its `make backup` and `make restore` bring everything back, or `make flash` here and in `../kart`.

| From | Size | What |
| --- | --- | --- |
| 0x000000 | 64 KB | The loader (6 KB) with the partition table ([partitions.json](partitions.json)) |
| 0x010000 | 256 KB | The Wi-Fi firmware (227 KB) |
| 0x050000 | 1728 KB | The clock (0.9 MB) |
| 0x200000 | 2016 KB | Kart (1.9 MB with the game and its tracks) |
| 0x3F8000 | 16 KB | Kart's best times, outside the partitions |
| 0x3FC000 | 4 KB | The clock's settings, outside the partitions; then two unused sectors and a free one |

- **Choosing:** a program notes the next one in a register that a restart keeps (`boot_into()` in [../common/boot/boot.h](../common/boot/boot.h)) and restarts. The note counts once: after a power cut, or if Kart hangs, the clock starts. If Kart crashes, Kart starts again. Without a program that starts, the Pico shows its USB drive.
- **Addresses:** the RP2350 maps the chosen partition to the start of the flash, so both programs are linked to 0x10000000 as if they were alone. What lies outside their partition they read through `XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE`; writing always goes by the place in the chip.
- **The Wi-Fi partition is in the table twice,** as an A/B pair over the same space, as in the SDK's own table: the boot ROM checks an image only if there are two to choose from, and the SDK's driver takes only a checked one. Without the second the radio doesn't start.
- **Bluetooth's patch** (7 KB) is still in each program: the SDK shares only the Wi-Fi firmware.
- **Measured** (2026-12-24): the loader takes 5 to 10 ms; from the menu to Kart 1 s, back about 2.5 s, the pad connected 1 to 3 s after that. Kart is as fast as alone.
- **No LED here:** the Pico 2 W's LED hangs on the Wi-Fi chip, whose start would take longer than the loader itself.
