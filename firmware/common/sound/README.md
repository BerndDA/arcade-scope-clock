# Sound driver (shared)

The clock's own sounds as SID register writes, 50 ticks a second: the games' sound effects, the Westminster chimes every quarter hour, a short demo loop for the Sound scene and BEAM RUNNER's theme. They play on a real SID (the [SID board](../../../hardware/sid/README.md)); no C64 emulator is needed. One copy for:

- the [ESP32 XY game](../../esp32-xy-game/README.md#sound), with the SID board on six GPIOs;
- the [simulator](../../../simulator/wasm/README.md), compiled to WebAssembly together with the C64 emulator: its SID model plays the writes;
- the [controller](../../controller/): its envelope model (`sid_env.c`) for SID TUNES, and the sounds (`src/sound.c` there), heard on the Mac through its viewer until the SID board is there.

Plain C, single-precision float, no platform code: the writes go to a callback.

| File | What |
| --- | --- |
| [sid_driver.h](sid_driver.h) | The interface |
| [sid_driver.c](sid_driver.c) | The sounds and the driver |
| [sid_env.h](sid_env.h), [sid_env.c](sid_env.c) | A model of the SID's envelope generators from the register writes alone, for the Sound scene: the SID board can't be read |

## Using it

```c
#include "sid_driver.h"

sd_init(sid_bus_write);            // void (*)(uint8_t reg, uint8_t val)
sd_sfx(SD_SFX_SHOT);               // the same numbers as enum scope_sfx (firmware/common/scope/game.h)
sd_chime(SD_CHIME_HOUR, 7);        // or SD_CHIME_Q1, Q2, Q3
sd_music();  sd_stop_music();      // BEAM RUNNER's theme, looping
sd_tick();                         // every 20 ms, from a timer: the music keeps its tempo
```

The calls aren't thread-safe: start sounds and tick from one task, or behind a lock (the ESP32 uses a mutex). Set the SID's volume once at start (`$18` = `$0F`); the chimes and the music set their own.

**Music under effects:** an effect borrows its voices, and the music's writes to them are skipped until the effect ends; the music's next note takes the voice back. A chime or the demo loop (`global`) stops whatever uses its voices. With a `.sid` tune playing, the simulator lends voices to effects the same way (`sd_voices()` says which).

## How it works

Every sound is written as a sequence of what to write at which frame, as the simulator's JavaScript built them. The JavaScript kept the whole event list (BEAM RUNNER's theme is 6,416 writes); here a tick runs the sequence with the current frame as a filter, so only that frame's writes come out, in the same order, and loops over many frames (sweeps, vibrato, arpeggios) jump straight to the one step due. No event lists in RAM: the driver needs about 200 bytes (8 tracks), and a tick of the theme costs a few hundred comparisons and a handful of `powf`/`sinf`. Run once without the filter, the same code finds a track's last frame.

## Checks

`make check` compiles with `-Wdouble-promotion -Werror`, then runs [simulator/tools/port-check-sound.js](../../../simulator/tools/port-check-sound.js): it compares this driver, as the simulator's WebAssembly, with the JavaScript driver it replaced (taken from git), write for write and tick for tick. Each effect and chime (every hour) on its own, the demo and the theme over three loops, and 120 random mixes of 3,000 ticks with effects over music, the music stopped and chimes cutting in. Rebuild the WebAssembly first (`make` in [simulator/wasm](../../../simulator/wasm/)).

The envelope model has the same rates as the simulator's SID emulation (`envStep()` in js/sid-worklet.js), stepped in cycles: against it, 2,075 random ADSR and gate writes over 200,000 steps of 100 cycles gave the same levels at every step (a one-off check, not in `make check`).

Last run: 151 cases, about a million writes, all the same except 245 frequency, pulse width or cutoff values one step apart (float here, double in JavaScript); the same tracks running on every tick.
