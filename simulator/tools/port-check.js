#!/usr/bin/env node
// Compares the simulator's scenes as they were in JavaScript (from a git revision) with the
// firmware's C port (firmware/common/scope, as js/scope-wasm.js), orbit by orbit.
//
//   node simulator/tools/port-check.js [--ref <git revision>] [-v]
//
// --ref names a revision that still has the JavaScript versions (default below: the last one
// before the port). The C code computes in float, the JavaScript in double, so codes may differ
// by one step where a value sits on a rounding edge; anything more is reported as a mismatch.
'use strict';
const { execFileSync } = require('child_process');
const path = require('path');

const args = process.argv.slice(2);
let ref = 'a5f1cae', verbose = false;
for (let i = 0; i < args.length; i++) {
  if (args[i] === '--ref') ref = args[++i];
  else if (args[i] === '-v') verbose = true;
}
const root = path.join(__dirname, '../..');
const git = f => execFileSync('git', ['show', `${ref}:simulator/js/${f}`], { cwd: root, encoding: 'utf8' });
const here = f => require('fs').readFileSync(path.join(__dirname, '../js', f), 'utf8');

// The simulator state both sides read
const S = { h12: false, chip: '6581', sound: true };
const audio = { on: true, viz: null, info: null };

// Old: display.js and scenes.js from git, in one scope
const OLD = new Function('S', 'audio', git('display.js') + git('scenes.js') +
  '\nreturn { DisplayList, sceneDigital, sceneAnalog, sceneTest, sceneSound, FONT };')(S, audio);
// New: the WebAssembly through the simulator's own wrapper
const NEW = new Function('S', 'audio', 'SCOPE_WASM', here('display.js') + here('scenes.js') +
  '\nreturn { DisplayList, sceneDigital, sceneAnalog, sceneTest, sceneSound, scopeReady, fontChars, get SW() { return SW; } };')(
  S, audio, require('../js/scope-wasm.js'));

// Orbits look the same when only the mux differs on an axis of size 0
const muxKey = it => it.mux === 0 ? 'C' : it.sy === 0 ? 'Z' : it.sx === 0 ? 'V' : it.mux === 1 ? 'S' : 'N';
const stats = { cases: 0, orbits: 0, exact: 0, near: 0, edge: 0, bad: 0, countBad: 0 };
// The Sound scene samples its waveform over exactly two periods of the lowest voice, so samples 32 and 64 sit
// on a saw or pulse edge, where float and double can land on different sides: a waveform segment
// (same x, y within the waveform's band) that differs only there is counted on its own.
const WAVE_PY = [Math.round(1.27 / 2 * 4095) - 4, Math.round(1.67 / 2 * 4095) + 4];
const waveEdge = (name, x, y) => name.startsWith('sound') && x.sx === y.sx && x.px === y.px &&
  [x.py, y.py].every(p => p >= WAVE_PY[0] && p <= WAVE_PY[1]);
const fails = [];
function compare(name, a, b) {
  stats.cases++;
  if (a.length !== b.length) { stats.countBad++; fails.push(`${name}: ${a.length} orbits in JS, ${b.length} in C`); return; }
  for (let i = 0; i < a.length; i++) {
    const x = a[i], y = b[i];
    stats.orbits++;
    const d = Math.max(Math.abs(x.sx - y.sx), Math.abs(x.sy - y.sy), Math.abs(x.px - y.px), Math.abs(x.py - y.py), Math.abs(x.orbits - y.orbits));
    const same = muxKey(x) === muxKey(y) && x.mask === y.mask && Math.abs(x.pathLen - y.pathLen) <= 1e-4 * Math.max(1, x.pathLen);
    if (same && d === 0) stats.exact++;
    else if (same && d <= 1) stats.near++;
    else if (waveEdge(name, x, y)) stats.edge++;
    else {
      stats.bad++;
      if (fails.length < 40) fails.push(`${name} #${i}: JS ${JSON.stringify(pick(x))}\n${' '.repeat(name.length + 6)}C  ${JSON.stringify(pick(y))}`);
    }
  }
}
const pick = it => ({ mux: it.mux, sx: it.sx, sy: it.sy, px: it.px, py: it.py, mask: it.mask, orbits: it.orbits, pathLen: +it.pathLen.toFixed(5) });
function both(name, draw, ox = 0, oy = 0) {
  const a = new OLD.DisplayList(ox, oy), b = new NEW.DisplayList(ox, oy);
  draw(a, OLD); draw(b, NEW);
  compare(name, a.items, b.items);
}

