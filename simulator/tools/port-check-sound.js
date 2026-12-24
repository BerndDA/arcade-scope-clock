#!/usr/bin/env node
// Compares the clock's sound driver in C (firmware/common/sound, as the simulator's WebAssembly in
// js/c64-wasm.js) with the JavaScript driver it replaced (js/sid-worklet.js at a git revision):
// every SID write of every tick, for each effect, each chime, the demo loop and the theme, and for
// random mixes of them (effects over music, music stopped, chimes cutting in).
//   node tools/port-check-sound.js [--ref <git revision>] [-v]
// Run by `make check` in firmware/common/sound. Rebuild the WebAssembly first (make in simulator/wasm).
'use strict';
const fs = require('fs'), path = require('path'), { execSync } = require('child_process');

const args = process.argv.slice(2);
let ref = '3d18bbb', verbose = false;
for (let i = 0; i < args.length; i++) {
  if (args[i] === '--ref') ref = args[++i];
  else if (args[i] === '-v') verbose = true;
}
const root = path.join(__dirname, '../..');

// ---- The old driver: from the sound driver's heading to the processor's, run with a stand-in SID
const src = execSync(`git show ${ref}:simulator/js/sid-worklet.js`, { cwd: root, encoding: 'utf8' });
const a = src.indexOf("// ---------------------------------------------------------------- the clock's own sound driver");
const b = src.indexOf('// ---------------------------------------------------------------- the processor');
if (a < 0 || b < 0) throw new Error(`no sound driver in simulator/js/sid-worklet.js at ${ref}`);
const OLD = new Function('CLOCK', src.slice(a, b) + '\nreturn { SFX, chime, demoTune, runnerTheme, Driver };')(985248);

// ---- The new one
let log;
const ex = new WebAssembly.Instance(new WebAssembly.Module(Buffer.from(require('../js/c64-wasm.js'), 'base64')), {
  env: { drv_write: (r, v) => log.push([r, v]), sid_out: () => {}, sid_in: () => 0 },
}).exports;
if (ex._initialize) ex._initialize();
const str = p => { const m = new Uint8Array(ex.memory.buffer); let s = ''; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
const NAMES = []; for (let e = 0; e < ex.drv_sfx_count(); e++) NAMES.push(str(ex.drv_sfx_name(e)));
const missing = Object.keys(OLD.SFX).filter(n => !NAMES.includes(n));
// Effects added after the port (squish: KIWI DES SCHICKSALS) have nothing to compare with
const NEW = NAMES.filter(n => !(n in OLD.SFX)), OLD_NAMES = NAMES.filter(n => n in OLD.SFX);
const KINDS = ['q1', 'q2', 'q3', 'hour'];

// Both drivers side by side; each call returns the writes it made
function pair() {
  const oldLog = [];
  const od = new OLD.Driver({ write: (r, v) => oldLog.push([r, v & 255]) });
  ex.drv_init();
  const both = (fo, fn) => { oldLog.length = 0; log = []; fo(); fn(); return [oldLog.slice(), log]; };
  return {
    sfx: n => both(() => od.start(OLD.SFX[n]()), () => ex.drv_sfx(NAMES.indexOf(n))),
    chime: (k, h) => both(() => od.start(OLD.chime(KINDS[k], h)), () => ex.drv_chime(k, h)),
    demo: () => both(() => od.start(OLD.demoTune()), () => ex.drv_demo()),
    music: () => both(() => od.start(OLD.runnerTheme()), () => ex.drv_music(0)),
    stop: () => both(() => od.stopMusic(), () => ex.drv_stop_music()),
    clear: () => both(() => od.clear(), () => ex.drv_clear()),
    tick: () => both(() => od.tick(), () => ex.drv_tick()),
    tracks: () => [od.tracks.length, ex.drv_tracks()],
  };
}

// Float here, double in JavaScript: a frequency, pulse width or cutoff may round one step apart
const SOFT = new Set([0, 1, 2, 3, 7, 8, 9, 10, 14, 15, 16, 17, 0x15, 0x16]);
const stats = { cases: 0, ticks: 0, writes: 0, exact: 0, near: 0, bad: 0, trackBad: 0 };
const fails = [];
function compare(what, [o, n]) {
  stats.writes += o.length;
  let ok = o.length === n.length;
  for (let i = 0; ok && i < o.length; i++) {
    const [ro, vo] = o[i], [rn, vn] = n[i];
    if (ro !== rn) ok = false;
    else if (vo === vn) stats.exact++;
    else if (SOFT.has(ro) && (Math.abs(vo - vn) <= 1 || Math.abs(vo - vn) === 255)) stats.near++;
    else ok = false;
  }
  if (!ok) {
    stats.bad++;
    if (fails.length < 15 || verbose) fails.push(`${what}: JS ${JSON.stringify(o)}\n      C  ${JSON.stringify(n)}`);
  }
}
function run(what, p, ticks, each) {
  stats.cases++;
  for (let f = 0; f < ticks; f++) {
    if (each) each(f);
    compare(`${what} tick ${f}`, p.tick());
    stats.ticks++;
    const [to, tn] = p.tracks();
    if (to !== tn) { stats.trackBad++; if (fails.length < 15) fails.push(`${what} tick ${f}: ${to} tracks in JS, ${tn} in C`); }
  }
}

// Each sound alone, to its end and a little past it
for (const n of OLD_NAMES) { const p = pair(); compare(`${n} start`, p.sfx(n)); run(n, p, 120); }
for (let k = 0; k < 3; k++) { const p = pair(); compare(`chime ${KINDS[k]} start`, p.chime(k, 0)); run(`chime ${KINDS[k]}`, p, 420); }
for (let h = 0; h <= 12; h++) { const p = pair(); compare(`chime hour ${h} start`, p.chime(3, h)); run(`chime hour ${h}`, p, 1520); }
{ const p = pair(); compare('demo start', p.demo()); run('demo', p, 3 * 384); }
{ const p = pair(); compare('theme start', p.music()); run('theme', p, 3 * 1280); }

// Mixes: a seeded random player starts effects, music, chimes and the demo, stops the music
let seed = 4321;
const rnd = () => (seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296;
for (let r = 0; r < 120; r++) {
  const p = pair();
  run(`mix ${r}`, p, 3000, f => {
    const x = rnd();
    if (x < .04) compare(`mix ${r} tick ${f} sfx`, p.sfx(OLD_NAMES[Math.floor(rnd() * OLD_NAMES.length)]));
    else if (x < .043) compare(`mix ${r} tick ${f} music`, p.music());
    else if (x < .046) compare(`mix ${r} tick ${f} stop`, p.stop());
    else if (x < .0465) compare(`mix ${r} tick ${f} chime`, p.chime(Math.floor(rnd() * 4), Math.floor(rnd() * 13)));
    else if (x < .047) compare(`mix ${r} tick ${f} demo`, p.demo());
    else if (x < .0472) p.clear();
  });
}

console.log(`${stats.cases} cases, ${stats.ticks} ticks, ${stats.writes} writes: ${stats.exact} the same, ` +
  `${stats.near} one step off (float rounding), ${stats.bad} ticks different; ${stats.trackBad} ticks with another number of tracks`);
if (missing.length) console.log(`effects missing in C: ${missing.join(' ')}`);
if (NEW.length) console.log(`new in C, not compared: ${NEW.join(' ')}`);
for (const f of fails) console.log('  ' + f);
process.exit(stats.bad || stats.trackBad || missing.length ? 1 : 0);
