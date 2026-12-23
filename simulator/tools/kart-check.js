// kart.html's program without the page (js/kart-wasm.js): the user's ROM in, the twenty tracks traced, the tests' run
// into the first race. Its tracks and its SID writes beside those of firmware/kart's own programs on the Mac (make check
// there first), which have the original boot ROM; the best times over a restart.  node simulator/tools/kart-check.js
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const ROOT = path.join(__dirname, '../..'), H = path.join(ROOT, 'firmware/kart/build-host');
const W = new WebAssembly.Instance(new WebAssembly.Module(Buffer.from(require('../js/kart-wasm.js'), 'base64')), {}).exports;
const mem = (p, n) => new Uint8Array(W.memory.buffer, p, n);
let bad = 0;
const check = (ok, what) => { console.log((ok ? 'ok    ' : 'WRONG ') + what); bad += !ok; };

mem(W.rom_buf(), W.rom_size()).set(fs.readFileSync(path.join(H, 'kart.sfc')));
const t0 = Date.now();
let traced = 0;
for (let k = 0; k < W.tracks(); k++) traced += W.trace(k) ? 1 : 0;
check(traced === 20, `${traced} of 20 tracks traced in ${Date.now() - t0} ms`);
// (a point may be another one: which of two as good ones stays when a line is thinned is a matter of rounding)
const mac = fs.readFileSync(path.join(H, 'tracks.bin')), ours = Buffer.from(mem(W.track_data(), W.track_bytes()));
let off = 0, far = 0;
if (mac.length === ours.length) for (let i = 0; i < mac.length; i += 4) if (mac.readUInt32LE(i) !== ours.readUInt32LE(i)) { off++; far = Math.max(far, Math.abs(mac.readFloatLE(i) - ours.readFloatLE(i))); }
check(mac.length === ours.length && off < 40, `the tracks are the Mac's: ${off} of ${mac.length / 4} numbers differ, by at most ${far}`);

// test/game.h's run, as keys
const keys = n => ((n >= 420 && n < 1560 && (n - 420) % 90 < 8) || n >= 1960 ? 0x8000 : 0) | (n >= 485 && n < 490 ? 0x800 : 0) | (n > 2300 && n % 50 < 12 ? 0x200 : 0);
const FRAMES = 3600, notes = [], reg = new Uint8Array(32);
const note = (l, r, us, a, v) => { if (a < 21 && a % 7 === 4 && v & 1 && !(r[a] & 1)) l.push({ t: us / 1e6, k: (a - 4) / 7, hz: r[a - 4] | r[a - 3] << 8 }); r[a] = v; };
W.power_on(); W.dl_round(0); W.dl_gain(1, 1);
let most = 0, race = 0, empty = 0;
const t1 = Date.now();
for (let n = 1; n <= FRAMES; n++) {
  W.frame(keys(n), (n - 1) * 16639, 1);
  W.draw();
  most = Math.max(most, W.dl_count()); race += W.race(); empty += n > 300 && !W.dl_count();
  const m = new Uint32Array(W.memory.buffer, W.sid_writes(), 2 * W.sid_count());
  for (let i = 0; i < m.length; i += 2) note(notes, reg, m[i], m[i + 1] >> 8, m[i + 1] & 255);
}
const ms = (Date.now() - t1) / FRAMES;
check(race > 1500 && !empty, `${FRAMES} frames, ${race} of them in the race, at most ${most} strokes; ${ms.toFixed(2)} ms a frame with its picture`);
const arg = [];
for (let n = 1, was = 0; n <= FRAMES; n++) { const k = keys(n); if (k !== was) arg.push(`${n}:${(k & 0x8000 ? 'B' : '') + (k & 0x800 ? 'u' : '') + (k & 0x200 ? 'l' : '') || '-'}`); was = k; }
execFileSync(path.join(H, 'sound'), [path.join(H, 'kart.sfc'), path.join(H, 'ipl.bin'), FRAMES, 1, path.join(H, 'web'), ...arg], { stdio: 'ignore' });
const theirs = [], r2 = new Uint8Array(32);
for (const l of fs.readFileSync(path.join(H, 'web.sid'), 'utf8').trim().split('\n')) { const [t, a, v] = l.split(' ').map(Number); note(theirs, r2, t, a, v); }
// Bass and melody. A loading takes a frame more or less with another boot ROM, and a menu may then take only the next
// press of the key, 1.5 s later: so each 5 s find their own place
const A = theirs.filter(n => n.k < 2), B = notes.filter(n => n.k < 2);
let best = 0, of = 0;
for (let from = 0; from < FRAMES / 60 - 5; from += 5) {
  const part = A.filter(n => n.t >= from && n.t < from + 5);
  let most = 0;
  for (let s = -2; s <= 2; s += .01) most = Math.max(most, part.filter(n => B.some(m => m.k === n.k && Math.abs(m.t - n.t - s) < .03 && Math.abs(m.hz / n.hz - 1) < .03)).length);
  best += most; of += part.length;
}
check(of > 300 && best > .9 * of, `sound: ${best} of ${of} notes (bass, melody) as with the original boot ROM`);

// the best times: written in a time trial's menu (scenes.js: trial), there again after a restart
const trial = {}; for (const k of require('./mario-kart/scenes.js').RUNS.trial.keys) { const m = /^(\d+):(.*)$/.exec(k); if (m) trial[m[1]] = [...m[2]].reduce((b, c) => b | (c === '-' ? 0 : 0x8000 >> 'BYsSudlrAXLR'.indexOf(c)), 0); }
const run = saved => { W.power_on(); if (saved) mem(W.sram_buf(), 2048).set(saved); let pad = 0; for (let n = 1; n <= 1300; n++) { pad = trial[n] ?? pad; W.frame(pad, n * 16639, 0); } return Buffer.from(mem(W.sram_buf(), 2048)); };
const first = run(), mark = Buffer.from(first);
check(first.some(b => b), 'the game writes its table of best times');
check(run(mark).equals(mark), 'and takes it back after a restart');
process.exit(bad ? 1 : 0);
