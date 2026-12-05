// SID emulation for the display simulator: SID + PSID loader + the clock's sound driver; the C64
// itself is the SID player firmware's emulator as WebAssembly (js/c64-wasm.js).
// Normally loaded with audioWorklet.addModule(). Pages opened from file:// may not load worklets;
// then index.html loads this file as a plain script and runs the same code on the main thread.
function sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor) {
'use strict';

const CLOCK = 985248;                       // PAL C64 clock, for the clock's own sounds (a tune sets its own)
const RATE = [9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11720, 19532, 31251];
const expMul = e => e >= 93 ? 1 : e >= 54 ? 2 : e >= 26 ? 4 : e >= 14 ? 8 : e >= 6 ? 16 : 30;

// ---------------------------------------------------------------- SID
class SID {
  constructor(fs) { this.fs = fs; this.cps = CLOCK / fs; this.model = 6581; this.reset(); }
  reset() {
    this.reg = new Uint8Array(32);
    this.v = [0, 1, 2].map(() => ({ acc: 0, env: 0, state: 3, envAcc: 0, gate: 0, lfsr: 0x7FFFF8, out: 0x800 }));
    this.lp = 0; this.bp = 0; this.x1 = 0; this.y1 = 0; this.fcCache = -1; this.f = 0;
  }
  write(r, val) {
    r &= 31; if (r > 0x18) return;
    this.reg[r] = val;
    if (r < 21 && r % 7 === 4) {
      const v = this.v[(r / 7) | 0], g = val & 1;
      if (g && !v.gate) v.state = 0; else if (!g && v.gate) v.state = 3;
      v.gate = g;
      if (val & 8) { v.acc = 0; v.lfsr = 0x7FFFF8; }
    }
    if (r === 0x15 || r === 0x16) this.fcCache = -1;
  }
  read(r) {
    r &= 31;
    if (r === 0x1B) return (this.v[2].out >> 4) & 255;
    if (r === 0x1C) return this.v[2].env;
    if (r === 0x19 || r === 0x1A) return 0xFF;
    return 0;
  }
  envStep(v, ad, sr) {
    if (v.state === 2) { if (v.env > (sr >> 4) * 17) v.state = 1; else { v.envAcc = 0; return; } }
    if (v.state === 3 && v.env === 0) { v.envAcc = 0; return; }
    v.envAcc += this.cps;
    for (;;) {
      const period = v.state === 0 ? RATE[ad >> 4] : RATE[v.state === 1 ? ad & 15 : sr & 15] * expMul(v.env);
      if (v.envAcc < period) return;
      v.envAcc -= period;
      if (v.state === 0) { if (++v.env >= 255) { v.env = 255; v.state = 1; } }
      else if (v.state === 1) { const sus = (sr >> 4) * 17; if (v.env > sus) v.env--; if (v.env <= sus) { v.state = 2; v.envAcc = 0; return; } }
      else { if (v.env > 0) v.env--; if (v.env === 0) { v.envAcc = 0; return; } }
    }
  }
  sample() {
    const R = this.reg, cps = this.cps, V = this.v;
    let o0 = 0, o1 = 0, o2 = 0;
    for (let i = 0; i < 3; i++) {
      const v = V[i], b = i * 7;
      if (R[b + 4] & 8) { v.acc = 0; continue; }
      const old = v.acc, n = old + (R[b] | R[b + 1] << 8) * cps;
      // the noise LFSR steps on every rising edge of accumulator bit 19
      const edges = Math.floor((n - 524288) / 1048576) - Math.floor((old - 524288) / 1048576);
      for (let k = 0; k < edges; k++) { const l = v.lfsr; v.lfsr = ((l << 1) & 0x7FFFFF) | (((l >> 22) ^ (l >> 17)) & 1); }
      if (n >= 16777216) { v.acc = n - 16777216; if (i === 0) o0 = 1; else if (i === 1) o1 = 1; else o2 = 1; }
      else v.acc = n;
    }
    if ((R[4] & 2) && o2) V[0].acc = 0;     // hard sync: voice 1 from 3, 2 from 1, 3 from 2
    if ((R[11] & 2) && o0) V[1].acc = 0;
    if ((R[18] & 2) && o1) V[2].acc = 0;
    let filt = 0, direct = 0;
    const route = R[0x17], mv = R[0x18];
    for (let i = 0; i < 3; i++) {
      const v = V[i], b = i * 7, c = R[b + 4], a = v.acc | 0;
      let w = 0xFFF, any = false;
      if (c & 0x10) { let msb = a & 0x800000; if (c & 4) msb ^= (V[(i + 2) % 3].acc | 0) & 0x800000; w &= ((msb ? ~a : a) >> 11) & 0xFFF; any = true; }
      if (c & 0x20) { w &= a >> 12; any = true; }
      if (c & 0x40) { const pw = R[b + 2] | (R[b + 3] & 15) << 8; w &= (a >> 12) >= pw ? 0xFFF : 0; any = true; }
      if (c & 0x80) { const l = v.lfsr; w &= (l >> 9 & 0x800) | (l >> 8 & 0x400) | (l >> 5 & 0x200) | (l >> 3 & 0x100) | (l >> 2 & 0x80) | (l << 1 & 0x40) | (l << 3 & 0x20) | (l << 4 & 0x10); any = true; }
      v.out = any ? w : 0x800;
      this.envStep(v, R[b + 5], R[b + 6]);
      const s = (v.out - 0x800) * v.env / 255;
      if (route >> i & 1) filt += s; else if (!(i === 2 && mv & 0x80)) direct += s;
    }
    const fc = (R[0x15] & 7) | R[0x16] << 3;
    if (fc !== this.fcCache) {
      this.fcCache = fc;
      const hz = this.model === 6581 ? 220 + 11000 * Math.pow(fc / 2047, 1.8) : 30 + fc * 5.8;
      this.f = 2 * Math.sin(Math.PI * Math.min(hz, this.fs * .45) / (2 * this.fs));
    }
    const res = route >> 4, d = Math.max(.08, this.model === 6581 ? 1.4 - res * .075 : 1.4 - res * .088);
    let hp = 0;
    for (let k = 0; k < 2; k++) { hp = filt - this.lp - d * this.bp; this.bp += this.f * hp; this.lp += this.f * this.bp; }
    let fo = 0;
    if (mv & 0x10) fo += this.lp; if (mv & 0x20) fo += this.bp; if (mv & 0x40) fo += hp;
    // The 6581's DC offset makes volume-register samples ("digis") audible: about half a voice's
    // full swing per voice, as in reSID. The 8580 has almost none, so its digis are faint.
    const x = (direct + fo + (this.model === 6581 ? -3000 : -150)) * (mv & 15) / 15;
    const y = x - this.x1 + .996 * this.y1; this.x1 = x; this.y1 = y;
    return Math.tanh(y / 4096);
  }
}

// ---------------------------------------------------------------- C64: the SID player firmware's emulator
// firmware/sid-player/src/c64.c compiled to WebAssembly (js/c64-wasm.js, built in simulator/wasm):
// a cycle-counted 6502 with VIC raster and both CIAs, tested against the HVSC. play() runs one
// period of C64 time; every SID write comes back through sid_out() with its cycle, and is played
// at that sample, so digi samples and multi-speed tunes keep their timing.
const hex4 = v => v.toString(16).toUpperCase().padStart(4, '0');
class C64 {
  constructor(sid) {
    this.sid = sid; this.ex = null;
    this.q = []; this.qHead = 0; this.base = 0;   // queued writes: [cycle, reg, value, ...]; cycle of the running call
    this.notes = new Map(); this.sidWrites = 0; this.volWrites = 0; this.volLive = 0;
    this.shadow = new Uint8Array(32); this.borrowed = 0;   // what the tune last wrote; voices lent to sound effects (bit mask)
  }
  imports() {
    return { env: {
      sid_out: (r, v, cycle) => { this.q.push(this.base + cycle, r, v); this.sidWrites++; if (r === 0x18) this.volWrites++; },
      sid_in: r => this.sid.read(r),
    } };
  }
  ready(instance) { this.ex = instance.exports; if (this.ex._initialize) this.ex._initialize(); }
  init(bytes) { return WebAssembly.instantiate(bytes, this.imports()).then(r => this.ready(r.instance)); }
  initSync(bytes) { this.ready(new WebAssembly.Instance(new WebAssembly.Module(bytes), this.imports())); }   // Node tools
  str(p) { const m = new Uint8Array(this.ex.memory.buffer); let s = ''; while (m[p]) s += String.fromCharCode(m[p++]); return s; }
  // Diagnostics: one entry per kind of problem, with a count, for the page and tools/sid-check.js
  note(key, text) { const n = this.notes.get(key); if (n) n.count++; else this.notes.set(key, { text, count: 1 }); }
  load(file, song) {
    if (file.length > this.ex.file_max()) throw new Error('file too long');
    new Uint8Array(this.ex.memory.buffer, this.ex.file_buf(), file.length).set(file);
    this.q = []; this.qHead = 0; this.base = 0; this.sidWrites = 0; this.volWrites = 0;
    const r = this.ex.load(file.length, song);
    if (r < 0) throw new Error(this.str(this.ex.strerror_sid(r)));
    if (r === 1) this.note('init', `init did not return (stopped at $${hex4(this.ex.pc())}); playing what it set up`);
    this.period = this.ex.period(); this.clockHz = this.ex.clock_hz(); this.mode = this.str(this.ex.mode());
  }
  // One period of C64 time from cycle `at`: the writes land in the queue
  play(at) {
    this.base = at;
    if (this.ex.play() < 0) this.note('stuck', `the 6502 got stuck at $${hex4(this.ex.pc())} (a JAM opcode or a routine that never returns)`);
    this.period = this.ex.period();
  }
  // Writes due by cycle `now` go to the SID
  flush(now) {
    const q = this.q;
    while (this.qHead < q.length && q[this.qHead] <= now) { this.tuneWrite(q[this.qHead + 1], q[this.qHead + 2]); this.qHead += 3; }
    if (this.qHead > 3000) { q.splice(0, this.qHead); this.qHead = 0; }
  }
  // A tune's SID write: always remembered, held back while a sound effect has the voice
  tuneWrite(r, v) {
    this.shadow[r] = v;
    if (r === 0x18) this.volLive++;   // volume writes as they are played, for the digi picture
    if (r < 21 && this.borrowed >> ((r / 7) | 0) & 1) return;
    this.sid.write(r, r === 0x17 ? v & ~this.borrowed : v);   // a borrowed voice also leaves the tune's filter
  }
  // Lend voices to sound effects, or give them back with the tune's latest settings (control register last)
  lend(mask) {
    const freed = this.borrowed & ~mask;
    this.borrowed = mask;
    for (let i = 0; i < 3; i++) if (freed >> i & 1) for (const k of [0, 1, 2, 3, 5, 6, 4]) this.sid.write(i * 7 + k, this.shadow[i * 7 + k]);
    this.sid.write(0x17, this.shadow[0x17] & ~mask);
  }
}

function parsePSID(buf) {
  const d = new Uint8Array(buf);
  const magic = String.fromCharCode(d[0], d[1], d[2], d[3]);
  if (magic !== 'PSID' && magic !== 'RSID') throw new Error('not a PSID/RSID file');
  const be = o => d[o] << 8 | d[o + 1];
  const ver = be(4), off = be(6);
  let load = be(8);
  const init = be(10), play = be(12), songs = Math.max(1, be(14)), start = Math.max(1, be(16));
  const speed = ((d[18] << 24) | (d[19] << 16) | (d[20] << 8) | d[21]) >>> 0;
  const str = o => { let s = ''; for (let i = 0; i < 32 && d[o + i]; i++) s += String.fromCharCode(d[o + i]); return s; };
  let p = off;
  if (!load) { load = d[p] | d[p + 1] << 8; p += 2; }
  const flags = ver >= 2 && d.length > 0x77 ? be(0x76) : 0;
  if (magic === 'PSID' && (flags & 1)) throw new Error('Compute! Sidplayer (MUS) data, which needs a separate player: not supported');
  if (magic === 'RSID' && ((flags & 2) || !init)) throw new Error('BASIC RSID tunes are not supported');
  const sidAt = b => b >= 0x42 && b <= 0xFE && !(b & 1) && !(b >= 0x80 && b < 0xE0) ? 0xD000 | b << 4 : 0;
  const extraSids = [ver >= 3 ? sidAt(d[0x7A]) : 0, ver >= 4 ? sidAt(d[0x7B]) : 0].filter(Boolean);
  return { rsid: magic === 'RSID', ver, flags, load, init: init || load, play, songs, start: Math.min(start, songs), speed,
    ntsc: ((flags >> 2) & 3) === 2, extraSids,
    name: str(0x16), author: str(0x36), released: str(0x56), data: d.slice(p), file: d, model: ((flags >> 4) & 3) === 2 ? 8580 : 6581 };
}

// ---------------------------------------------------------------- the clock's own sound driver (50 Hz register writes)
const FR = hz => Math.max(0, Math.min(65535, Math.round(hz * 16777216 / CLOCK)));
const NOTE = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
const hz = name => { const m = /^([A-G])(#?)(-?\d)$/.exec(name); return 440 * Math.pow(2, (12 * (+m[3] + 1) + NOTE[m[1]] + (m[2] ? 1 : 0) - 69) / 12); };
class Seq {
  constructor() { this.ev = []; }
  w(f, r, v) { this.ev.push([f, r, v & 255]); return this; }
  freq(f, v, h) { const F = FR(h); return this.w(f, v * 7, F).w(f, v * 7 + 1, F >> 8); }
  pw(f, v, p) { return this.w(f, v * 7 + 2, p).w(f, v * 7 + 3, p >> 8); }
  env(f, v, ad, sr) { return this.w(f, v * 7 + 5, ad).w(f, v * 7 + 6, sr); }
  ctrl(f, v, c) { return this.w(f, v * 7 + 4, c); }
  note(f, v, h, len, wave, ad, sr) { return this.freq(f, v, h).env(f, v, ad, sr).ctrl(f, v, wave | 1).ctrl(f + len, v, wave); }
  sweep(f, v, len, h0, h1) { for (let i = 0; i <= len; i++) this.freq(f + i, v, h0 * Math.pow(h1 / h0, i / len)); return this; }
  track(voices, extra = {}) { this.ev.sort((a, b) => a[0] - b[0]); return Object.assign({ voices, ev: this.ev }, extra); }
}
const SFX = {
  shot: () => new Seq().pw(0, 0, 0x800).env(0, 0, 0x00, 0xA2).ctrl(0, 0, 0x41).sweep(0, 0, 7, 1600, 250).ctrl(7, 0, 0x40).track([0]),
  explode: () => new Seq().env(0, 1, 0x0A, 0x00).ctrl(0, 1, 0x81).sweep(0, 1, 30, 1400, 120).ctrl(30, 1, 0x80).track([1]),
  bigboom: () => new Seq().env(0, 1, 0x0C, 0x0A).ctrl(0, 1, 0x81).sweep(0, 1, 90, 700, 40).ctrl(90, 1, 0x80)
    .env(0, 2, 0x0C, 0x00).ctrl(0, 2, 0x11).sweep(0, 2, 90, 110, 30).ctrl(90, 2, 0x10).track([1, 2]),
  shield: () => new Seq().pw(0, 2, 0x300).env(0, 2, 0x07, 0x00).ctrl(0, 2, 0x41).sweep(0, 2, 12, 900, 200).ctrl(12, 2, 0x40).track([2]),
  start: () => { const s = new Seq().pw(0, 2, 0x600); ['C5', 'E5', 'G5', 'C6', 'E6'].forEach((n, i) => s.note(i * 4, 2, hz(n), 3, 0x40, 0x08, 0x00)); return s.track([2]); },
  jump: () => new Seq().pw(0, 0, 0x400).env(0, 0, 0x04, 0x00).ctrl(0, 0, 0x41).sweep(0, 0, 6, 300, 750).ctrl(6, 0, 0x40).track([0]),
  ring: () => new Seq().pw(0, 2, 0x800).note(0, 2, hz('E6'), 2, 0x40, 0x06, 0x00).note(3, 2, hz('B6'), 4, 0x40, 0x07, 0x00).track([2]),
  stomp: () => new Seq().env(0, 1, 0x05, 0x00).ctrl(0, 1, 0x81).sweep(0, 1, 6, 900, 200).ctrl(6, 1, 0x80).track([1]),
  spring: () => new Seq().pw(0, 0, 0x600).env(0, 0, 0x08, 0x00).ctrl(0, 0, 0x41).sweep(0, 0, 14, 200, 1300).ctrl(14, 0, 0x40).track([0]),
  die: () => new Seq().env(0, 0, 0x0A, 0x00).ctrl(0, 0, 0x21).sweep(0, 0, 40, 800, 80).ctrl(40, 0, 0x20).track([0]),
  check: () => { const s = new Seq().pw(0, 2, 0x600); ['G5', 'D6'].forEach((n, i) => s.note(i * 4, 2, hz(n), 3, 0x40, 0x07, 0x00)); return s.track([2]); },
  clear: () => { const s = new Seq().pw(0, 2, 0x700); ['C5', 'E5', 'G5', 'C6', 'E6', 'G6', 'C7'].forEach((n, i) => s.note(i * 4, 2, hz(n), 3, 0x40, 0x08, 0x00)); return s.track([2]); },
  wave: () => { const s = new Seq().pw(0, 2, 0x600); ['G5', 'C6', 'E6', 'G6'].forEach((n, i) => s.note(i * 3, 2, hz(n), 2, 0x40, 0x06, 0x00)); return s.track([2]); },
};
// Westminster quarters: the five changes, in E
const CHANGES = [null, ['G#4', 'F#4', 'E4', 'B3'], ['E4', 'G#4', 'F#4', 'B3'], ['E4', 'F#4', 'G#4', 'E4'], ['G#4', 'E4', 'F#4', 'B3'], ['B3', 'F#4', 'G#4', 'E4']];
const PLAN = { q1: [1], q2: [2, 3], q3: [4, 5, 1], hour: [2, 3, 4, 5] };
function bell(s, f, h) {
  // voice 1: triangle ring-modulated by voice 3 at an inharmonic ratio = bell partials; voice 2: the fundamental
  s.freq(f, 2, h * 1.4983).ctrl(f, 2, 0x00);
  s.note(f, 0, h, 3, 0x14, 0x0A, 0x0A);
  s.note(f, 1, h, 3, 0x10, 0x09, 0x09);
}
function chime(kind, hour) {
  const s = new Seq().w(0, 0x17, 0).w(0, 0x18, 0x0F);
  let f = 0;
  for (const c of PLAN[kind] || PLAN.q1) { for (const n of CHANGES[c]) { bell(s, f, hz(n)); f += 30; } f += 30; }
  if (kind === 'hour') { f += 30; for (let i = 0; i < (hour || 12); i++) { bell(s, f, hz('E3')); f += 75; } }
  return s.track([0, 1, 2], { global: true });
}
// A short original loop: Am F C G, 125 bpm, filtered PWM bass, frame arpeggio, pulse lead with vibrato
function demoTune() {
  const s = new Seq(), ST = 6, CH = [['A2', 'A3', 'C4', 'E4'], ['F2', 'F3', 'A3', 'C4'], ['C3', 'C4', 'E4', 'G4'], ['G2', 'G3', 'B3', 'D4']];
  const MEL = [[0, 'E5', 4], [4, 'D5', 2], [6, 'C5', 2], [8, 'A4', 6], [14, 'C5', 2], [16, 'F5', 4], [20, 'E5', 2], [22, 'C5', 2], [24, 'A4', 8],
    [32, 'G5', 4], [36, 'E5', 2], [38, 'C5', 2], [40, 'E5', 4], [44, 'G5', 4], [48, 'B5', 4], [52, 'A5', 2], [54, 'G5', 2], [56, 'D5', 8]];
  const LOOP = 64 * ST;
  s.w(0, 0x17, 0xB1).w(0, 0x18, 0x1F).pw(0, 2, 0x600);
  for (let bar = 0; bar < 4; bar++) {
    const ch = CH[bar], f0 = bar * 16 * ST;
    for (let k = 0; k < 8; k++) s.note(f0 + k * 2 * ST, 0, hz(k % 4 === 2 ? ch[1] : ch[0]), ST + 2, 0x40, 0x09, 0x00);
    s.env(f0, 1, 0x06, 0x90).pw(f0, 1, 0x400).ctrl(f0, 1, 0x41);
    for (let i = 0; i < 16 * ST; i++) s.freq(f0 + i, 1, hz(ch[1 + i % 3]) * 2);
    s.ctrl(f0 + 16 * ST - 1, 1, 0x40);
  }
  for (let i = 0; i < LOOP; i += 2) {
    const ph = i / LOOP * 2 * Math.PI;
    s.pw(i, 0, 0x800 + Math.round(0x600 * Math.sin(ph * 4)));
    const fc = 0x300 + Math.round(0x250 * (.5 + .5 * Math.sin(ph * 2)));
    s.w(i, 0x15, fc & 7).w(i, 0x16, fc >> 3);
  }
  for (const [st, n, len] of MEL) {
    const f0 = st * ST, h = hz(n);
    s.note(f0, 2, h, len * ST - 2, 0x40, 0x28, 0x96);
    if (len >= 4) for (let i = 12; i < len * ST; i++) s.freq(f0 + i, 2, h * (1 + .006 * Math.sin((i - 12) * .7)));
  }
  return s.track([0, 1, 2], { global: true, loop: LOOP });
}
// Beam Runner theme: 16 bars at 150 BPM (a sixteenth = 5 frames at 50 Hz), A minor, written for this game.
// Voice 0: offbeat chord arpeggios and a noise hi-hat. Voice 1: filtered saw bass. Voice 2: pulse lead.
function runnerTheme() {
  const s = new Seq(), ST = 5, BAR = 16 * ST;
  const CH = { Am: ['A', 'C', 'E'], F: ['F', 'A', 'C'], C: ['C', 'E', 'G'], G: ['G', 'B', 'D'], E: ['E', 'G#', 'B'], Em: ['E', 'G', 'B'] };
  const PROG = ['Am', 'F', 'C', 'G', 'Am', 'F', 'C', 'E', 'F', 'G', 'Em', 'Am', 'F', 'G', 'C', 'E'];
  const MEL = [
    [[0, 'A4', 2], [2, 'C5', 2], [4, 'E5', 3], [7, 'D5', 1], [8, 'C5', 2], [10, 'E5', 2], [12, 'A5', 4]],
    [[0, 'G5', 2], [2, 'F5', 2], [4, 'E5', 2], [6, 'C5', 2], [8, 'A4', 4], [12, 'C5', 2], [14, 'D5', 2]],
    [[0, 'E5', 3], [3, 'G5', 1], [4, 'E5', 2], [6, 'D5', 2], [8, 'C5', 2], [10, 'D5', 2], [12, 'E5', 2], [14, 'G5', 2]],
    [[0, 'D5', 6], [6, 'B4', 2], [8, 'G4', 4], [12, 'B4', 2], [14, 'D5', 2]],
    [[0, 'A4', 2], [2, 'C5', 2], [4, 'E5', 3], [7, 'D5', 1], [8, 'C5', 2], [10, 'E5', 2], [12, 'C6', 4]],
    [[0, 'B5', 2], [2, 'A5', 2], [4, 'G5', 2], [6, 'F5', 2], [8, 'E5', 2], [10, 'F5', 2], [12, 'A5', 4]],
    [[0, 'G5', 2], [2, 'E5', 2], [4, 'C5', 2], [6, 'E5', 2], [8, 'G5', 3], [11, 'A5', 1], [12, 'G5', 2], [14, 'E5', 2]],
    [[0, 'D5', 2], [2, 'B4', 2], [4, 'G#4', 2], [6, 'B4', 2], [8, 'E5', 8]],
    [[0, 'C6', 4], [4, 'A5', 2], [6, 'F5', 2], [8, 'C5', 4], [12, 'F5', 2], [14, 'A5', 2]],
    [[0, 'B5', 4], [4, 'G5', 2], [6, 'D5', 2], [8, 'B4', 4], [12, 'D5', 2], [14, 'G5', 2]],
    [[0, 'G5', 3], [3, 'F#5', 1], [4, 'E5', 2], [6, 'B4', 2], [8, 'E5', 2], [10, 'G5', 2], [12, 'B5', 4]],
    [[0, 'A5', 6], [6, 'E5', 2], [8, 'C5', 2], [10, 'E5', 2], [12, 'A5', 2], [14, 'B5', 2]],
    [[0, 'C6', 2], [2, 'B5', 2], [4, 'A5', 2], [6, 'F5', 2], [8, 'A5', 2], [10, 'C6', 2], [12, 'F6', 4]],
    [[0, 'D6', 2], [2, 'C6', 2], [4, 'B5', 2], [6, 'G5', 2], [8, 'B5', 2], [10, 'D6', 2], [12, 'G6', 4]],
    [[0, 'E6', 4], [4, 'D6', 2], [6, 'C6', 2], [8, 'G5', 2], [10, 'E5', 2], [12, 'C5', 2], [14, 'E5', 2]],
    [[0, 'G#5', 4], [4, 'B5', 4], [8, 'E5', 4], [12, 'G#4', 2], [14, 'B4', 2]],
  ];
  const LOOP = PROG.length * BAR;
  s.w(0, 0x17, 0xA2).w(0, 0x18, 0x1F);                       // resonance 10, filter on voice 1 (bass), low-pass, volume 15
  PROG.forEach((name, bar) => {
    const f0 = bar * BAR, ch = CH[name], root = ch[0];
    // Bass: eighths bouncing between octave 2 and 3
    for (let k = 0; k < 8; k++) s.note(f0 + k * 2 * ST, 1, hz(root + (k % 2 ? '3' : '2')), 2 * ST - 3, 0x20, 0x08, 0x40);
    // Hi-hat on the beats, chord arpeggio on the offbeat eighths (three notes, one per frame)
    for (let b = 0; b < 4; b++) {
      const t = f0 + b * 4 * ST;
      s.freq(t, 0, 7000).env(t, 0, 0x00, 0x00).ctrl(t, 0, 0x81).ctrl(t + 1, 0, 0x80);
      const a = t + 2 * ST;
      s.pw(a, 0, 0x300).env(a, 0, 0x00, 0x70).ctrl(a, 0, 0x41);
      for (let i = 0; i < 2 * ST - 1; i++) s.freq(a + i, 0, hz(ch[i % 3] + '4') * (ch[i % 3] < root ? 2 : 1));
      s.ctrl(a + 2 * ST - 1, 0, 0x40);
    }
    // Lead
    for (const [st, n, len] of MEL[bar]) {
      const t = f0 + st * ST, h = hz(n);
      s.note(t, 2, h, len * ST - 2, 0x40, 0x08, 0xA6);
      if (len >= 4) for (let i = 8; i < len * ST; i++) s.freq(t + i, 2, h * (1 + .005 * Math.sin((i - 8) * .8)));
    }
  });
  // Slow sweeps: lead pulse width and bass filter cutoff
  for (let i = 0; i < LOOP; i += 2) {
    const ph = i / LOOP * TAU_W;
    s.pw(i, 2, 0x700 + Math.round(0x500 * Math.sin(ph * 8)));
    const fc = 0x1C0 + Math.round(0x160 * (.5 + .5 * Math.sin(ph * 4)));
    s.w(i, 0x15, fc & 7).w(i, 0x16, fc >> 3);
  }
  return s.track([0, 1, 2], { music: true, loop: LOOP });
}
const TAU_W = 2 * Math.PI;

class Driver {
  constructor(sid) { this.sid = sid; this.tracks = []; }
  clear() { this.tracks = []; }
  // Music keeps running under sound effects: an effect borrows its voices, and the music's writes
  // to them are skipped until the effect ends. Its next note takes the voice back.
  start(t) {
    let resetGlobal = false;
    if (t.music) this.tracks = this.tracks.filter(o => !o.music && !o.global);
    else this.tracks = this.tracks.filter(o => {
      if (o.music && !t.global) return true;
      const hit = o.voices.some(v => t.voices.includes(v)); if (hit && (o.global || o.music)) resetGlobal = true; return !hit;
    });
    if (resetGlobal && !t.global) { this.sid.write(0x17, 0); this.sid.write(0x18, 0x0F); }
    if (!t.music && this.tracks.some(o => o.music)) for (const v of t.voices) this.sid.write(v * 7 + 4, 0);   // gate off, so the effect starts with a fresh attack
    t.pos = 0; t.frame = 0; this.tracks.push(t);
  }
  stopMusic() {
    if (!this.tracks.some(o => o.music)) return;
    this.tracks = this.tracks.filter(o => !o.music);
    for (let v = 0; v < 3; v++) this.sid.write(v * 7 + 4, 0);
    this.sid.write(0x17, 0); this.sid.write(0x18, 0x0F);
  }
  tick() {
    const busy = new Set();
    for (const t of this.tracks) if (!t.music) for (const v of t.voices) busy.add(v);
    for (const t of this.tracks) {
      while (t.pos < t.ev.length && t.ev[t.pos][0] <= t.frame) {
        const e = t.ev[t.pos++];
        if (t.music && e[1] < 21 && busy.has((e[1] / 7) | 0)) continue;
        this.sid.write(e[1], e[2]);
      }
      t.frame++;
      if (t.loop && t.frame >= t.loop) { t.frame = 0; t.pos = 0; }
    }
    this.tracks = this.tracks.filter(t => t.loop || t.pos < t.ev.length);
  }
}

// ---------------------------------------------------------------- the processor
class SidPlayer extends AudioWorkletProcessor {
  constructor() {
    super();
    this.sid = new SID(sampleRate); this.c64 = new C64(this.sid); this.driver = new Driver(this.sid);
    this.mode = 'idle'; this.tickHz = 50; this.tickLeft = 0; this.vizLeft = 0; this.vol = .7; this.tune = null;
    this.trace = new Uint8Array(512); this.traceAt = 0;   // the volume nibble, one per sample: what a digi plays
    this.waiting = [];   // commands that need the C64 before its WebAssembly is ready
    this.port.onmessage = e => this.cmd(e.data);
  }
  diag() {
    this.diagSent = this.c64.notes.size;
    this.port.postMessage({ type: 'diag', notes: [...this.c64.notes.values()].map(n => n.text + (n.count > 1 ? ` (×${n.count})` : '')) });
  }
  info() {
    const t = this.tune;
    this.port.postMessage(this.mode === 'tune'
      ? { type: 'info', mode: 'tune', name: t.name, author: t.author, released: t.released, song: this.song, songs: t.songs, hz: this.tickHz, model: this.sid.model, rsid: t.rsid, play: this.c64.mode }
      : { type: 'info', mode: this.mode, model: this.sid.model });
  }
  cmd(m) {
    try {
      if ((m.cmd === 'load' || m.cmd === 'song') && !this.c64.ex) { this.waiting.push(m); return; }
      switch (m.cmd) {
        case 'wasm':   // the C64 emulator's WebAssembly, from js/c64-wasm.js
          if (m.sync) { this.c64.initSync(m.bytes); this.cmdWaiting(); }
          else this.c64.init(m.bytes).then(() => this.cmdWaiting(), err => this.port.postMessage({ type: 'error', msg: 'C64 emulator: ' + err.message }));
          break;
        case 'load': this.tune = parsePSID(m.data); this.sid.model = this.tune.model; this.startSong(this.tune.start); break;
        case 'song': if (this.tune) this.startSong(Math.max(1, Math.min(this.tune.songs, m.n))); break;
        case 'sfx': if (SFX[m.name]) {
          if (this.mode === 'tune') {
            const t = SFX[m.name]();
            this.driver.start(t); this.lendVoices();
            for (const v of t.voices) this.sid.write(v * 7 + 4, 0);   // gate off, so the effect starts with a fresh attack
          } else { this.toDriver(); this.driver.start(SFX[m.name]()); }
        } break;
        case 'chime': this.toDriver(); this.driver.start(chime(m.kind, m.hour)); break;
        case 'demo': this.toDriver(); this.driver.start(demoTune()); break;
        case 'music': if (m.on) { this.toDriver(); this.driver.start(runnerTheme()); } else if (this.mode === 'driver') this.driver.stopMusic(); break;
        case 'stop': this.mode = 'idle'; this.sid.cps = CLOCK / sampleRate; this.sid.reset(); this.driver.clear(); this.info(); break;
        case 'model': this.sid.model = m.model; this.sid.fcCache = -1; break;
        case 'volume': this.vol = m.v; break;
      }
    } catch (err) { this.port.postMessage({ type: 'error', msg: String(err && err.message || err) }); }
  }
  cmdWaiting() { const w = this.waiting; this.waiting = []; for (const m of w) this.cmd(m); }
  lendVoices() { let m = 0; for (const t of this.driver.tracks) for (const v of t.voices) m |= 1 << v; this.c64.lend(m); }
  toDriver() {
    if (this.mode === 'driver') return;
    this.mode = 'driver'; this.c64.borrowed = 0; this.sid.cps = CLOCK / sampleRate; this.sid.reset(); this.sid.write(0x18, 0x0F);
    this.driver.clear(); this.tickHz = 50; this.tickLeft = 0; this.info();
  }
  startSong(n) {
    const t = this.tune, c = this.c64;
    this.song = n; c.notes.clear(); c.shadow.fill(0); c.borrowed = 0; this.sfxLeft = 0; this.ticks = 0; this.diagSent = -1;
    if (t.load < 0x07E8) c.note('lowload', `loads at $${hex4(t.load)}, below the usual $07E8: may overwrite system memory the tune expects`);
    if (t.load + t.data.length > 0x10000) c.note('long', 'the data runs past $FFFF and was cut off');
    if (t.extraSids.length) c.note('multi', `made for ${t.extraSids.length + 1} SIDs: only the first is emulated`);
    this.sid.reset(); this.driver.clear();
    c.load(t.file, n);
    this.sid.cps = c.clockHz / sampleRate;   // the SID runs at the tune's clock (PAL or NTSC)
    this.cyc = 0; this.nextPlay = 0;          // C64 cycles since the start; when play() runs next
    this.mode = 'tune'; this.tickHz = c.clockHz / c.period; this.info(); this.diag();
  }
  // One period of the tune: the emulator runs ahead, its writes wait in the queue for their cycle
  playPeriod() {
    const c = this.c64;
    c.play(this.nextPlay);
    this.nextPlay += c.period;
    if (++this.ticks === 100 && !c.sidWrites) c.note('silent', 'no SID register writes in the first 100 periods');
    if (c.notes.size !== this.diagSent) this.diag();
    const hz = c.clockHz / c.period;
    if (Math.abs(hz - this.tickHz) > .01) { this.tickHz = hz; this.info(); }
  }
  process(_, outputs) {
    const out = outputs[0], L = out[0], n = L.length, c = this.c64;
    for (let i = 0; i < n; i++) {
      if (this.mode === 'tune') {
        while (this.nextPlay <= this.cyc) this.playPeriod();
        c.flush(this.cyc);
        this.cyc += this.sid.cps;
        if (this.driver.tracks.length && --this.sfxLeft <= 0) {
          this.sfxLeft += sampleRate / 50;
          this.driver.tick(); this.lendVoices();   // finished effects give their voices back
        }
      } else if (this.mode === 'driver' && --this.tickLeft <= 0) { this.driver.tick(); this.tickLeft += sampleRate / this.tickHz; }
      L[i] = this.mode === 'idle' ? 0 : this.sid.sample() * this.vol;
      this.trace[this.traceAt] = this.sid.reg[0x18] & 15; this.traceAt = (this.traceAt + 1) & 511;
    }
    for (let k = 1; k < out.length; k++) out[k].set(L);
    if ((this.vizLeft -= n) <= 0) {
      this.vizLeft += sampleRate / 60;
      // Only what the Pico itself knows: the registers it wrote, plus an envelope model.
      // A digi is nothing but volume writes, hundreds per frame: then the last 512 samples of the
      // volume nibble go along (every second one), which the Pico could show just the same.
      const m = { type: 'viz', regs: this.sid.reg.slice(0, 25), env: this.sid.v.map(v => v.env), mode: this.mode };
      if (this.mode === 'tune' && c.volLive > 20) {
        const t = new Uint8Array(256);
        let moves = false;   // the same volume written over and over is not a digi
        for (let k = 0; k < 256; k++) { t[k] = this.trace[(this.traceAt + 2 * k) & 511]; if (k && t[k] !== t[0]) moves = true; }
        if (moves) Object.assign(m, { digi: t, digiRate: sampleRate / 2 });
      }
      c.volLive = 0;
      this.port.postMessage(m);
    }
    return true;
  }
}
registerProcessor('sid-player', SidPlayer);
return { SID, C64, parsePSID, SidPlayer };   // for tools/sid-check.js
}
if (typeof registerProcessor === 'function') sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor);
