# minimp3

The MP3 decoder for the web radio ([../../src/sound/radio.c](../../src/sound/radio.c)): [lieff/minimp3](https://github.com/lieff/minimp3), `minimp3.h` from `master` as of 2026-12-10, public domain ([CC0](LICENSE)). Float math, which suits the RP2350's single-precision FPU.

One change, marked `scope-clock:` in `mp3dec_decode_frame()`: its 16 KB scratch struct is `static` instead of on the stack, which on the Pico is only a few KB. So only one frame decodes at a time (the radio has one decoder). `MINIMP3_SCRATCH`, set by radio.c, is an attribute that puts it into the modes' shared RAM.

Built with `MINIMP3_ONLY_MP3` (layer III only) and `MINIMP3_NO_SIMD`.
