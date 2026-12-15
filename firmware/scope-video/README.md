# scope-video (experiment)

A separate Pico 2 W firmware for the controller board that plays real video on the circle generator as filled rings. It replaces the clock while it is flashed; `make flash` in [../controller](../controller/README.md) brings the clock back.

Each frame is up to 256 concentric rings round the middle. Each ring is one orbit of 32 µs, cut into 512 steps of 62.5 ns (256 of 125 ns with `--steps 256`). The BLANK line (Z) switches each step on or off. The step output runs at 16 MHz (the system clock is 160 MHz). The rings sweep out and back, so each ring is drawn twice per sweep. 256 rings take 16.4 ms out and back, 61 sweeps a second; with `--rings 128` it's 122, with less flicker and less detail. The inner rings light fewer of their steps, so the picture is equally bright everywhere. Grey comes from error diffusion along and across the rings, with the dots in new places in every frame (50 a second), so the eye averages them.

- `make build`, `make flash`: the firmware. It starts with a test picture. At start it reads the clock's calibration (`@cal`: PHASE and Y/X) from the settings in flash, so calibrate with the clock firmware first; without PHASE the picture is rotated (5.6° a step).
- `make play V=<video file>` (or `V=life`, `V=test`; more options with `ARGS=`, see [tools/play.js](tools/play.js)): ffmpeg decodes the video on the Mac. The rings go to the Pico over USB, about 16 KB per frame, 820 KB/s. `--preview f.pgm` writes one frame as the phosphor would show it, without a Pico.
- `make ard`, `make zdf`: live TV on the scope and on the Mac, in an ffplay window with sound (for a file: `make play V=clip.mp4 ARGS=--mac`). Examples for the options are at the top of the [Makefile](Makefile). Both get the same download, and the scope follows the window's clock. Closing the window stops both. The scope shows the middle of the picture, cropped to a circle.
- **Without the circle generator:** [simulator/video.html](../../simulator/video.html) does the same encoding in the browser and draws the result as the tube would show it. Use a dropped video, the webcam or a test picture. Sliders set the rings, gamma, spot size and Z-input speed. It runs on its own: open the file. No Pico is needed.

The encoder is shared: [simulator/js/ringvideo.js](../../simulator/js/ringvideo.js).
