// SID emulation for the display simulator: SID + PSID loader + the clock's sound driver; the C64
// itself is the firmware's shared C64 emulator as WebAssembly (js/c64-wasm.js).
// The pages load this file as a plain script and hand it on to the worklet (addSidWorklet, at the end): that
// works from file:// too, where addModule('js/...') is refused. Without worklets (http:// from another
// machine) the same code runs on the main thread, some 50 ms later.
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

// ---------------------------------------------------------------- C64: the firmware's shared emulator
// firmware/common/c64/c64.c compiled to WebAssembly (js/c64-wasm.js, built in simulator/wasm):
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
      drv_write: (r, v) => this.sid.write(r, v),   // the sound driver's writes
    } };
  }
  ready(instance) { this.ex = instance.exports; if (this.ex._initialize) this.ex._initialize(); this.ex.drv_init(); }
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

// ---------------------------------------------------------------- the clock's own sound driver
// firmware/common/sound/sid_driver.c, in the same WebAssembly as the C64 (js/c64-wasm.js): sound
// effects, chimes, the demo loop and Beam Runner's music as SID writes, 50 ticks a second. Its writes
// come back through drv_write() and go straight to the SID. Music keeps running under the effects:
// an effect borrows its voices until it ends.
const CHIME_KINDS = ['q1', 'q2', 'q3', 'hour'];
class Driver {
  constructor(c64) { this.c64 = c64; this.names = null; }
  get ex() { return this.c64.ex; }
  has(name) {
    if (!this.names) { this.names = []; for (let e = 0; e < this.ex.drv_sfx_count(); e++) this.names.push(this.c64.str(this.ex.drv_sfx_name(e))); }
    return this.names.includes(name);
  }
  chip(model) { if (this.ex) this.ex.drv_chip(model === 8580 ? 1 : 0); }   // the filter effects' cutoff curve
  sfx(name) { return this.has(name) ? this.ex.drv_sfx(this.names.indexOf(name)) : 0; }   // the voices it uses (bit mask)
  chime(kind, hour) { this.ex.drv_chime(Math.max(0, CHIME_KINDS.indexOf(kind)), hour || 0); }
  demo() { this.ex.drv_demo(); }
  music(tune) { this.ex.drv_music(tune || 0); }
  stopMusic() { this.ex.drv_stop_music(); }
  clear() { if (this.ex) this.ex.drv_clear(); }
  tick() { this.ex.drv_tick(); }
  get active() { return this.ex ? this.ex.drv_tracks() : 0; }
  get voices() { return this.ex ? this.ex.drv_voices() : 0; }
}

// ---------------------------------------------------------------- the SIDKick as the SNES' sound chip
// pico.html: its firmware's own code (js/sidkick-wasm.js, built in simulator/wasm). It hears the writes
// at their time and makes 32,000 samples a second, 32 at once, 4 ms behind, as on the chip.
class SidKick {
  constructor(fs, ex) { this.step = 32000 / fs; this.ex = ex; if (ex._initialize) ex._initialize(); this.start(); }
  start() {
    this.ex.start();
    this.made = 0; this.at = 0;                  // samples taken from it; the output's time in them
    this.l = new Float32Array(4); this.r = new Float32Array(4); this.block = null; this.i = 32;
    this.outL = this.outR = 0;
  }
  heard(adr, val) { this.ex.heard(Math.floor(this.at), adr, val); }
  sample() {   // cubic between its samples: the page's rate is another
    this.at += this.step;
    while (this.made < this.at) {
      if (this.i === 32) { this.block = new Int16Array(this.ex.memory.buffer, this.ex.run(), 64); this.i = 0; }
      const l = this.l, r = this.r;
      l[0] = l[1]; l[1] = l[2]; l[2] = l[3]; l[3] = this.block[2 * this.i] / 32768;
      r[0] = r[1]; r[1] = r[2]; r[2] = r[3]; r[3] = this.block[2 * this.i + 1] / 32768;
      this.i++; this.made++;
    }
    const f = this.at - this.made + 1;
    const cubic = a => a[1] + .5 * f * (a[2] - a[0] + f * (2 * a[0] - 5 * a[1] + 4 * a[2] - a[3] + f * (3 * (a[1] - a[2]) + a[3] - a[0])));
    this.outL = cubic(this.l); this.outR = cubic(this.r);
  }
}

