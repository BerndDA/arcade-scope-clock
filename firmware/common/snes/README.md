# A SNES for the Pico

Both of the console's processors, fast enough for a Pico 2, and as much of the console around them as a game drawn anew needs: memory, DMA, interrupts, the ports between the two, the pad, the DSP-1. No picture and no sound: what the game writes for them is only kept. Made for Super Mario Kart ([../../kart](../../kart)); its strokes come from [simulator/tools/mario-kart](../../../simulator/tools/mario-kart).

| File | What |
| --- | --- |
| [w65.c](w65.c), [w65ops.h](w65ops.h) | The 65816: one handler for each instruction and each width of A and of X, Y. The handlers are written by [gen65.py](gen65.py) |
| [spc.c](spc.c), [spcops.h](spcops.h) | The SPC700, made the same way by [genspc.py](genspc.py) |
| [hot65.txt](hot65.txt), [hotspc.txt](hotspc.txt) | The instructions the game uses often, found by `make hot` ([hot.js](hot.js)) in its runs. On the Pico (`W65_HOT`, `SPC_HOT`) only these are in the RAM, 37 instead of 155 KB; for the others there is each file a second time, whole and in the flash (`W65_STEP`, `SPC_STEP`), which does one instruction |
| [sdsp.c](sdsp.c) | The sound chip as far as something else needs that plays its sound: each voice's envelope, exactly, in jumps from change to change. `con_dsp` in [console.h](console.h) hears the game's writes to the chip |
| [ipl.h](ipl.h) | A boot ROM of our own for the sound side, for [kart.html](../../../simulator/kart.html); the Pico and the tests have the original's 64 bytes, from LakeSnes |
| [console.c](console.c) | The rest. Time goes by events (vertical blank, the game's interrupts), not by the cycle; the wait for the next frame is left out |

`make check` compares it on the Mac with LakeSnes, the exact emulator the Mario Kart tool uses (`make get` there): each instruction with random registers and memory; 3,000 frames of the game instruction by instruction (registers, writes, cycles); then the whole console beside it, and the sound chip's envelopes over 5,000 frames (2,032 notes, none wrong). The processors are those of the Pico, with their rare instructions apart; the random test also runs with them in one piece. The instructions are the same without exception. The whole console isn't the same to the byte: its cycles are about 3 % short, so some values taken in the middle of a frame differ, and it plays the same race.

Left out on purpose: what HDMA writes (its time is counted), a word read across the end of an 8 KB page into other memory, decimal sums of digits above 9, slow ROM. The DSP-1 is bsnes' (GPL-3.0), so a program with it is too.
