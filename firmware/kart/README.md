# Super Mario Kart on the clock

Super Mario Kart played on the clock's own Pico 2 W: both of the SNES' processors ([../common/snes](../common/snes)) and [the game as strokes](../../simulator/tools/mario-kart/README.md) on core 0, 60 times a second, the beam on core 1, the ODROID-GO gamepad over Bluetooth, [its music and sounds on the SID](../../simulator/tools/mario-kart/README.md#the-sound). No Wi-Fi. A firmware of its own, as [Doom](../doom/README.md): the console's memories alone take half of the RAM.

```
make backup    # the clock's whole flash (firmware, settings, pairing, files) to build/kart/clock.bin, checked
make flash     # the game instead; refuses without the backup
make restore   # the clock as it was; the best times to build/kart/times.bin, from where the next make flash puts them back
make check     # on the Mac: every scene and all twenty tracks drawn from our console, stills in build/kart/stills (WIDE=1: for a scope); its sound's notes beside LakeSnes'
make viewer    # the picture and the SID live on the Mac, over USB, in Chrome: the clock's viewer page
```

Needs `make get` and the ROM as in [simulator/tools/mario-kart](../../simulator/tools/mario-kart/README.md), and the Pico SDK ([../controller/env.sh](../controller/env.sh)). The game is the owner's (`build/snes`) and never in the repo; neither are the traced tracks, the built firmware, which has the game in it, and **the backup, which holds the Wi-Fi password**. An existing backup is never written over: after changing settings or files on the clock, move the old one away and make a new one. The game uses the clock's settings (calibration, tube or scope, the SID's chip, AUTO: an 8580, the speaker) and the pad's pairing, above 0x3FC000 in the flash, and changes no settings.

| Button | In a race | In a menu |
| --- | --- | --- |
| D-pad | steer; up: use the item; down: brake | choose |
| A | drive | OK |
| B | hop | back |
| SELECT, START | the game's own, START: pause | the game's own |
| MENU | use the item (with up or down: throw it forward, back) | |
| VOLUME | brake | |

| File | What |
| --- | --- |
| [src/main.c](src/main.c) | The firmware: main loop, the pad's buttons, console |
| [src/scene.c](src/scene.c) | Which scene it is and its strokes, by `smklines.c` and `smkmenus.c` of the Mac's tool; also for the Mac |
| [src/picture.c](src/picture.c) | Strokes to the clock's display lists, darker when there are many |
| [src/sound.c](src/sound.c) | What the game writes to its sound chip, as writes to the SID (`smksid.c` of the Mac's tool), each with its time |
| [src/rom.S](src/rom.S), [src/tracks.S](src/tracks.S) | The game and the tracks, always at the same place in the flash, so a changed program is flashed in seconds |
| [tools/tracks.c](tools/tracks.c) | The twenty tracks traced on the Mac beforehand |
| [tools/stills.js](tools/stills.js), [tools/alltracks.js](tools/alltracks.js), [test/scene.c](test/scene.c) | The scenes on the Mac |
| [src/sound_snes.c](src/sound_snes.c) | Instead of it with `SOUND=SNES`: the SNES' own sound, by a SIDKick with the firmware of [../sidkick](../sidkick): the sound chip's registers and the sound RAM over the SID's bus. The viewer page has no sound then. About 10,000 writes a second, at most 0.33 ms late in a race; game and picture together at most 15.5 ms of a frame's 16.6 |
| [tools/sound.js](tools/sound.js), [test/sound.c](test/sound.c) | The sound on the Mac beside LakeSnes'; `WAV=1 node tools/sound.js`: to be heard, in `build/kart/sound` |
| [src/saves.c](src/saves.c), [tools/times.py](tools/times.py), [test/saves.c](test/saves.c) | The best times in the flash; read on the Mac; tested there with power cuts at random |
| [src/profile.c](src/profile.c), [tools/profile.py](tools/profile.py) | Where a picture's time goes: `make flash PROFILE=1` |
| [src/measure.c](src/measure.c), [tools/measure.py](tools/measure.py) | The processors alone, the first measurement: `make flash-measure`, `make measure` |

The beam, the pad, the SID's bus and the settings are the clock's own files, from [../controller/src](../controller/src), the picture over USB is Doom's ([usbview.c](../doom/src/usbview.c)), here with the SID's writes besides, for the page's SID.

The console, by `PRODUCT="Arcade Scope Kart" python3 ../doom/tools/say.py SECONDS TEXT ...`: `s` statistics, `tA` to `tT` straight to a track's race (about 9 s), `n` switched off and on, `kB` a button (B Y s select S start u d l r A X L R), `T` and `W` the picture for the tube or a scope until the next start, `p` the picture as text (`| node ../doom/tools/shot.js out.png`), `m` the tests' run (3,000 frames, not waiting, with checksums). After a crash it starts again by itself, and `s` says where it was. The tracks, as the game numbers them:

| Cup | |
| --- | --- |
| Mushroom | H Mario Circuit 1, T Donut Plains 1, Q Ghost Valley 1, R Bowser Castle 1, P Mario Circuit 2 |
| Flower | S Choco Island 1, B Ghost Valley 2, C Donut Plains 2, D Bowser Castle 2, A Mario Circuit 3 |
| Star | N Koopa Beach 1, K Choco Island 2, M Vanilla Lake 1, J Bowser Castle 3, O Mario Circuit 4 |
| Special | L Donut Plains 3, G Koopa Beach 2, I Ghost Valley 3, E Vanilla Lake 2, F Rainbow Road |

Not there: the battle and the second player's half.

GPL-3.0, for the DSP-1 (bsnes) in it.

The same in the browser, with the user's own ROM: [simulator/kart.html](../../simulator/kart.html).

## Result (2026-12-24)

**The same game:** after 3,000 frames through the menus and into a race, with the picture drawn beside it, the console's memory is the same as in the Mac's run, at each of six checksums.

**Time** a frame, at 150 MHz, in ms (average, most). 60 frames a second leave 16.6:

| | Game | Picture | Both, most |
| --- | --- | --- | --- |
| Menus | 2.5 to 3.7 | 2.4 to 3.1, 8.0 | 15.9 |
| Race, Mario Circuit 1 | 5.3 to 5.7, 9.1 | 2.0 to 3.7, 6.5 | 13.6 |
| Race, Koopa Beach 1 (the second most points) | 6.1, 9.7 | 5.7, 8.5 | 15.4 |
| Race, Koopa Beach 2 (by far the most strokes, up to 980; standing at the start) | 5.9, 9.0 | 8.4, 11.3 | 18.6, none left out |

The game takes longer than alone (4.4 ms), because its ROM is read from the flash, whose small cache the picture uses too, and the radio works beside it. When a frame is late, its picture is left out, and the game keeps its speed: in the menus while loading. Single frames over 16.6 ms are made up for by the next ones. What made the picture fast: a line is compared with a kart's box only if it comes near it; the drawing code and the track being driven lie in the RAM; the brightness that fits is found by halving.

**Sound:** the game's sound program runs in our console and writes to a sound chip, of which there is only what the SID needs: how loud each of the eight voices is ([../common/snes/sdsp.c](../common/snes/sdsp.c)). 200 times a second `smksid.c` makes writes for the SID's three voices of it, about 460 a second; the SID's bus sends each at its time, 20 ms after the frame's begin, when the picture is there, too. It takes about 0.2 ms a frame. On the clock no write was more than 32 us late in a race. Against the Mac's version, from LakeSnes: of the title's notes, bass and melody, all are the same, of the first race's 98 % (`make check`); the third voice takes turns between several notes, and which one it has when depends on the start.

**Loading** takes only 14 to 20 frames between two menus. So that the kart driving by is seen, it always drives on to the edge (110 frames), over the next scene, whose music plays already; the pad's buttons count again when it is through.

**Best times** and won cups: what the cartridge keeps with its battery, 2 KB, is written to the flash a second after the game changed it, and is there again when it is switched on. It lies in four sectors in turn from 0x3F8000 on, below the clock's settings; the old ones are erased at the start, so a save stops the beam and the sound for only 4.5 ms (measured; from the fourth save since the start on, for an erasing besides, about 50 ms). A power cut while writing leaves the save before. `make flash` leaves them alone. The tests' run (`m`) neither reads nor writes them.

**Memory:** 495 of 512 KB of the RAM: the console 276, the processors' code 42 (the instructions the game uses often, the others are in the flash), the beam's lists 53, the picture's shapes and the track 51, the rest is radio, USB, the SDK and 16 KB of buffers. The flash: 0.6 MB program, 0.5 the game, 0.3 the tracks.
