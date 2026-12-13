# scope-video (experiment)

A separate Pico 2 W firmware for the controller board that plays real video on the circle generator as filled rings. It replaces the clock while it is flashed; `make flash` in [../controller](../controller/README.md) brings the clock back.

Each frame is up to 256 concentric rings round the middle. Each ring is one orbit of 32 µs, cut into 256 steps of 125 ns. The BLANK line (Z) switches each step on or off. The orbit runs at 8 MHz (the system clock is 160 MHz). The rings sweep out and back, so each ring is drawn twice per sweep. 128 rings take 8.2 ms out and back, which gives 122 Hz on the tube. The inner rings light fewer of their steps, so the picture is equally bright everywhere. Grey comes from error diffusion along and across the rings.

- `make build`, `make flash`: the firmware. It starts with a test picture.
- `make play V=<video file>` (or `V=life`, `V=test`; more options with `ARGS=`, see [tools/play.js](tools/play.js)): ffmpeg decodes the video on the Mac. The rings go to the Pico over USB, about 4 KB per frame. `--preview f.pgm` writes one frame as the phosphor would show it, without a Pico.
- **Without the circle generator:** [simulator/video.html](../../simulator/video.html) does the same encoding in the browser and draws the result as the tube would show it. Use a dropped video, the webcam or a test picture. Sliders set the rings, gamma, spot size and Z-input speed. It runs on its own: open the file. No Pico is needed.

The encoder is shared: [simulator/js/ringvideo.js](../../simulator/js/ringvideo.js).
