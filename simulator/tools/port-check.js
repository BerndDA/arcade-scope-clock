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
const NEW = new Function('S', 'audio', 'SCOPE_WASM', here('display.js') + here('scenes.js') + here('core-guard.js') + here('runner.js') + here('ring-diver.js') +
  '\nreturn { DisplayList, sceneDigital, sceneAnalog, sceneTest, sceneSound, scopeReady, fontChars, game, runner, diver, get SW() { return SW; } };')(
  S, audio, require('../js/scope-wasm.js'));

// Games, old: their JS with Math.random from a second instance of the C generator, so both sides
// draw the same random numbers as long as they ask in the same order
const WASM = Buffer.from(require('../js/scope-wasm.js'), 'base64');
const RNG = new WebAssembly.Instance(new WebAssembly.Module(WASM), {}).exports;
const oldMath = Object.create(Math, { random: { value: () => RNG.randf_scope() } });
const OLD_GAMES = new Function('S', 'audio', 'Math', git('display.js') + git('core-guard.js') + git('runner.js') + git('ring-diver.js') +
  '\nreturn { DisplayList, game, runner, diver };')(S, audio, oldMath);

// Orbits look the same when only the mux differs on an axis of size 0
const muxKey = it => it.mux === 0 ? 'C' : it.sy === 0 ? 'Z' : it.sx === 0 ? 'V' : it.mux === 1 ? 'S' : 'N';
function classify(name, x, y, tol) {
  const d = Math.max(Math.abs(x.sx - y.sx), Math.abs(x.sy - y.sy), Math.abs(x.px - y.px), Math.abs(x.py - y.py), Math.abs(x.orbits - y.orbits));
  // A line 0 or 1 DAC step from flat or upright: rising, falling or flat look the same
  const thin = x.mux !== 0 && y.mux !== 0 && (Math.min(x.sx, y.sx) === 0 && Math.abs(x.sx - y.sx) <= 1 || Math.min(x.sy, y.sy) === 0 && Math.abs(x.sy - y.sy) <= 1);
  const same = (muxKey(x) === muxKey(y) || thin) && x.mask === y.mask && Math.abs(x.pathLen - y.pathLen) <= 1e-4 * Math.max(1, x.pathLen);
  if (same && d === 0) return 'exact';
  if (same && d <= 1) return 'near';
  if (waveEdge(name, x, y)) return 'edge';
  if (tol && muxKey(x) === muxKey(y) && x.mask === y.mask && Math.abs(x.orbits - y.orbits) <= 1 &&
    Math.max(Math.abs(x.sx - y.sx), Math.abs(x.sy - y.sy)) <= 16 && Math.max(Math.abs(x.px - y.px), Math.abs(x.py - y.py)) <= 2) return 'drift';
  return 'bad';
}
const stats = { cases: 0, orbits: 0, exact: 0, near: 0, edge: 0, drift: 0, bad: 0, countBad: 0 };
// The Sound scene samples its waveform over exactly two periods of the lowest voice, so samples 32 and 64 sit
// on a saw or pulse edge, where float and double can land on different sides: a waveform segment
// (same x, y within the waveform's band) that differs only there is counted on its own.
const WAVE_PY = [Math.round(1.27 / 2 * 4095) - 4, Math.round(1.67 / 2 * 4095) + 4];
const waveEdge = (name, x, y) => name.startsWith('sound') && x.sx === y.sx && x.px === y.px &&
  [x.py, y.py].every(p => p >= WAVE_PY[0] && p <= WAVE_PY[1]);
