# GIANA SISTERS

The C64 game The Great Giana Sisters on the shared C64 emulator ([../c64](../c64/README.md), `C64_GAME`), its screen as lines and circles by VICE's [scopegame.c](../../../vice/vice/src/video/scopegame.c) ([how it is drawn](../../../simulator/tools/orbit-game/README.md)). Plain C without platform code, shared by the [controller](../../controller/README.md#giana-sisters) and the [simulator](../../../simulator/wasm/README.md). The game isn't here: you bring your own disk image.

| File | What |
| --- | --- |
| [giana_game.c](giana_game.c) | A frame of the game (`giana_game_play()`, or `giana_game_demo()` with its own player), reading the screen as the beam passes, and the picture: a stage or the title. On the DG7-32, whose gain is 1, the picture ends at ±0.96: centres further out would pile up there. From 20 seconds down the time left blinks at the top right, large: the game's status line isn't drawn, and when the time runs out Giana dies. On a scope (no round edge) it is cut to a square instead, `scopegame_square()`, and sized to fill ±0.96: as large as before, but as wide at the ground as in the middle |
| [giana_boot.c](giana_boot.c) | From a D64 to the title, on the Mac and in the browser (`C64_GAME_BOOT`); not in the clock's firmware |
| [tools/giana_state.c](tools/giana_state.c) | The same as a program: `giana_state GAME.D64 giana.c64`, for `make giana` in the controller |
| [test/giana_test.c](test/giana_test.c) | `make check`: broken images are refused; with `D64=GAME.D64` the game starts and plays a minute, and a game for two goes to its end, turn by turn, with the sanitizers on |

## Two players

The title says PRESS 1 FOR ONE AND 2 FOR TWO PLAYER; fire is one, too. `giana_game_play()` presses fire for jump and the "2" key for fire alone. Then the game runs both by itself: GIANA or MARIA stands above its GET READY (row 7) and at the start of its status line, which is where the names on the clock and Maria's hair (`maria` in scopegame.c) come from. A player's last life ends with the high scores, also while the other still has one; they wait for a button.

## From the disk to the title

1. The programs in the D64's directory are tried in turn: the file goes into RAM, and the SYS in its BASIC line starts it.
2. No ROM is needed. The unpackers end in BASIC's RUN, which the emulator does itself; other calls into the ROMs return at once.
3. The space bar is pressed whenever the CPU stays in a small loop (the cracker's screen waits for it), fire again and again (the title).
4. When the title has come ("PRESS 1 FOR ONE" in its first line), the machine's state is taken: that is what `giana_game_start()` plays from. Then on, until the status line shows three lives and stage 1: only then the disk counts as good. If no title is recognised, the state at stage 1 is taken instead.

That is 25 s of C64 time, 0.05 s on the Mac. At the start of stage 1, beside the state VICE gave at the same place, 99 of the 63,488 bytes of RAM from `$0800` on differ, and the same bot plays the same two minutes from both: the same stages, the same lives.

**Other versions:** one disk image was tried, with the game as a single packed program. A version that loads more from the disk while it runs can't work (there is no disk drive here), and one that puts the game elsewhere in memory wouldn't be recognised; both end with a message, "did not get to stage 1". Tapes and cartridges aren't read.
