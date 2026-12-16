// Ring video: a picture as filled rings for the clock's VIDEO scene, shared by
// its player (firmware/controller/tools/play.js, Node) and video.html (the same in the browser, drawn as the phosphor
// would show it).
//
// A frame is `rings` concentric rings around the middle of a square picture, ring i at
// (i + 0.5) / rings of the half width, each cut into `steps` steps (512 on the clock: 62.5 ns
// each, or 256). Step k runs from phase k / steps of a turn, the beam at (-r cos phi, r sin phi): step 0
// starts at the leftmost point and the beam runs clockwise over the top. Bit k of ring i is byte
// i * steps / 8 + k / 8, bit k % 8.
//
// Brightness: a ring of radius r is lit as long as the outer one but is shorter, so it would glow
// brighter by R / r; each ring's light is scaled by r / R before dithering (the inner rings light
// fewer of their steps). Dithering: error diffusion along the ring (on into the next one: the beam
// goes round) and outwards to the next ring at the same angle. The error starts at random values (zeros leave a dark hole
// in the middle) and the threshold gets some noise, both new in every frame: the dots change places,
// and the eye averages several frames into a smoother grey.
// lines: the same orbits as flat ellipses, one below the other from the top: the beam runs to the
// right a little above the orbit's middle and back to the left a little below it, so `rings` orbits
// give twice as many lines. The beam is fastest in the middle of a line and slows down at its ends,
// so the light there goes with |sin phi|. The picture may be wider than high (px x py).
(function (root) {
  'use strict';

  // The flat ellipse's half height, in orbits' pitches: its lines, a quarter pitch off at the
  // ellipse's mean height (2 / pi), are evenly spaced
  const LINE_E = 0.25 * Math.PI / 2;

  // o: rings, steps (256), px (the picture's side, or its width with py its height), lines,
  // phase (0: degrees of the orbit the beam is ahead of its step; the output's delays), gamma (1.6), bw, invert,
  // noise (0.5: the threshold's, peak to peak; 0: none)
  function makeEncoder(o) {
    const RINGS = o.rings, STEPS = o.steps || 256, PX = o.px, PY = o.py || o.px, LINES = !!o.lines;
    const GAMMA = o.gamma === undefined ? 1.6 : o.gamma;
    const NOISE = o.bw ? 0 : o.noise === undefined ? 0.5 : o.noise;
    let seed = 1;
    const rnd = () => {   // -0.5 .. 0.5, xorshift32
      seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5;
      return (seed >>> 0) / 4294967296 - 0.5;
    };
    const samp = new Float32Array(RINGS * STEPS * 2);
    const light = new Float32Array(RINGS * STEPS);
    function setPhase(deg) {
      for (let i = 0; i < RINGS; i++) {
        const r = (i + 0.5) / RINGS;
        for (let k = 0; k < STEPS; k++) {
          const phi = (k + 0.5) * 2 * Math.PI / STEPS + deg * Math.PI / 180, j = i * STEPS + k;
          const x = LINES ? -Math.cos(phi) : -r * Math.cos(phi);
          const y = LINES ? 1 - 2 * r + 2 * LINE_E / RINGS * Math.sin(phi) : r * Math.sin(phi);
          samp[2 * j] = (x + 1) / 2 * (PX - 1);
          samp[2 * j + 1] = Math.min(PY - 1, Math.max(0, (1 - y) / 2 * (PY - 1)));
          light[j] = LINES ? Math.abs(Math.sin(phi)) : r;
        }
      }
    }
    setPhase(o.phase || 0);
    const lut = new Float32Array(256);
    for (let g = 0; g < 256; g++) {
      let v = g / 255;
      if (o.invert) v = 1 - v;
      if (o.bw) v = v >= 0.5 ? 1 : 0;
      lut[g] = Math.pow(v, GAMMA);
    }
    const bits = new Uint8Array(RINGS * STEPS / 8), errOut = new Float32Array(STEPS);

    // img: PX x PY grey bytes; returns bits (the same array each time)
    function encode(img) {
      bits.fill(0);
      for (let k = 0; k < STEPS; k++) errOut[k] = rnd();
      let run = 0;
      const rb = STEPS / 8;
      for (let i = 0; i < RINGS; i++) {
        for (let k = 0; k < STEPS; k++) {
          const sx = samp[2 * (i * STEPS + k)], sy = samp[2 * (i * STEPS + k) + 1];
          const x0 = sx | 0, y0 = sy | 0, fx = sx - x0, fy = sy - y0;
          const x1 = Math.min(x0 + 1, PX - 1), y1 = Math.min(y0 + 1, PY - 1);
          const g = (img[y0 * PX + x0] * (1 - fx) + img[y0 * PX + x1] * fx) * (1 - fy) +
                    (img[y1 * PX + x0] * (1 - fx) + img[y1 * PX + x1] * fx) * fy;
          const v = lut[g | 0] * light[i * STEPS + k] + 0.6 * run + 0.4 * errOut[k];
          const on = v >= 0.5 + NOISE * rnd();
          if (on) bits[i * rb + (k >> 3)] |= 1 << (k & 7);
          run = v - (on ? 1 : 0);
          errOut[k] = run;
        }
      }
      return bits;
    }
    return { rings: RINGS, steps: STEPS, px: PX, bits, encode, setPhase };
  }

  const api = { makeEncoder, LINE_E };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.RingVideo = api;
})(this);