const fails = [], gameLines = [];
// In the games, animations that follow the game time (a pulsing core, spinning rings) drift a few
// DAC steps as float and double add up the time differently: same shape, a little off. tol allows that.
function compare(name, a, b, quiet, tol) {
  stats.cases++;
  let ok = true;
  if (a.length !== b.length) {
    stats.countBad++;
    if (!quiet) fails.push(`${name}: ${a.length} orbits in JS, ${b.length} in C`);
    return false;
  }
  for (let i = 0; i < a.length; i++) {
    const x = a[i], y = b[i];
    stats.orbits++;
    const k = classify(name, x, y, tol);
    if (k !== 'bad') stats[k]++;
    else {
      stats.bad++; ok = false;
      if (!quiet && fails.length < 40) fails.push(`${name} #${i}: JS ${JSON.stringify(pick(x))}\n${' '.repeat(name.length + 6)}C  ${JSON.stringify(pick(y))}`);
    }
  }
  return ok;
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
  // The test pattern; since 2026-12-20 the C one ends with the scope screen's corners, 8 strokes the JS never had
  { const a = new OLD.DisplayList(0, 0), b = new NEW.DisplayList(0, 0);
    OLD.sceneTest(a); NEW.sceneTest(b);
    compare('test', a.items, b.items.slice(0, Math.max(0, b.items.length - 8))); }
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

  // Games: runs of play and attract mode with scripted input, compared frame by frame. Float and double
  // drift apart slowly: when a collision or a timer then fires a frame earlier on one side, the games part
  // ways for good, so each run counts how long the two stayed alike.
  // Players: CORE GUARD turns and fires in bursts; BEAM RUNNER mostly runs right and jumps, sometimes holds
  const players = {
    cg: (attract, f) => { const r = rnd(); return { left: r < .35, right: r > .65, fire: rnd() < (attract && f < 200 ? .05 : .6) }; },
    rd: (attract, f) => { const r = rnd(); return { left: r < .3, right: r > .7, fire: rnd() < (attract && f < 400 ? .02 : .3) }; },
    br: (attract, f) => { const r = rnd(); return { left: r < .15, right: r > .3, fire: rnd() < (attract && f < 300 ? .03 : .45) }; },
  };
  const games = [['CORE GUARD', OLD_GAMES.game, NEW.game, players.cg], ['BEAM RUNNER', OLD_GAMES.runner, NEW.runner, players.br],
    ['RING DIVER', OLD_GAMES.diver, NEW.diver, players.rd]];
  const evOf = { 'CORE GUARD': [OLD_GAMES.game, NEW.game], 'BEAM RUNNER': [OLD_GAMES.game, NEW.game], 'RING DIVER': [OLD_GAMES.game, NEW.game] };   // the sound queue is game.events
  for (const [title, og, ng, player] of games) {
    const [oq, nq] = evOf[title];
    const runs = 60, secs = 40, lens = [];
    let beyond = 0, alike = 0, frames = 0, evBad = 0, brief = 0;
    for (let run = 0; run < runs; run++) {
      const seed = 1 + run * 7919;
      RNG.srand_scope(seed); NEW.SW.srand_scope(seed); NEW.SW.br_scenery(0);   // the faint layer behind BEAM RUNNER's levels came after the port
      const attract = run % 3 === 0;
      og.reset(attract); ng.reset(attract); oq.events.length = nq.events.length = 0;
      // A difference for a frame or two (a rock crosses the edge of the picture a frame earlier) is
      // brief; one that lasts half a second means the games went separate ways.
      let inp = { left: false, right: false, fire: false }, hold = 0, f = 0, streak = 0, firstBad = -1, parted = -1;
      for (; f < secs * 50; f++) {
        if (--hold <= 0) {   // a player: turns, holds still, fires in bursts
          inp = player(attract, f);
          hold = 1 + Math.floor(rnd() * 25);
        }
        // Not exactly 0.02: the timers (0.8 s to the first rock …) would hit 0 on the dot, and float and double
        // land on different sides of it
        const dt = run % 4 === 1 ? .012 + rnd() * .038 : .0201;
        og.update(dt, inp); ng.update(dt, inp);
        const a = new OLD_GAMES.DisplayList(), b = new NEW.DisplayList();
        // BEAM RUNNER has more than the JavaScript's two levels since 2026-12-25, and goes on from the level reached
        // after GAME OVER: compared up to there
        if (ng === NEW.runner && (NEW.SW.br_level() > 1 || NEW.SW.br_level() === 1 && ng.state === 'over')) { beyond++; break; }
        og.draw(a); ng.draw(b);
        frames++;
        const sameEv = oq.events.join() === nq.events.join();
        if (!sameEv) evBad++;
        const ok = compare(`${title} run ${run} frame ${f}`, a.items, b.items, true, true) && sameEv;
        if (!ok && verbose && streak === 0) {
          console.log(`  ${title} run ${run} frame ${f} (${(f / 50).toFixed(1)} s) differs` + (sameEv ? '' : `: sounds JS ${oq.events} C ${nq.events}`));
          const x = a.items, y = b.items;
          for (let i = 0, shown = 0; i < Math.max(x.length, y.length) && shown < 4; i++)
            if (x.length !== y.length || classify(title, x[i], y[i], true) === 'bad') {
              shown++;
              console.log(`     #${i} JS ${x[i] ? JSON.stringify(pick(x[i])) : '-'}\n         C  ${y[i] ? JSON.stringify(pick(y[i])) : '-'}`);
            }
        }
        oq.events.length = nq.events.length = 0;
        if (ok) { if (streak) brief++; streak = 0; continue; }
        if (!streak) firstBad = f;
        if (++streak >= 25) { parted = firstBad; break; }
      }
      if (parted < 0) alike++; else lens.push(parted / 50);

    }
    lens.sort((x, y) => x - y);
    const gameLine = `${title}: ${runs} runs of ${secs} s (${frames} frames): ${alike} alike throughout` +
      (lens.length ? `, ${lens.length} parted after ${lens.map(x => x.toFixed(1)).join(', ')} s` : '') + `; ${brief} brief differences` + (beyond ? `; ${beyond} compared up to the levels added since` : '') + (evBad ? `; sound events differed in ${evBad} frames` : '');
    gameLines.push(gameLine);
    if (alike < runs * .8 || lens.some(x => x < 3)) fails.push(`${title}: parted too often or too early (a porting mistake?)`);
  }

  console.log(`${stats.cases} cases, ${stats.orbits} orbits: ${stats.exact} the same, ${stats.near} one step off (float rounding), ` +
    `${stats.edge} waveform samples on an edge, ${stats.drift} game animations drifted, ${stats.bad} different; ${stats.countBad} cases with another number of orbits`);
  for (const l of gameLines) console.log(l);
  for (const f of fails.slice(0, verbose ? 1e9 : 15)) console.log('  ' + f);
  if (fails.length > 15 && !verbose) console.log(`  … ${fails.length - 15} more (-v)`);
  process.exit(fails.length ? 1 : 0);
});
