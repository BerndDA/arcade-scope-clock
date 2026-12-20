# DOSBox for GTA 1

[../../dosbox](../../dosbox) is our fork of the DOS emulator DOSBox Staging, as a submodule (branch `scope-clock`, from its release v0.83.1). It is to run GTA 1 (1997, DOS) and send its city to the clock's VIDEO scene as shapes, drawn by the rules in [gtacity.c](../../simulator/tools/gta-city/gtacity.c), as VICE does for Giana Sisters ([#13](https://github.com/BerndDA/arcade-scope-clock/issues/13)). So far it is DOSBox as it comes: this folder builds it and starts the game.

```
git submodule update --init dosbox   # once, in the repo's root
make dosbox                          # build it: build-dosbox/Release/dosbox
make gta                             # GTA 1: the game's menu, then the game (GTA=... another copy than build/gta)
```

**The game** is yours to bring, as for the [stills](../../simulator/tools/gta-city/README.md): `build/gta/cd` the CD's files (`GTA.BAT`, `GTADOS`, `GTADATA`), `build/gta/iso/GTA1.iso` the CD itself. It is drive C:, the CD drive D:. `GTA.BAT` starts the game's own menu (`K.EXE`): sound, controls, language, and the version to play (8-bit `GTA8.EXE` or 24-bit `GTA24.EXE`), which it writes to `DINO.BAT` and runs. Settings it saves land in `build/gta/cd/GTADOS`. **The CD's audio tracks:** the game plays its radio stations from them, and it starts a game only on a CD with as many tracks as its own: else "The Grand Theft Auto CD is not present. Only joining network games is possible". The European PC CD ([MusicBrainz](https://musicbrainz.org/release/78c931fa-fa58-4e4c-9248-fa00a4d0465f)) has 11: the data track, the seven stations, the Fergus Buckner show, police radio and city ambience. The ISO is only a copy of the data track, so `make gta` writes a cue sheet next to it, `GTA1.cue`: the ISO as track 1 and 10 silent tracks of the original lengths (`track02.flac` to `track11.flac`, ffmpeg). So the radio is silent; the effects play. With 20 silent tracks the game said the CD wasn't there: it reads the CD's table of contents when it starts (MSCDEX: audio disc info, then each track's), plays from it in its menu, and refuses the game later without asking the CD again. The tracks' start positions needn't match (the ISO, 99 MB, is larger than the original data track, 87 MB).

## Build

DOSBox Staging builds with CMake and its dependencies from vcpkg; its meson files are stale in this release (they name a shader folder that is gone). Here CMake takes Homebrew's libraries instead (`USE_SYSTEM_LIBS`), out of the source tree, in `build-dosbox/`:

```
brew install cmake ninja pkgconf sdl2 sdl2_image opusfile speexdsp libpng fluid-synth iir1 mt32emu zlib-ng
```

Three things the Makefile adds for Homebrew, none in the submodule:

- **SDL2's include folder:** Homebrew's SDL2 (`sdl2-compat`, on SDL3) doesn't pass it on to the targets.
- **`SDL_HINT_MAC_COLOR_SPACE`:** a hint DOSBox adds to its own SDL2 by a patch (`vcpkg-ports/sdl2`). Defined by name, setting it does nothing: the colours stay sRGB instead of Display P3.
- **Libraries and frameworks:** Homebrew's lib folder, and AudioToolbox, AudioUnit and IOKit (core MIDI and the joystick), which vcpkg's static SDL2 brought along.

The resources (shaders, keyboard layouts) are copied to `build-dosbox/Resources`, next to `Release/`, where the program looks for them on a Mac.

## The settings

[gta.conf](gta.conf), only what differs from DOSBox Staging's defaults: an S3 card with VESA (the game's 640 × 480 modes), 16 MB, a Pentium MMX at 100,000 cycles in protected mode, a Sound Blaster 16 at 220, IRQ 7, DMA 1 and 5 (the game's menu: Configure Sound Details). DOSBox's own configuration file is left out (`--noprimaryconf`), so the game starts the same way on any Mac.

Tested (2026-12-21): DOSBox starts, mounts both drives (the CD with its 11 tracks), the game's menu comes up in VESA 640 × 480, and a game starts in Liberty City with sound.

## Where the game keeps the player and the camera

The game runs under DOS/4GW with paging off, so an address in its memory is also the offset in a memory snapshot. The snapshots come from our DOSBox: Ctrl+F10 (Cmd+F10 on a Mac, if the key isn't taken by the system), or one every so many milliseconds of emulated time with `make gta MEMDUMP=1000`, into `build/gta/mem/mem-NNN.bin`. Found by walking in Liberty City (2026-12-21) and following what changed; positions in 1/64 block, x to the east, y to the south (as on the printed map and in [gtacity.c](../../simulator/tools/gta-city/gtacity.c)):

| Address | What | Format |
| --- | --- | --- |
| `0x3d95ec`, `0x3d95f0` | the camera: x, y | float, 1/64 block; keeps a fixed (-23, +23) from the player, stops when the player stops |
| `0x9064d8` .. `0x9064e0` | the player: x, y, z | int32, 1/64 block × 65536 (block << 22); z = 188 on the street (2.94 blocks) |
| `0x9065c4`, `0x9065c8` | another copy of the player's x, y (z = 188 follows) | int32, 1/64 block |

The start in Liberty City was (117.5, 200.7) blocks, on the waterfront by the elevated railway. The addresses hold for this setup ([gta.conf](gta.conf), 16 MB); another memory size may move them.