// A seeded random for the test inputs
let seed = 12345;
const rnd = () => (seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296;

NEW.scopeReady.then(() => {
  // Font: the same characters, then every glyph and some text at several sizes and places
  const oldChars = Object.keys(OLD.FONT), newChars = NEW.fontChars();
  const missing = oldChars.filter(c => !newChars.includes(c)), extra = newChars.filter(c => !oldChars.includes(c));
  if (missing.length || extra.length) fails.push(`font: missing in C: ${missing.join(' ')}  only in C: ${extra.join(' ')}`);
  if (oldChars.join('') !== newChars.join('')) fails.push('font: the characters come in another order');
  for (const ch of oldChars) for (const h of [.07, .13, .36, .84]) {
    const x = rnd() * .4 - .2, y = rnd() * .4 - .2;
    both(`glyph ${ch} h=${h}`, dl => dl.text(ch, x, y, h));
  }
  for (const str of ['12:34:56', 'MON 07.12.2026', 'Grüße, Œuvre! «ça»', 'PRESS FIRE', 'x?y€ß', 'ABC xyz 0123456789', 'Ÿÿ ŷ ~']) {
    both(`text "${str}"`, dl => dl.text(str, 0, .1, .12));
    both(`text "${str}" bright`, dl => dl.text(str, .3, -.2, .07, .35), .02, -.03);
  }
  // Shapes: lines in all directions (axis-parallel ones too), ellipses with masks
  for (let k = 0; k < 400; k++) {
    const x1 = rnd() * 2 - 1, y1 = rnd() * 2 - 1, r = rnd();
    const x2 = r < .1 ? x1 : rnd() * 2 - 1, y2 = r > .9 ? y1 : rnd() * 2 - 1, b = rnd() < .2 ? .35 : 1;
    both(`line ${k}`, dl => dl.line(x1, y1, x2, y2, b), .03 * Math.sin(k), .03 * Math.cos(k));
    const cx = rnd() * 2 - 1, cy = rnd() * 2 - 1, rx = rnd() * .9, ry = r < .5 ? rx : rnd() * .9, m = Math.floor(rnd() * 256);
    both(`ellipse ${k}`, dl => dl.ellipse(cx, cy, rx, ry, m));
  }
  // Clock faces: times across a day, with fractions of a second, in 24 and 12 hours
  for (let k = 0; k < 600; k++) {
    const d = new Date(2026, Math.floor(rnd() * 12), 1 + Math.floor(rnd() * 28), Math.floor(rnd() * 24), Math.floor(rnd() * 60), Math.floor(rnd() * 60), Math.floor(rnd() * 1000));
    S.h12 = k % 2 === 1;
    both(`digital ${d.toISOString()} h12=${S.h12}`, (dl, M) => M.sceneDigital(dl, d), .02, -.01);
    both(`analog ${d.toISOString()}`, (dl, M) => M.sceneAnalog(dl, d));
  }
  S.h12 = false;
  both('test', (dl, M) => M.sceneTest(dl));
  // Sound: off, idle, driver, tunes with random registers (no noise: its waveform is random on both sides), digis
  audio.on = false; audio.viz = null;
  for (const snd of [true, false]) { S.sound = snd; both(`sound off (sound=${snd})`, (dl, M) => M.sceneSound(dl, .016)); }
  audio.on = true;
  for (let k = 0; k < 300; k++) {
    const regs = Array.from({ length: 25 }, () => Math.floor(rnd() * 256));
    for (let i = 0; i < 3; i++) regs[i * 7 + 4] &= 0x7F;
    if (k % 5 === 0) regs[0x18] |= 0x0F;
    const env = [0, 1, 2].map(() => rnd() < .2 ? 0 : rnd() * 255);
    const mode = ['idle', 'driver', 'tune'][k % 3];
    audio.viz = { regs, env, mode };
    if (k % 4 === 3) {
      const digi = new Uint8Array(256), bits = k % 8 === 3 ? 3 : 15;
      for (let j = 0; j < 256; j++) digi[j] = Math.floor(rnd() * (bits + 1));
      Object.assign(audio.viz, { digi, digiRate: 22050 });
    }
    audio.info = mode === 'tune' ? { mode: 'tune', name: k % 6 === 2 ? '  Ein  Lied~über   «Café» and a very long name to cut' : 'Commando', author: 'Rob Hubbard' } : { mode };
    S.chip = k % 2 ? '8580' : '6581';
    both(`sound ${k} (${mode}${audio.viz.digi ? ', digi' : ''})`, (dl, M) => M.sceneSound(dl, .016));
  }

  console.log(`${stats.cases} cases, ${stats.orbits} orbits: ${stats.exact} the same, ${stats.near} one step off (float rounding), ` +
    `${stats.edge} waveform samples on an edge, ${stats.bad} different; ${stats.countBad} cases with another number of orbits`);
  for (const f of fails.slice(0, verbose ? 1e9 : 15)) console.log('  ' + f);
  if (fails.length > 15 && !verbose) console.log(`  … ${fails.length - 15} more (-v)`);
  process.exit(fails.length ? 1 : 0);
});
