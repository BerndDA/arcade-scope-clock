# THRUST

The C64 game Thrust (Firebird, 1986) on the shared C64 emulator ([../c64](../c64/README.md), `C64_GAME`), for the [controller](../../controller/README.md#thrust). Unlike the other C64 games here it isn't redrawn: the original program runs and its own C64 screen is shown, as lines. The game isn't here: you bring your own disk image.

| File | What |
| --- | --- |
| [thrust_game.c](thrust_game.c) | A frame of the game, the pad's buttons as its keys |
| [thrust_mem.h](thrust_mem.h) | The few places in the C64's memory that are looked at |
| [thrust_boot.c](thrust_boot.c) | From a D64 to the title, on the Mac (`C64_GAME_BOOT`); not in the clock's firmware |
| [tools/thrust_state.c](tools/thrust_state.c) | The same as a program, for `make thrust` in the controller |
| [test/thrust_test.c](test/thrust_test.c) | `make check`: the picture ([../c64/c64pic.c](../c64/c64pic.c)) and `$D01F` on 400 random screens against a plain VIC-II, dot by dot; the lines step by step. With `D64=GAME.D64` the game: to its title, left alone until its ships are lost, 10 minutes of random play in which the rock must end the games, with the sanitizers on. `PPM=dir` writes pictures as the beam draws them |

**From the disk to the title:** as [BOULDER DASH](../boulder/README.md#from-the-disk-to-the-title): switched on with the C64's ROMs, each program on the disk is loaded and RUN typed, and the state is taken when the title has been up for a second. Then it is tried without the ROMs: space must start a game. From there on the game needs no ROM.

**Keys:** the version tried is played on the keyboard only and reads all of it itself, so the emulator has the whole keyboard now (`c64_key_down()`): A and S turn, SHIFT thrusts, RETURN fires, space is the shield and the beam. The title looks at space only about once a second, so a press is held on for it. For a high score the game wants a name; RETURN ends that.

**What the emulator lacked:** the ship notices the rock by `$D01F`, sprites touching the background (`c64_game_ground()`). Without it the rock does the ship no harm: of 12 games flown at random none ended in three minutes, with it all did.
