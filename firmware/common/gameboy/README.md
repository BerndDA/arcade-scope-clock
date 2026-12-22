# Game Boy

An ordinary Game Boy (the grey one, DMG), without sound, for the controller's [GAME BOY](../../controller/README.md#game-boy) scene: [Peanut-GB](peanut_gb/README.md) (MIT, with two small fixes) behind a small interface, and its screen as lines for the beam. Plain C, no platform code. ROMs are your own files, never in the repo.

| File | What |
| --- | --- |
| [gameboy.h](gameboy.h), [gameboy.c](gameboy.c) | Switch on with a cartridge, the buttons, a frame. The machine (17 KB) and the cartridge's RAM (up to 32 KB) live in memory the caller lends; the ROM is read where it is, its start from a faster copy if there is one. `gameboy_look()`: its tiles, maps and sprites, for a scene that draws a game its own way ([../marioland](../marioland/README.md)) |
| [gbraster.c](gbraster.c) | A line of 160 shades as the 512 steps of an orbit, lit or dark, for the controller's [vfill.c](../../controller/src/output/vfill.c) |
| [peanut_gb/](peanut_gb/) | The emulator, and what we changed in it |
| [test/gameboy_test.c](test/gameboy_test.c) | The host test, and stills of what the beam draws |

**The picture:** each of the 144 lines is one very flat ellipse: out a little above the line's middle, back a little below, as VIDEO's lines. In the middle of the screen a pixel gets one step each way, towards the ends more, as the beam slows down there; fewer of them are lit, so a line is evenly bright. The four shades (light 1, 0.52, 0.17 and 0: the phosphor's gamma, 1.6) are dithered with a threshold that steps by the golden section along the line and differs from line to line and frame to frame, so the eye averages it.

A line is made 32 steps at a time: where the shade changes, its two bits are flipped at the two steps where the beam crosses that place, a prefix XOR runs them on, and ready masks per shade do the dithering. Step by step it took about five times as long; the test compares the two.

`make check` runs Blargg's CPU and instruction timing tests and dmg-acid2 (downloaded from Peanut-GB on the first run), and checks the lines, with the sanitizers. `make still ROM=game.gb FRAMES=600 PRESS="S@200 A@300"` writes what the beam draws beside the Game Boy's own picture.

**Not there:** sound, the Game Boy Color, the link cable, cartridges with more than 32 KB of RAM or with a chip Peanut-GB doesn't know (HuC1, HuC3, MBC7, the camera). A game that halts for good with only the joypad's interrupt on hangs Peanut-GB; on the clock the watchdog ends that after 4 s.
