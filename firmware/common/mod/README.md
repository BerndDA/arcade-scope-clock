# The Amiga's .mod files

A player for ProTracker's modules, for MOD TUNES on the clock ([../../controller](../../controller/README.md#mod-tunes)). It reads the song where the file lies in the RAM and mixes its channels to mono samples, linearly interpolated. Plain C, single-precision float, no platform code: [mod.h](mod.h), [mod.c](mod.c).

- **Plays:** modules with 31 samples and 1 to 8 channels (`M.K.`, `M!K!`, `FLT4`, `1CHN` to `8CHN`), with ProTracker's effects at PAL speed. How it sounds follows the Amiga's sound chip: a channel plays a piece of memory, then its loop, again and again.
- **Leaves out:** the oldest modules with 15 samples, the filter (E0x), glissando (E3x) and "invert loop" (EFx). Left and right are mixed, since the clock has one speaker.
- **A song's end** is where it comes to a row it has played already; `mod_length` finds it in advance, without mixing.
- **Files that aren't in order** can't make it read outside them: the test plays some 3,500 damaged ones with the address sanitizer.

`make check` plays a song of our own ([test/song.py](test/song.py)), which has all the effects, and compares it with libxmp (`brew install libxmp`; without it that part is left out), each channel by itself: 2026-12-25, 4 channels, every 50 ms as loud, more than 99 % the same wave. The song with 8 channels counts as another tracker's there, and one channel differs in 4 % of its parts. `make against MOD=file.mod` compares any other, `make wav MOD=file.mod` writes `build-host/mod.wav`, to be heard on the Mac.

No modules in the repo: they belong to their authors.
