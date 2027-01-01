# The trackers' songs: .mod and .xm

Two players for MOD TUNES on the clock ([../../controller](../../controller/README.md#mod-tunes)): ProTracker's modules ([mod.h](mod.h), [mod.c](mod.c)) and FastTracker 2's songs ([xmc.h](xmc.h), [xmc.c](xmc.c)). [song.h](song.h) is both behind one door, with what the picture shows. They read the song where the file lies in the RAM and mix its channels to mono samples, linearly interpolated. Plain C, single-precision float, no platform code. They run on the clock and on the SIDKick ([../../sidkick](../../sidkick/README.md#songs-and-samples)); [told.h](told.h) is what the SIDKick tells the clock for the picture.

## .mod

- **Plays:** modules with 31 samples and 1 to 8 channels (`M.K.`, `M!K!`, `FLT4`, `1CHN` to `8CHN`), with ProTracker's effects at PAL speed. How it sounds follows the Amiga's sound chip: a channel plays a piece of memory, then its loop, again and again.
- **Leaves out:** the oldest modules with 15 samples, the filter (E0x), glissando (E3x) and "invert loop" (EFx). Left and right are mixed, since the clock has one speaker.
- **A song's end** is where it comes to a row it has played already; `mod_length` finds it in advance, without mixing.
- **Files that aren't in order** can't make it read outside them: the test plays some 3,500 damaged ones with the address sanitizer.

`make check` plays a song of our own ([test/song.py](test/song.py)), which has all the effects, and compares it with libxmp (`brew install libxmp`; without it that part is left out), each channel by itself: 2026-12-25, 4 channels, every 50 ms as loud, more than 99 % the same wave. The song with 8 channels counts as another tracker's there, and one channel differs in 4 % of its parts. `make against MOD=file.mod` compares any other, `make wav MOD=file.mod` writes `build-host/mod.wav`, to be heard on the Mac.

## .xm

- **Not the file itself**, but what [xm.py](../../controller/tools/xm.py) packs from it (its format is described there): the clock has room for 162 KB, and only what is heard stays.
- **Samples in 4 bits** (ADPCM), if the song doesn't fit otherwise: in blocks of 256, each with its own beginning, since a loop to and fro is played backwards as well. A channel decodes 32 values at a time, and keeps the decoder's state at three places in a block for the way back. `make check` compares them with the same samples decoded beforehand: the same to the bit.
- **Plays:** up to 32 channels, linear and the Amiga's periods, volume envelopes, fadeout, the instruments' vibrato, loops to and fro, the volume column, and FastTracker's effects.
- **Leaves out:** panning and its envelopes (one speaker), glissando (E3x), and the filters and effects other trackers added.
- **FastTracker's own rules**, which songs count on: a glide or an instrument without a note keeps the envelopes of the instrument that sounds, and a glide starts nothing on a silent channel; vibrato and tremolo stay where they are on a row's first tick; after tremor a channel stays silent until its next volume.
- **No clicks:** a volume glides for 3.6 ms, a note that is cut off dies away within about 5 ms.
- **On the clock** (2026-12-25) mixing takes 14 % of a core for a song with 16 channels, up to 29 % for another with some samples in 4 bits, and up to 41 % for one with 18 channels and all samples in 4 bits. The most is spent on decoding and on loops played backwards, so that code lies in the RAM (`XMC_RAM`); before, the last one had gaps at 60 %.

`make check` plays a song of our own ([test/xm_song.py](test/xm_song.py)) with 12 channels and nearly all effects, with both kinds of periods, and some 2,000 damaged files. It compares each channel with libxmp, tick by tick: volume, pitch, and how loud the sound comes out. `make xm-against XM=folder` does that with any songs. Of 13 (2026-12-25), 12 have another volume in at most 0.6 % of the ticks and another pitch in at most 1.8 %: mostly the instruments' vibrato, whose slow start libxmp shapes in another way than FastTracker. The 13th was made by ModPlug, for which libxmp has another loudness; its volumes and pitches are the same.

No modules in the repo: they belong to their authors.
