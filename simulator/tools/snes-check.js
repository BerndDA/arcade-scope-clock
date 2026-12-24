#!/usr/bin/env node
// SNES TUNES on the viewer's page (pico.html): what the controller sends over USB, played by the page's worklet
// (js/sid-worklet.js, js/sidkick-wasm.js), beside what the SIDKick on the bus plays. Both from make check in
// firmware/controller (test/snes_test.c), where the page comes in the middle of a song.
//   node simulator/tools/snes-check.js firmware/controller/build-host/snes-view [out.wav]
'use strict';
const fs = require('fs'), path = require('path');
const [base, wav] = process.argv.slice(2), RATE = 48000;
const src = fs.readFileSync(path.join(__dirname, '../js/sid-worklet.js'), 'utf8');
const said = [];
class Port { constructor() { this.port = { postMessage: m => said.push(m), onmessage: null }; } }
const E = new Function('AudioWorkletProcessor', 'registerProcessor', 'sampleRate', src + '\nreturn sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor);')(Port, () => {}, RATE);
const fail = s => { console.log('snes-check: ' + s); process.exit(1); };

(async () => {
  const p = new E.SidPlayer();
  p.cmd({ cmd: 'volume', v: 1 });
  p.cmd({ cmd: 'sidkick', bytes: Buffer.from(require('../js/sidkick-wasm.js'), 'base64') });
  for (let i = 0; i < 100 && !p.kick; i++) await new Promise(r => setTimeout(r, 10));
  if (!p.kick) fail(JSON.stringify(said));

  const raw = fs.readFileSync(base + '.raw'), usb = fs.readFileSync(base + '.usb'), from = raw.readUInt32LE(0);
  const real = new Int16Array(raw.buffer.slice(raw.byteOffset + 4, raw.byteOffset + raw.length));
  const out = [], L = new Float32Array(128), R = new Float32Array(128), count = {};
  const until = us => { while (out.length < us * RATE / 1e6) { p.process([], [[L, R]]); for (const x of L) out.push(x); } };
  let body = null, esc = false, last = 0;
  const packet = (type, b) => {
    const v = Buffer.from(b), len = v.readUInt16LE(0), q = v.subarray(2, 2 + len);
    count[type] = (count[type] || 0) + 1;
    if (type === 'R') p.cmd({ cmd: 'streamReset' });
    if (type === 'F') p.cmd({ cmd: 'streamClock', now: q.readUInt32LE(0) });
    if (type === 'S') { const w = []; for (let i = 10; i < len; i += 6) w.push(q.readUInt32LE(i), q[i + 4] << 8 | q[i + 5]); p.cmd({ cmd: 'streamWrites', now: q.readUInt32LE(0), clock: q.readUInt32LE(4), w }); }
    if (type === 'N') { const t = q.readUInt32LE(0), w = []; for (let i = 6; i < len; i += 4) w.push((t + 4 * q.readInt16LE(i)) >>> 0, 0x8000 | q[i + 2] << 8 | q[i + 3]); p.cmd({ cmd: 'streamWrites', now: t, w }); }
  };
  for (let i = 0; i < usb.length;) {
    const t = (usb.readUInt32LE(i) - from) >>> 0, n = usb.readUInt32LE(i + 4);
    until(last = t + 2000 + (i * 7919 % 5000));   // USB and the page: 2 to 7 ms
    for (const c of usb.subarray(i + 8, i + 8 + n)) {
      if (c === 0xFE) { body = []; esc = false; continue; }
      if (!body) fail('no packet');
      if (c === 0xFD) { esc = true; continue; }
      body.push(esc ? c + 0xFD : c); esc = false;
      if (body.length < 4) continue;
      const len = body[2] | body[3] << 8;
      if (body.length === len + 5) {
        if ((body.slice(4, -1).reduce((a, b) => a + b, 0) & 255) !== body[len + 4]) fail('a packet is broken');
        packet(String.fromCharCode(body[1]), body.slice(2)); body = null;
      }
    }
    i += 8 + n;
  }
  until(last);
  if (wav) {
    const b = Buffer.alloc(44 + out.length * 2);
    b.write('RIFF'); b.writeUInt32LE(b.length - 8, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
    b.writeUInt32LE(RATE, 24); b.writeUInt32LE(RATE * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(out.length * 2, 40);
    out.forEach((x, i) => b.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(x * 32767))), 44 + 2 * i));
    fs.writeFileSync(wav, b);
  }
  // Loudness, 50 ms at a time, from 4 s on (the sound RAM is repeated in 3 s), at the best distance
  const step = 50;
  const rms = (len, get, a, n) => { let s = 0; for (let k = 0; k < n; k++) { const x = a + k < len ? get(a + k) : 0; s += x * x; } return Math.sqrt(s / n); };
  let best = null;
  for (let lag = 0; lag < 150; lag += 2) {
    let bad = 0, loud = 0, diff = 0, sum = 0;
    for (let ms = 4000; ms < 11500; ms += step) {
      const x = rms(real.length / 2, i => (real[2 * i] + real[2 * i + 1]) / 65536, ms * 32, step * 32);
      const y = rms(out.length, i => out[i], (ms + lag) * RATE / 1000, step * RATE / 1000);
      diff += Math.abs(x - y); sum += x;
      if (x < .003 && y < .003) continue;
      loud++; bad += x > 1.4 * y || y > 1.4 * x;
    }
    if (!best || diff < best.diff) best = { lag, bad, loud, diff, sum };
  }
  const ex = p.kick.ex, line = `the page plays SNES TUNES: ${ex.writes()} writes, ${ex.gaps()} gaps, packets ${JSON.stringify(count)}; ${best.lag} ms behind, loudness off by ${(100 * best.diff / best.sum).toFixed(1)} %, ${best.bad} of ${best.loud} parts wrong`;
  if (ex.gaps() || !best.loud || best.bad * 50 > best.loud || best.diff > .02 * best.sum || ex.late()) fail(line);
  console.log(line + ': ok');
})();
