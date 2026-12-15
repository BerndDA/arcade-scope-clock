// Ring video: a picture as filled rings for the scope-video firmware (firmware/scope-video), shared by
// its player (tools/play.js, Node) and video.html (the same in the browser, drawn as the phosphor
// would show it).
//
// A frame is `rings` concentric rings around the middle of a square picture, ring i at
// (i + 0.5) / rings of the half width, each cut into `steps` steps (256 in the firmware: 125 ns
// each). Step k runs from phase k / steps of a turn, the beam at (-r cos phi, r sin phi): step 0
// starts at the leftmost point and the beam runs clockwise over the top. Bit k of ring i is byte
// i * steps / 8 + k / 8, bit k % 8.
//
// Brightness: a ring of radius r is lit as long as the outer one but is shorter, so it would glow
// brighter by R / r; each ring's light is scaled by r / R before dithering (the inner rings light
// fewer of their steps). Dithering: error diffusion along the ring (on into the next one: the beam
// goes round) and outwards to the next ring at the same angle. The error starts at random values (zeros leave a dark hole
// in the middle) and the threshold gets some noise, both new in every frame: the dots change places,
// and the eye averages several frames into a smoother grey.
(function (root) {
  'use strict';

  // o: rings, steps (256), px (the picture's side), gamma (1.6), bw, invert,
  // noise (0.5: the threshold's, peak to peak; 0: none)
  function makeEncoder(o) {
    const RINGS = o.rings, STEPS = o.steps || 256, PX = o.px;
    const GAMMA = o.gamma === undefined ? 1.6 : o.gamma;
    const NOISE = o.bw ? 0 : o.noise === undefined ? 0.5 : o.noise;
    let seed = 1;
    const rnd = () => {   // -0.5 .. 0.5, xorshift32
      seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5;
      return (seed >>> 0) / 4294967296 - 0.5;
    };
    const samp = new Float32Array(RINGS * STEPS * 2);
    for (let i = 0; i < RINGS; i++) {
      const r = (i + 0.5) / RINGS;
      for (let k = 0; k < STEPS; k++) {
        const phi = (k + 0.5) * 2 * Math.PI / STEPS;
        samp[2 * (i * STEPS + k)] = (-r * Math.cos(phi) + 1) / 2 * (PX - 1);
        samp[2 * (i * STEPS + k) + 1] = (1 - r * Math.sin(phi)) / 2 * (PX - 1);
      }
    }
    const lut = new Float32Array(256);
    for (let g = 0; g < 256; g++) {
      let v = g / 255;
      if (o.invert) v = 1 - v;
      if (o.bw) v = v >= 0.5 ? 1 : 0;
      lut[g] = Math.pow(v, GAMMA);
    }
    const bits = new Uint8Array(RINGS * STEPS / 8), errOut = new Float32Array(STEPS);

    // img: PX x PX grey bytes; returns bits (the same array each time)
    function encode(img) {
      bits.fill(0);
      for (let k = 0; k < STEPS; k++) errOut[k] = rnd();
      let run = 0;
      const rb = STEPS / 8;
      for (let i = 0; i < RINGS; i++) {
        const light = (i + 0.5) / RINGS;
        for (let k = 0; k < STEPS; k++) {
          const sx = samp[2 * (i * STEPS + k)], sy = samp[2 * (i * STEPS + k) + 1];
          const x0 = sx | 0, y0 = sy | 0, fx = sx - x0, fy = sy - y0;
          const x1 = Math.min(x0 + 1, PX - 1), y1 = Math.min(y0 + 1, PX - 1);
          const g = (img[y0 * PX + x0] * (1 - fx) + img[y0 * PX + x1] * fx) * (1 - fy) +
                    (img[y1 * PX + x0] * (1 - fx) + img[y1 * PX + x1] * fx) * fy;
          const v = lut[g | 0] * light + 0.6 * run + 0.4 * errOut[k];
          const on = v >= 0.5 + NOISE * rnd();
          if (on) bits[i * rb + (k >> 3)] |= 1 << (k & 7);
          run = v - (on ? 1 : 0);
          errOut[k] = run;
        }
      }
      return bits;
    }
    return { rings: RINGS, steps: STEPS, px: PX, bits, encode };
  }

  const api = { makeEncoder };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.RingVideo = api;
})(this);
