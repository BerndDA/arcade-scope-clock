# Game Boy

An ordinary Game Boy (the grey one, DMG) for the controller's [GAME BOY](../../controller/README.md#game-boy) scene: [Peanut-GB](peanut_gb/README.md) (MIT, with two small fixes) behind a small interface, its screen as lines for the beam and its sound for a SID. Plain C, no platform code. ROMs are your own files, never in the repo.

| File | What |
| --- | --- |
| [gameboy.h](gameboy.h), [gameboy.c](gameboy.c) | Switch on with a cartridge, the buttons, a frame. The machine (17 KB) and the cartridge's RAM (up to 32 KB) live in memory the caller lends; the ROM is read where it is, its start from a faster copy if there is one. `gameboy_look()`: its tiles, maps and sprites, for a scene that draws a game its own way ([../marioland](../marioland/README.md)) |
| [gb2sid.h](gb2sid.h), [gb2sid.c](gb2sid.c) | The sound chip on a SID: its register writes as SID writes, about 100 a second (below) |
| [gbraster.c](gbraster.c) | A line of 160 shades as the 512 steps of an orbit, lit or dark, for the controller's [vfill.c](../../controller/src/output/vfill.c) |
| [peanut_gb/](peanut_gb/) | The emulator, and what we changed in it |
| [test/sound_test.c](test/sound_test.c), [test/sound.js](test/sound.js) | The sound's test, and WAV files of a game: as the Game Boy sounds, as the SID does |
| [test/gameboy_test.c](test/gameboy_test.c) | The host test, and stills of what the beam draws |

**The picture:** each of the 144 lines is one very flat ellipse: out a little above the line's middle, back a little below, as VIDEO's lines. In the middle of the screen a pixel gets one step each way, towards the ends more, as the beam slows down there; fewer of them are lit, so a line is evenly bright. The four shades (light 1, 0.52, 0.17 and 0: the phosphor's gamma, 1.6) are dithered with a threshold that steps by the golden section along the line and differs from line to line and frame to frame, so the eye averages it.

A line is made 32 steps at a time: where the shade changes, its two bits are flipped at the two steps where the beam crosses that place, a prefix XOR runs them on, and ready masks per shade do the dithering. Step by step it took about five times as long; the test compares the two.

`make check` runs Blargg's CPU and instruction timing tests and dmg-acid2 (downloaded from Peanut-GB on the first run), and checks the lines and the sound's SID writes, with the sanitizers. `make still ROM=game.gb FRAMES=600 PRESS="S@200 A@300"` writes what the beam draws beside the Game Boy's own picture.

**The sound:** the Game Boy has four channels, the SID three voices.

- The two pulses and the wave channel have a voice each. A pulse keeps its pitch (above 3.9 kHz an octave down), its duty and its volume: the envelope is followed step by step with the voice's sustain level, both 16 linear levels. Only a rising one is left to the SID's attack, as a sustain level can't go up without a new one. Length, sweep and envelope run as in the chip.
- The wave channel's 32 samples become the SID waveform (triangle, saw, a pulse) whose first eight harmonics are most alike, as loud as they are; an octave up if the wave is in there twice.
- **The noise borrows a voice**, as C64 composers did with their drums: one that is silent, or else the quieter pulse (equally loud: the older note), never the bass. When the drum is over, the note goes on. A new note waits for it for 40 ms at most; a longer noise then moves to a silent voice or ends. In Super Mario Land all four sound at once 2 to 22 % of the time, depending on the level, and a drum takes about 25 ms.
- Not there: samples played through the wave channel or the volume, stereo, the noise's metallic mode (7 bits; it plays as ordinary noise).

`make sound ROM=game.gb PRESS="S@200"` writes `build-host/sound-gb.wav`, `sound-sid.wav` (on the simulator's SID) and `sound-ab.wav`, which changes from one to the other every 4 s. Measured on five levels of Super Mario Land, the SID's version is within 0.6 dB of the original from 125 to 500 Hz, up to 1.7 dB louder from 500 to 1000 Hz and 1 to 5 dB above that.

**Not there:** the Game Boy Color, the link cable, cartridges with more than 32 KB of RAM or with a chip Peanut-GB doesn't know (HuC1, HuC3, MBC7, the camera). A game that halts for good with only the joypad's interrupt on hangs Peanut-GB; on the clock the watchdog ends that after 4 s.