// ---------------------------------------------------------------- the processor
class SidPlayer extends AudioWorkletProcessor {
  constructor() {
    super();
    this.sid = new SID(sampleRate); this.c64 = new C64(this.sid); this.driver = new Driver(this.c64);
    this.mode = 'idle'; this.tickHz = 50; this.tickLeft = 0; this.vizLeft = 0; this.vol = .7; this.tune = null;
    this.trace = new Uint8Array(512); this.traceAt = 0;   // the volume nibble, one per sample: what a digi plays
    this.waiting = [];   // commands that need the WebAssembly (C64 and sound driver) before it is ready
    this.samples = 0; this.sq = []; this.sqHead = 0; this.off = undefined;   // pico.html's stream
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
      if (['load', 'song', 'sfx', 'chime', 'demo', 'music'].includes(m.cmd) && !this.c64.ex) { this.waiting.push(m); return; }
      switch (m.cmd) {
        case 'wasm':   // the C64 emulator's WebAssembly, from js/c64-wasm.js
          if (m.sync) { this.c64.initSync(m.bytes); this.cmdWaiting(); }
          else this.c64.init(m.bytes).then(() => this.cmdWaiting(), err => this.port.postMessage({ type: 'error', msg: 'C64 emulator: ' + err.message }));
          break;
        case 'sidkick':   // the SNES' sound chip, from js/sidkick-wasm.js (pico.html)
          WebAssembly.instantiate(m.bytes, {}).then(r => { this.kick = new SidKick(sampleRate, r.instance.exports); this.port.postMessage({ type: 'sidkick' }); },
            err => this.port.postMessage({ type: 'error', msg: 'SIDKick: ' + err.message }));
          break;
        case 'load': this.tune = parsePSID(m.data); this.sid.model = this.tune.model; this.startSong(this.tune.start); break;
        case 'song': if (this.tune) this.startSong(Math.max(1, Math.min(this.tune.songs, m.n))); break;
        case 'sfx': if (this.driver.has(m.name)) {
          this.driver.chip(this.sid.model);
          if (this.mode === 'tune') {
            const voices = this.driver.sfx(m.name); this.lendVoices();
            for (let v = 0; v < 3; v++) if (voices >> v & 1) this.sid.write(v * 7 + 4, 0);   // gate off, so the effect starts with a fresh attack
          } else { this.toDriver(); this.driver.sfx(m.name); }
        } break;
        case 'chime': this.toDriver(); this.driver.chime(m.kind, m.hour); break;
        case 'demo': this.toDriver(); this.driver.demo(); break;
        case 'music': if (m.on) { this.toDriver(); this.driver.music(m.tune); } else if (this.mode === 'driver') this.driver.stopMusic(); break;
        case 'stop': this.mode = 'idle'; this.sid.cps = CLOCK / sampleRate; this.sid.reset(); this.driver.clear(); this.info(); break;
        case 'model': this.sid.model = m.model; this.sid.fcCache = -1; break;
        case 'volume': this.vol = m.v; break;
        // pico.html: the controller's own SID writes, timed in its microseconds (time_us_32)
        case 'streamReset': this.toStream(m.clock); break;
        case 'streamClock': this.streamClock(m.now); break;
        case 'streamWrites': this.streamClock(m.now); this.streamWrites(m); break;
      }
    } catch (err) { this.port.postMessage({ type: 'error', msg: String(err && err.message || err) }); }
  }
  cmdWaiting() { const w = this.waiting; this.waiting = []; for (const m of w) this.cmd(m); }
  lendVoices() { this.c64.lend(this.driver.voices); }
  toDriver() {
    if (this.mode === 'driver') return;
    this.mode = 'driver'; this.c64.borrowed = 0; this.sid.cps = CLOCK / sampleRate; this.sid.reset(); this.sid.write(0x18, 0x0F);
    this.driver.clear(); this.tickHz = 50; this.tickLeft = 0; this.info();
  }
  // pico.html: writes with the Pico's due times (its time_us_32). They play `lat` behind the Pico's
  // clock as it arrives: just more than the arrival jitter of the last 3 s (USB, the page's thread),
  // so the writes are never late and the sound stays as close to the picture as it can.
  toStream(clock) {
    if (this.mode !== 'stream') { this.mode = 'stream'; this.info(); }
    this.sid.reset(); this.driver.clear(); this.sq = []; this.sqHead = 0;
    if (this.kick) this.kick.start();
    if (clock) this.sid.cps = clock / sampleRate;
  }
  // Every packet's send time: x = arrival (audio time) − send time (Pico time, unwrapped)
  streamClock(now) {
    const audioUs = this.samples * 1e6 / sampleRate;
    const step = this.lastNow === undefined ? 0 : (now - this.lastNow) | 0;
    if (this.lastNow === undefined || Math.abs(step) > 2e6) { this.picoUn = now; this.xs = []; this.off = undefined; }   // a new start
    else this.picoUn += step;
    this.lastNow = now;
    const xs = this.xs;
    xs.push(audioUs - this.picoUn);
    if (xs.length > 150) xs.shift();
    let lo = Infinity, hi = -Infinity;
    for (const x of xs) { if (x < lo) lo = x; if (x > hi) hi = x; }
    this.lat = Math.min(100000, Math.max(12000, hi - lo + 8000));
    const want = -(lo + this.lat);   // Pico time = audio time + off
    if (this.off === undefined || Math.abs(want - this.off) > 30000) this.off = want; else this.off += (want - this.off) * .05;
    if (--this.latSay <= 0 || !(this.latSay > 0)) { this.latSay = 25; this.port.postMessage({ type: 'stream', lat: this.lat }); }
  }
  streamWrites(m) {
    if (this.mode !== 'stream') this.toStream(m.clock);
    if (m.clock) this.sid.cps = m.clock / sampleRate;
    const w = m.w;
    for (let i = 0; i < w.length; i += 2) this.sq.push(w[i], w[i + 1]);
  }
  streamFlush() {
    const q = this.sq;
    if (this.sqHead >= q.length) return;
    if (this.off === undefined) return;
    const now = (this.samples * 1e6 / sampleRate + this.off) >>> 0;
    while (this.sqHead < q.length && ((q[this.sqHead] - now) | 0) <= 0) { const rv = q[this.sqHead + 1]; if (rv & 0x8000) { if (this.kick) this.kick.heard(rv >> 8 & 31, rv & 255); } else this.sid.write(rv >> 8, rv & 255); this.sqHead += 2; }
    if (this.sqHead > 4000) { q.splice(0, this.sqHead); this.sqHead = 0; }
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
    const out = outputs[0], L = out[0], n = L.length, c = this.c64, R = out[1], kick = this.mode === 'stream' ? this.kick : null;
    for (let i = 0; i < n; i++) {
      this.samples++;
      if (this.mode === 'stream') this.streamFlush();
      else if (this.mode === 'tune') {
        while (this.nextPlay <= this.cyc) this.playPeriod();
        c.flush(this.cyc);
        this.cyc += this.sid.cps;
        if (this.driver.active && --this.sfxLeft <= 0) {
          this.sfxLeft += sampleRate / 50;
          this.driver.tick(); this.lendVoices();   // finished effects give their voices back
        }
      } else if (this.mode === 'driver' && --this.tickLeft <= 0) { this.driver.tick(); this.tickLeft += sampleRate / this.tickHz; }
      const s = this.mode === 'idle' ? 0 : this.sid.sample() * this.vol;
      L[i] = s; if (R) R[i] = s;
      if (kick) { kick.sample(); L[i] += kick.outL * this.vol; if (R) R[i] += kick.outR * this.vol; }
      this.trace[this.traceAt] = this.sid.reg[0x18] & 15; this.traceAt = (this.traceAt + 1) & 511;
    }
    for (let k = 2; k < out.length; k++) out[k].set(L);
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
return { SID, C64, parsePSID, SidPlayer };   // for tools/sid-check.js, snes-check.js
}
if (typeof registerProcessor === 'function') sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor);
// For the pages: the worklet from the function above, as a data: URL (from file:// Chrome refuses blob: too)
function addSidWorklet(ctx) {
  const src = `(${sidWorklet})(sampleRate, AudioWorkletProcessor, registerProcessor);`;
  return ctx.audioWorklet.addModule('data:text/javascript;charset=utf-8,' + encodeURIComponent(src));
}
