# Super Mario Kart on the clock's Pico: the measurement

Can the clock play Super Mario Kart itself, as it plays Doom? The first question is whether the Pico 2 can be both of the SNES' processors at full speed. This firmware runs them ([../common/snes](../common/snes)) without waiting, from the start through the menus into a race, and prints the times over USB. It draws nothing.

`make backup`, `make flash`, `make measure`, `make restore`: see the [Makefile](Makefile). The game is the owner's (`build/snes`), and never in the repo; neither are the backup and the built firmware, which has the game in it.

## Result (2026-12-24, 150 MHz, one core, 60 frames a second allow 16.6 ms)

| | Average | Longest |
| --- | --- | --- |
| Race, with the DSP-1 | 4.4 ms | 5.8 ms |
| ... of it the sound processor | 0.7 ms | |
| Menus | 1 to 2 ms | |
| Loading (between scenes) | | 15 ms, 33 ms at the start |

The memory is the same as in the Mac's run, at each of 30 checksums over 3,000 frames.

So time is not the problem. Memory is the tight part: the console's own three memories take 256 KB of the 520, the console's state and page tables 20 KB, the processors' code 155 KB (to be cut: handlers the game seldom or never uses can stay in the flash). The strokes, the beam, Bluetooth and the sound have to fit into the rest. Not measured: any of these running beside it, other tracks, a race with all karts close together.
