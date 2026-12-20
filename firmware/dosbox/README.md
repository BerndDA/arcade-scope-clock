# DOSBox for GTA 1

[../../dosbox](../../dosbox) is our fork of the DOS emulator DOSBox Staging, as a submodule (branch `scope-clock`, from its release v0.83.1). It is to run GTA 1 (1997, DOS) and send its city to the clock's VIDEO scene as shapes, drawn by the rules in [gtacity.c](../../simulator/tools/gta-city/gtacity.c), as VICE does for Giana Sisters ([#13](https://github.com/BerndDA/arcade-scope-clock/issues/13)). This folder builds it and starts the game; while you play, the clock shows the city around you, the cars and the player (tested 2026-12-21). Other people are still to come.

```
git submodule update --init dosbox   # once, in the repo's root
make dosbox                          # build it: build-dosbox/Release/dosbox
make gta                             # GTA 1: the game's menu, then the game (GTA=... another copy than build/gta),
                                     # its city on the clock, found on the network (CLOCK=<its address> if not)
make gta RECORD=1                    # and all of it recorded, start to end: the videos and what the clock was sent, in build/gta/capture
make side                            # the last recording, the game and the clock side by side: build/gta/capture/side-<time>.mp4
make side ZOOM=2                     # the same, the clock's city drawn again twice as wide: side-<time>-zoom2.mp4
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

## Where the game keeps its camera

The game runs under DOS/4GW, and its data sits at the same physical address in every run with these settings. A memory snapshot shows it: Ctrl+F10 (Cmd+F10 on a Mac, if the system doesn't take the key), or one every so many milliseconds of emulated time with `make gta MEMDUMP=1000`, into `build/gta/mem/mem-NNN.bin`, each with a screenshot of the game (`imageNNNN-raw.png`, one number ahead). Found by walking and driving in Liberty City (2026-12-21) and comparing the snapshots with the screenshots and the district the game names on screen (the map file's districts: "Southwest Park"). Positions in 1/64 block, x to the east, y to the south (as on the printed map and in [gtacity.c](../../simulator/tools/gta-city/gtacity.c)):

| Address | What | Format |
| --- | --- | --- |
| `0x3b047c` .. `0x3b0488` | what the screen shows: left, right, top, bottom | int32, 1/64 block |
| `0x3b0490`, `0x3b0494` | the screen's centre | int32, pixels (160, 100) |
| `0x3b0498`, `0x3b049c` | the screen's size | int32, pixels (320, 200) |
| `0x3b04ac`, `0x3b04b0` | the camera's centre | int32, 1/64 block |
| `0x3b04cc` .. `0x3b04d4` | where the camera looks: the player on foot (in a car it runs a little ahead): x, y, z | int32, 1/64 block × 256 |
| `0x83301f`, 220 × `0x295` bytes | the cars, all over the map (parked, the traffic, the player's), packed: most start off the 4-byte grid. Each: +0x00 the four corners' x and the centre's, +0x14 the y's, +0x28 the z's; +0x44 the centre's x, y, z again; +0x3c (16 bits) the heading, 0 south, 0x200 north. Corners 0 and 1 are the front | int32, block << 22 |
| `0x3f4a44`, `0x3f4a48` | the player's car's centre, 0 on foot | int32, block << 22 |

z grows downwards: the street is at 3.98, a block up 2.98 (the elevated railway's track, by the train). Other people aren't found yet. Found by a screenshot (where the cars are) and searching every byte offset: a car's record is 661 bytes, and 4 of them (`0xa54`) look like one aligned record that shows only every fourth car.

The zoom is in the rectangle's width: 8.1 blocks across a 320-pixel screen while standing, about 12.8 on foot, up to 15.3 in a fast car. The game start in Liberty City is at (105.5, 119.5).

Two things that look like the player but aren't: an object that takes the same route every game at 2.2 blocks/s, up onto the elevated railway (`0x9064d8`, block << 22, and floats at `0x3d95ec`), is the train; a box at `0x3d9604` changes between objects from one frame to the next, a slot the game works in.

`make gta` reads the rectangle 25 times a second. It is only taken when the screen's size in it is the video mode's: back in the game's menu (VESA 640 × 480) the last game's view stays in memory. Played in 640 × 480, the menu would pass too.

## The city on the clock

DOSBox's part is in [src/scopeclock](../../dosbox/src/scopeclock), switched on by `DOSBOX_SCOPE_GTA` (the game's `GTADATA` folder on the Mac, which `make gta` sets):

- **[gta.cpp](../../dosbox/src/scopeclock/gta.cpp):** the view from the game's memory, 25 times a second of emulated time; a thread of its own draws the city from it with gtacity.c and sends it. As in the [flyover](../../simulator/tools/gta-city/README.md): the clock's round screen shows the whole of the game's screen, the rectangle's corners on the tube's edge, so the picture zooms out with the game at speed; the camera's height for the walls' perspective follows the width as for the flyover's 640-pixel screen (`2.0 * 480 / 2 / 1.36` pixels per block at street level, times the height). Beam time 48/16 per length, as VICE sends it; each frame is shown 60 ms after it was made. The map is the `.CMP` the game opens (DOSBox notes it in `DOS_OpenFile`), with the style its header names; Liberty City until one is opened. Every 10 s it writes the view and the number of shapes to DOSBox's log.
- **The cars and the player** ([gtacity.c](../../simulator/tools/gta-city/gtacity.c)'s `gtacity_things()`): each car near the view as its outline and a windscreen across it (which way it points), the player on foot as a small ring; drawn before the city, which gets the rest of the 1024 shapes. Cars waiting in the same place (where the game makes them) once.
- **The menus** ([picture.cpp](../../dosbox/src/scopeclock/picture.cpp)): while the game shows no city (its menus, the DOS prompt before it), the screen goes to the clock as a picture in lines, as VICE sends its title screens and its menu: DOSBox's renderer hands over a frame when asked (`RENDER_EndUpdate`, 25 a second, only while the clock's scene is open), its greys at the mode's own resolution, one orbit a line (up to 256), dithered anew in every frame with VICE's settings (gamma 1.6, the contrast following the screen's darkest and brightest greys). The clock follows from one to the other as the game starts and ends.
- **Recording** (`make gta RECORD=1`, `DOSBOX_SCOPE_RECORD`): from DOSBox's start to its end, its video capture runs (the picture and sound, `videoNNNN.avi`: DOSBox starts a new file at each change of the screen mode, so a session makes several) and everything drawn for the clock goes to `scope-<time>.bin` beside it, in emulated milliseconds since the start: the city's shapes and the view and the cars they came from (within twice the view's diagonal), the map's name when it changes, and the menus' pictures as their orbits' bits. Menu pictures are made while recording even without a clock. [side.js](side.js) (`make side`) takes the newest recording and the videos made while it was written, one after the other, and renders the city as the tube shows it (the firmware's picture code, as for the flyover's film) and the pictures by the firmware's geometry for lines (`vfill.c`), beside the game at 4:3, with its sound, to `side-<time>.mp4`: about 2 s for every 1 s of film. With `ZOOM=Z` (`--zoom=Z`) it draws the city again from the recorded views, from a camera Z times as high (gtacity.c on the Mac, `gtacity_host`, on each frame's map), the game's screen as a dim box in it, and less beam time where a frame would take longer than 1/25 s, as the flyover does: to try a zoom before DOSBox sends it. Older recordings (`GTR2` at the start: only games; none: only the shapes) still work, with their video named: `node side.js video0001.avi scope-....bin`.
- **[clock_link.cpp](../../dosbox/src/scopeclock/clock_link.cpp):** to the clock's VIDEO scene as VICE's `scopevideo.c` does: "SVU?" by broadcast (or to `DOSBOX_SCOPE_CLOCK`, `make gta CLOCK=...`), "SVS1" packets of up to 144 shapes, "SVU1" packets of 22 orbits for a picture, "SVU." when DOSBox quits. Not on Windows yet.
- **gtacity.c, .h:** a copy of the simulator's ([simulator/tools/gta-city](../../simulator/tools/gta-city)); `make dosbox` stops when they differ. After a change there, copy them over and commit the copy in the fork.

Zoomed in as the game is (8 to 15 blocks across), a frame has only some 30 to 60 shapes; the game's opening zoom (29 blocks) about 260.
