#!/usr/bin/env node
// Check .sid files with the simulator's own SID emulation (js/sid-worklet.js, with the firmware's C64
// emulator from js/c64-wasm.js) and say why one doesn't play.
//
//   node simulator/tools/sid-check.js tune.sid [more.sid …] [--seconds 10] [--song 2]
//
// For each file: the header, then what happened when init and play ran (unsupported opcodes,
// ROM calls, routines that never return, a second SID, NMI samples …), and how loud the result was.
'use strict';
const fs = require('fs'), path = require('path');

const args = process.argv.slice(2), files = [];
let seconds = 10, song = 0;
for (let i = 0; i < args.length; i++) {
  if (args[i] === '--seconds') seconds = +args[++i];
  else if (args[i] === '--song') song = +args[++i];
  else files.push(args[i]);
}
if (!files.length) { console.log('usage: node sid-check.js file.sid [more.sid …] [--seconds 10] [--song n]'); process.exit(1); }

const RATE = 44100;
const src = fs.readFileSync(path.join(__dirname, '../js/sid-worklet.js'), 'utf8');
let msgs = [];
class Port { constructor() { this.port = { postMessage: m => msgs.push(m), onmessage: null }; } }
const E = new Function('AudioWorkletProcessor', 'registerProcessor', 'sampleRate', src + '\nreturn sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor);')(Port, () => {}, RATE);
const hex = v => '$' + v.toString(16).toUpperCase().padStart(4, '0');
const WASM = Buffer.from(require('../js/c64-wasm.js'), 'base64');   // the firmware's C64 emulator

let bad = 0;
for (const f of files) {
  console.log(`\n== ${f}`);
  let buf;
  try { buf = fs.readFileSync(f); } catch (e) { console.log('   cannot read: ' + e.message); bad++; continue; }
  const ab = buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.length);
  let t;
  try { t = E.parsePSID(ab); } catch (e) { console.log('   header: ' + e.message); bad++; continue; }
  console.log(`   ${t.rsid ? 'RSID' : 'PSID'} v${t.ver}  "${t.name}" by ${t.author || '?'} (${t.released || '?'})`);
  console.log(`   load ${hex(t.load)}-${hex(Math.min(0xFFFF, t.load + t.data.length - 1))}  init ${hex(t.init)}  play ${t.play ? hex(t.play) : 'none (interrupt)'}  ` +
    `songs ${t.songs} (start ${t.start})  ${t.ntsc ? 'NTSC' : 'PAL'}  ${t.model}${t.extraSids.length ? '  extra SIDs at ' + t.extraSids.map(hex).join(', ') : ''}`);

  msgs = [];
  const p = new E.SidPlayer();
  p.cmd({ cmd: 'wasm', bytes: WASM, sync: true });
  p.cmd({ cmd: 'load', data: ab });
  if (song) p.cmd({ cmd: 'song', n: song });
  const err = msgs.find(m => m.type === 'error');
  if (err) { console.log('   load failed: ' + err.msg); bad++; continue; }
  const L = new Float32Array(128), R = new Float32Array(128);
  let sum = 0, peak = 0, n = 0, quietUntil = -1;
  for (let i = 0; i < seconds * RATE / 128; i++) {
    p.process([], [[L, R]]);
    for (const v of L) { sum += v * v; peak = Math.max(peak, Math.abs(v)); n++; }
    if (quietUntil < 0 && peak > .01) quietUntil = n / RATE;
  }
  const rms = Math.sqrt(sum / n), info = msgs.filter(m => m.type === 'info').pop();
  const diag = msgs.filter(m => m.type === 'diag').pop();
  console.log(`   song ${info ? info.song : '?'}: ${info ? info.play : '?'}, ${info ? info.hz.toFixed(2) : '?'} Hz, ${p.c64.sidWrites} SID writes, ` +
    `level rms ${rms.toFixed(3)} peak ${peak.toFixed(3)}${quietUntil > 0 ? `, first sound after ${quietUntil.toFixed(2)} s` : ''}`);
  const notes = diag ? diag.notes : [];
  const silent = rms < .01;
  if (silent) notes.unshift(`SILENT: almost no output in ${seconds} s`);
  if (notes.length) { console.log('   problems:'); for (const t of notes) console.log('   - ' + t); }
  else console.log('   no problems found');
  if (silent) bad++;
}
console.log(`\n${files.length - bad} of ${files.length} played${bad ? `, ${bad} did not` : ''}.`);
