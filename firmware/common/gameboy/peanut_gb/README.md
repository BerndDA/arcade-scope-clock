# Peanut-GB

The Game Boy emulator for [../](../README.md): [deltabeard/Peanut-GB](https://github.com/deltabeard/Peanut-GB), `peanut_gb.h` as of commit `d0bcca7` (2026-09-21, version 1.3.0), MIT (the licence is at the top of the file; parts from SameBoy, MIT too).

Two changes, marked `scope-clock:`:

- **Sprites:** with more than ten on a line the original writes past the end of its array on the stack (found with the address sanitizer, 2026-12-22). Now the first ten in OAM count and the rest are left out, as on a real Game Boy.
- **Errors:** after an opcode there is none for, the function `gb_error` may return, and the frame ends there. The original must never get control back, which takes `longjmp`, and on the Pico that costs 4 KB of RAM (the library's unwinder comes with it).
