// SID emulation for the display simulator: 6502 + SID + PSID loader + the clock's sound driver.
// Normally loaded with audioWorklet.addModule(). Pages opened from file:// may not load worklets;
// then index.html loads this file as a plain script and runs the same code on the main thread.
function sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor) {
'use strict';

const CLOCK = 985248;                       // PAL C64 clock; the clock's PWM PHI2 is 1 MHz, close enough
const PAL_VBI = CLOCK / (312 * 63);         // 50.12 Hz
const NTSC_VBI = 1022727 / (263 * 65);      // 59.83 Hz, for tunes made for American C64s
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
    // the 6581's DC offset makes volume-register samples ("digis") audible
    const x = (direct + fo + (this.model === 6581 ? -400 : -40)) * (mv & 15) / 15;
    const y = x - this.x1 + .996 * this.y1; this.x1 = x; this.y1 = y;
    return Math.tanh(y / 4096);
  }
}

// ---------------------------------------------------------------- 6502
const NAME = new Array(256), MODE = new Array(256);
function def(n, ...p) { for (let i = 0; i < p.length; i += 2) { NAME[p[i + 1]] = n; MODE[p[i + 1]] = p[i]; } }
def('ADC', 'imm', 0x69, 'zp', 0x65, 'zpx', 0x75, 'abs', 0x6D, 'abx', 0x7D, 'aby', 0x79, 'izx', 0x61, 'izy', 0x71);
def('AND', 'imm', 0x29, 'zp', 0x25, 'zpx', 0x35, 'abs', 0x2D, 'abx', 0x3D, 'aby', 0x39, 'izx', 0x21, 'izy', 0x31);
def('ASL', 'acc', 0x0A, 'zp', 0x06, 'zpx', 0x16, 'abs', 0x0E, 'abx', 0x1E);
def('BCC', 'rel', 0x90); def('BCS', 'rel', 0xB0); def('BEQ', 'rel', 0xF0); def('BMI', 'rel', 0x30);
def('BNE', 'rel', 0xD0); def('BPL', 'rel', 0x10); def('BVC', 'rel', 0x50); def('BVS', 'rel', 0x70);
def('BIT', 'zp', 0x24, 'abs', 0x2C); def('BRK', 'imp', 0x00);
def('CLC', 'imp', 0x18); def('CLD', 'imp', 0xD8); def('CLI', 'imp', 0x58); def('CLV', 'imp', 0xB8);
def('CMP', 'imm', 0xC9, 'zp', 0xC5, 'zpx', 0xD5, 'abs', 0xCD, 'abx', 0xDD, 'aby', 0xD9, 'izx', 0xC1, 'izy', 0xD1);
def('CPX', 'imm', 0xE0, 'zp', 0xE4, 'abs', 0xEC); def('CPY', 'imm', 0xC0, 'zp', 0xC4, 'abs', 0xCC);
def('DEC', 'zp', 0xC6, 'zpx', 0xD6, 'abs', 0xCE, 'abx', 0xDE); def('DEX', 'imp', 0xCA); def('DEY', 'imp', 0x88);
def('EOR', 'imm', 0x49, 'zp', 0x45, 'zpx', 0x55, 'abs', 0x4D, 'abx', 0x5D, 'aby', 0x59, 'izx', 0x41, 'izy', 0x51);
def('INC', 'zp', 0xE6, 'zpx', 0xF6, 'abs', 0xEE, 'abx', 0xFE); def('INX', 'imp', 0xE8); def('INY', 'imp', 0xC8);
def('JMP', 'abs', 0x4C, 'ind', 0x6C); def('JSR', 'abs', 0x20);
def('LDA', 'imm', 0xA9, 'zp', 0xA5, 'zpx', 0xB5, 'abs', 0xAD, 'abx', 0xBD, 'aby', 0xB9, 'izx', 0xA1, 'izy', 0xB1);
def('LDX', 'imm', 0xA2, 'zp', 0xA6, 'zpy', 0xB6, 'abs', 0xAE, 'aby', 0xBE);
def('LDY', 'imm', 0xA0, 'zp', 0xA4, 'zpx', 0xB4, 'abs', 0xAC, 'abx', 0xBC);
def('LSR', 'acc', 0x4A, 'zp', 0x46, 'zpx', 0x56, 'abs', 0x4E, 'abx', 0x5E);
def('NOP', 'imp', 0xEA, 'imp', 0x1A, 'imp', 0x3A, 'imp', 0x5A, 'imp', 0x7A, 'imp', 0xDA, 'imp', 0xFA,
  'imm', 0x80, 'imm', 0x82, 'imm', 0x89, 'imm', 0xC2, 'imm', 0xE2, 'zp', 0x04, 'zp', 0x44, 'zp', 0x64,
  'zpx', 0x14, 'zpx', 0x34, 'zpx', 0x54, 'zpx', 0x74, 'zpx', 0xD4, 'zpx', 0xF4,
  'abs', 0x0C, 'abx', 0x1C, 'abx', 0x3C, 'abx', 0x5C, 'abx', 0x7C, 'abx', 0xDC, 'abx', 0xFC);
def('ORA', 'imm', 0x09, 'zp', 0x05, 'zpx', 0x15, 'abs', 0x0D, 'abx', 0x1D, 'aby', 0x19, 'izx', 0x01, 'izy', 0x11);
def('PHA', 'imp', 0x48); def('PHP', 'imp', 0x08); def('PLA', 'imp', 0x68); def('PLP', 'imp', 0x28);
def('ROL', 'acc', 0x2A, 'zp', 0x26, 'zpx', 0x36, 'abs', 0x2E, 'abx', 0x3E);
def('ROR', 'acc', 0x6A, 'zp', 0x66, 'zpx', 0x76, 'abs', 0x6E, 'abx', 0x7E);
def('RTI', 'imp', 0x40); def('RTS', 'imp', 0x60);
def('SBC', 'imm', 0xE9, 'zp', 0xE5, 'zpx', 0xF5, 'abs', 0xED, 'abx', 0xFD, 'aby', 0xF9, 'izx', 0xE1, 'izy', 0xF1, 'imm', 0xEB);
def('SEC', 'imp', 0x38); def('SED', 'imp', 0xF8); def('SEI', 'imp', 0x78);
def('STA', 'zp', 0x85, 'zpx', 0x95, 'abs', 0x8D, 'abx', 0x9D, 'aby', 0x99, 'izx', 0x81, 'izy', 0x91);
def('STX', 'zp', 0x86, 'zpy', 0x96, 'abs', 0x8E); def('STY', 'zp', 0x84, 'zpx', 0x94, 'abs', 0x8C);
def('TAX', 'imp', 0xAA); def('TAY', 'imp', 0xA8); def('TSX', 'imp', 0xBA);
def('TXA', 'imp', 0x8A); def('TXS', 'imp', 0x9A); def('TYA', 'imp', 0x98);
// undocumented opcodes that player routines use
def('LAX', 'zp', 0xA7, 'zpy', 0xB7, 'abs', 0xAF, 'aby', 0xBF, 'izx', 0xA3, 'izy', 0xB3, 'imm', 0xAB);
def('SAX', 'zp', 0x87, 'zpy', 0x97, 'abs', 0x8F, 'izx', 0x83);
def('DCP', 'zp', 0xC7, 'zpx', 0xD7, 'abs', 0xCF, 'abx', 0xDF, 'aby', 0xDB, 'izx', 0xC3, 'izy', 0xD3);
def('ISC', 'zp', 0xE7, 'zpx', 0xF7, 'abs', 0xEF, 'abx', 0xFF, 'aby', 0xFB, 'izx', 0xE3, 'izy', 0xF3);
def('SLO', 'zp', 0x07, 'zpx', 0x17, 'abs', 0x0F, 'abx', 0x1F, 'aby', 0x1B, 'izx', 0x03, 'izy', 0x13);
def('RLA', 'zp', 0x27, 'zpx', 0x37, 'abs', 0x2F, 'abx', 0x3F, 'aby', 0x3B, 'izx', 0x23, 'izy', 0x33);
def('SRE', 'zp', 0x47, 'zpx', 0x57, 'abs', 0x4F, 'abx', 0x5F, 'aby', 0x5B, 'izx', 0x43, 'izy', 0x53);
def('RRA', 'zp', 0x67, 'zpx', 0x77, 'abs', 0x6F, 'abx', 0x7F, 'aby', 0x7B, 'izx', 0x63, 'izy', 0x73);
def('ANC', 'imm', 0x0B, 'imm', 0x2B); def('ALR', 'imm', 0x4B); def('ARR', 'imm', 0x6B); def('SBX', 'imm', 0xCB);

class CPU6502 {
  constructor(bus) { this.bus = bus; this.a = 0; this.x = 0; this.y = 0; this.s = 0xFF; this.p = 0x24; this.pc = 0; this.brkStops = true; }
  rd(a) { return this.bus.read(a & 0xFFFF); }
  wr(a, v) { this.bus.write(a & 0xFFFF, v & 0xFF); }
  push(v) { this.wr(0x100 | this.s, v); this.s = (this.s - 1) & 255; }
  pull() { this.s = (this.s + 1) & 255; return this.rd(0x100 | this.s); }
  nz(v) { this.p = (this.p & 0x7D) | (v & 0x80) | (v ? 0 : 2); return v; }
  setC(b) { this.p = (this.p & 0xFE) | (b ? 1 : 0); }
  setV(b) { this.p = (this.p & 0xBF) | (b ? 0x40 : 0); }
  addr(m) {
    const pc = this.pc;
    switch (m) {
      case 'imp': case 'acc': return -1;
      case 'imm': this.pc = (pc + 1) & 0xFFFF; return pc;
      case 'zp': this.pc = (pc + 1) & 0xFFFF; return this.rd(pc);
      case 'zpx': this.pc = (pc + 1) & 0xFFFF; return (this.rd(pc) + this.x) & 255;
      case 'zpy': this.pc = (pc + 1) & 0xFFFF; return (this.rd(pc) + this.y) & 255;
      case 'abs': this.pc = (pc + 2) & 0xFFFF; return this.rd(pc) | this.rd(pc + 1) << 8;
      case 'abx': this.pc = (pc + 2) & 0xFFFF; return ((this.rd(pc) | this.rd(pc + 1) << 8) + this.x) & 0xFFFF;
      case 'aby': this.pc = (pc + 2) & 0xFFFF; return ((this.rd(pc) | this.rd(pc + 1) << 8) + this.y) & 0xFFFF;
      case 'ind': { this.pc = (pc + 2) & 0xFFFF; const p = this.rd(pc) | this.rd(pc + 1) << 8; return this.rd(p) | this.rd((p & 0xFF00) | ((p + 1) & 0xFF)) << 8; }
      case 'izx': { this.pc = (pc + 1) & 0xFFFF; const z = (this.rd(pc) + this.x) & 255; return this.rd(z) | this.rd((z + 1) & 255) << 8; }
      case 'izy': { this.pc = (pc + 1) & 0xFFFF; const z = this.rd(pc); return ((this.rd(z) | this.rd((z + 1) & 255) << 8) + this.y) & 0xFFFF; }
      case 'rel': { this.pc = (pc + 1) & 0xFFFF; const o = this.rd(pc); return (this.pc + (o < 128 ? o : o - 256)) & 0xFFFF; }
    }
  }
  adc(v) {
    const a = this.a, c = this.p & 1;
    if (this.p & 8) {
      let lo = (a & 0x0F) + (v & 0x0F) + c;
      if (lo >= 0x0A) lo = ((lo + 0x06) & 0x0F) + 0x10;
      let r = (a & 0xF0) + (v & 0xF0) + lo;
      this.p = (this.p & 0x3C) | (((a + v + c) & 255) ? 0 : 2) | (r & 0x80) | ((~(a ^ v) & (a ^ r) & 0x80) ? 0x40 : 0);
      if (r >= 0xA0) r += 0x60;
      this.setC(r >= 0x100); this.a = r & 255;
    } else {
      const r = a + v + c;
      this.setV(~(a ^ v) & (a ^ r) & 0x80); this.setC(r > 255); this.a = this.nz(r & 255);
    }
  }
  sbc(v) {
    if (!(this.p & 8)) { this.adc(v ^ 0xFF); return; }
    const a = this.a, c = this.p & 1, b = a - v - (1 - c);
    let lo = (a & 0x0F) - (v & 0x0F) - (1 - c);
    if (lo < 0) lo = ((lo - 0x06) & 0x0F) - 0x10;
    let r = (a & 0xF0) - (v & 0xF0) + lo;
    if (r < 0) r -= 0x60;
    this.setC(b >= 0); this.setV((a ^ v) & (a ^ b) & 0x80); this.nz(b & 255);
    this.a = r & 255;
  }
  cmp(r, v) { this.setC(r >= v); this.nz((r - v) & 255); }
  asl(v) { this.setC(v & 0x80); return (v << 1) & 255; }
  lsr(v) { this.setC(v & 1); return v >> 1; }
  rol(v) { const c = this.p & 1; this.setC(v & 0x80); return ((v << 1) | c) & 255; }
  ror(v) { const c = this.p & 1; this.setC(v & 1); return (v >> 1) | (c << 7); }
  rmw(ad, f) {
    if (ad < 0) { this.a = this.nz(f.call(this, this.a)); return this.a; }
    const v = f.call(this, this.rd(ad)); this.wr(ad, v); this.nz(v); return v;
  }
  step() {
    const op = this.rd(this.pc); this.pc = (this.pc + 1) & 0xFFFF;
    const n = NAME[op];
    if (n === undefined) return false;
    if (n === 'BRK') {
      if (this.brkStops) return false;
      const r = (this.pc + 1) & 0xFFFF; this.push(r >> 8); this.push(r & 255); this.push(this.p | 0x30);
      this.p |= 4; this.pc = this.rd(0xFFFE) | this.rd(0xFFFF) << 8; return true;
    }
    const ad = this.addr(MODE[op]);
    switch (n) {
      case 'LDA': this.a = this.nz(this.rd(ad)); break;
      case 'LDX': this.x = this.nz(this.rd(ad)); break;
      case 'LDY': this.y = this.nz(this.rd(ad)); break;
      case 'STA': this.wr(ad, this.a); break;
      case 'STX': this.wr(ad, this.x); break;
      case 'STY': this.wr(ad, this.y); break;
      case 'TAX': this.x = this.nz(this.a); break;
      case 'TAY': this.y = this.nz(this.a); break;
      case 'TXA': this.a = this.nz(this.x); break;
      case 'TYA': this.a = this.nz(this.y); break;
      case 'TSX': this.x = this.nz(this.s); break;
      case 'TXS': this.s = this.x; break;
      case 'ADC': this.adc(this.rd(ad)); break;
      case 'SBC': this.sbc(this.rd(ad)); break;
      case 'AND': this.a = this.nz(this.a & this.rd(ad)); break;
      case 'ORA': this.a = this.nz(this.a | this.rd(ad)); break;
      case 'EOR': this.a = this.nz(this.a ^ this.rd(ad)); break;
      case 'CMP': this.cmp(this.a, this.rd(ad)); break;
      case 'CPX': this.cmp(this.x, this.rd(ad)); break;
      case 'CPY': this.cmp(this.y, this.rd(ad)); break;
      case 'BIT': { const v = this.rd(ad); this.p = (this.p & 0x3D) | (v & 0xC0) | ((this.a & v) ? 0 : 2); break; }
      case 'INC': this.wr(ad, this.nz((this.rd(ad) + 1) & 255)); break;
      case 'DEC': this.wr(ad, this.nz((this.rd(ad) - 1) & 255)); break;
      case 'INX': this.x = this.nz((this.x + 1) & 255); break;
      case 'INY': this.y = this.nz((this.y + 1) & 255); break;
      case 'DEX': this.x = this.nz((this.x - 1) & 255); break;
      case 'DEY': this.y = this.nz((this.y - 1) & 255); break;
      case 'ASL': this.rmw(ad, this.asl); break;
      case 'LSR': this.rmw(ad, this.lsr); break;
      case 'ROL': this.rmw(ad, this.rol); break;
      case 'ROR': this.rmw(ad, this.ror); break;
      case 'BPL': if (!(this.p & 0x80)) this.pc = ad; break;
      case 'BMI': if (this.p & 0x80) this.pc = ad; break;
      case 'BVC': if (!(this.p & 0x40)) this.pc = ad; break;
      case 'BVS': if (this.p & 0x40) this.pc = ad; break;
      case 'BCC': if (!(this.p & 1)) this.pc = ad; break;
      case 'BCS': if (this.p & 1) this.pc = ad; break;
      case 'BNE': if (!(this.p & 2)) this.pc = ad; break;
      case 'BEQ': if (this.p & 2) this.pc = ad; break;
      case 'JMP': this.pc = ad; break;
      case 'JSR': { const r = (this.pc - 1) & 0xFFFF; this.push(r >> 8); this.push(r & 255); this.pc = ad; break; }
      case 'RTS': { const lo = this.pull(); this.pc = ((lo | this.pull() << 8) + 1) & 0xFFFF; break; }
      case 'RTI': { this.p = (this.pull() & 0xEF) | 0x20; const lo = this.pull(); this.pc = lo | this.pull() << 8; break; }
      case 'PHA': this.push(this.a); break;
      case 'PHP': this.push(this.p | 0x30); break;
      case 'PLA': this.a = this.nz(this.pull()); break;
      case 'PLP': this.p = (this.pull() & 0xEF) | 0x20; break;
      case 'CLC': this.p &= ~1; break;
      case 'SEC': this.p |= 1; break;
      case 'CLI': this.p &= ~4; break;
      case 'SEI': this.p |= 4; break;
      case 'CLD': this.p &= ~8; break;
      case 'SED': this.p |= 8; break;
      case 'CLV': this.p &= ~0x40; break;
      case 'NOP': break;
      case 'LAX': this.a = this.x = this.nz(this.rd(ad)); break;
      case 'SAX': this.wr(ad, this.a & this.x); break;
      case 'DCP': { const v = (this.rd(ad) - 1) & 255; this.wr(ad, v); this.cmp(this.a, v); break; }
      case 'ISC': { const v = (this.rd(ad) + 1) & 255; this.wr(ad, v); this.sbc(v); break; }
      case 'SLO': { const v = this.rmw(ad, this.asl); this.a = this.nz(this.a | v); break; }
      case 'RLA': { const v = this.rmw(ad, this.rol); this.a = this.nz(this.a & v); break; }
      case 'SRE': { const v = this.rmw(ad, this.lsr); this.a = this.nz(this.a ^ v); break; }
      case 'RRA': { const v = this.rmw(ad, this.ror); this.adc(v); break; }
      case 'ANC': this.a = this.nz(this.a & this.rd(ad)); this.setC(this.a & 0x80); break;
      case 'ALR': this.a = this.nz(this.lsr(this.a & this.rd(ad))); break;
      case 'ARR': { this.a = this.nz(this.ror(this.a & this.rd(ad))); this.setC(this.a & 0x40); this.setV((this.a >> 6 ^ this.a >> 5) & 1); break; }
      case 'SBX': { const t = (this.a & this.x) - this.rd(ad); this.setC(t >= 0); this.x = this.nz(t & 255); break; }
    }
    return true;
  }
}

// ---------------------------------------------------------------- C64 memory map, just enough for PSID tunes
const hex2 = v => v.toString(16).toUpperCase().padStart(2, '0'), hex4 = v => v.toString(16).toUpperCase().padStart(4, '0');
class C64 {
  constructor(sid) {
    this.sid = sid; this.mem = new Uint8Array(65536); this.ciaLatch = 0; this.raster = 0; this.cpu = new CPU6502(this);
    this.notes = new Map(); this.extraSids = []; this.sidWrites = 0; this.volWrites = 0; this.label = 'init';
    this.tuneLo = 0; this.tuneHi = 0;   // the loaded tune's address range
    this.cia2 = { latch: 0, run: false, nmi: false };   // CIA 2 timer A, the usual NMI source for digi samples
    this.shadow = new Uint8Array(32); this.borrowed = 0;   // what the tune last wrote; voices lent to sound effects (bit mask)
  }
  // Diagnostics: one entry per kind of problem, with a count, for the page and tools/sid-check.js
  note(key, text) { const n = this.notes.get(key); if (n) n.count++; else this.notes.set(key, { text, count: 1 }); }
  io() { const m = this.mem[1] & 7; return (m & 3) !== 0 && (m & 4) !== 0; }
  // This player has no ROMs: code running there would find only zeros
  romAt(pc) {
    if (pc >= this.tuneLo && pc < this.tuneHi) return '';
    const m = this.mem[1] & 3; return pc >= 0xE000 ? (m & 2 ? 'KERNAL' : '') : pc >= 0xA000 && pc < 0xC000 && m === 3 ? 'BASIC' : '';
  }
  read(a) {
    if (a >= 0xD000 && a < 0xE000 && this.io()) {
      if (a >= 0xD400 && a < 0xD800) return this.sid.read(a);
      if (a === 0xD012) return this.raster = (this.raster + 1) & 255;
      if (a === 0xD011) return 0x1B;
      if (a === 0xDC0D || a === 0xDD0D) return 0x81;
    }
    return this.mem[a];
  }
  write(a, v) {
    if (a >= 0xD000 && a < 0xE000 && this.io()) {
      if (a >= 0xD400 && a < 0xD800) {
        const base = a & 0xFFE0;
        if (base !== 0xD400) {
          if (this.extraSids.includes(base)) { this.note('sid2', `writes to a second SID at $${hex4(base)}: only one SID is emulated, those voices stay silent`); return; }
          this.note('mirror', `writes to $${hex4(a)}, a mirror of the SID registers (on a stereo setup, maybe meant for a second SID)`);
        }
        this.sidWrites++; if ((a & 31) === 0x18) this.volWrites++;
        this.tuneWrite(a & 31, v);
      }
      else if (a >= 0xDE00) this.note('io12', `writes to $${hex4(a)} (I/O 1 and 2): a second SID there is not emulated`);
      else if (a === 0xDD04) this.cia2.latch = (this.cia2.latch & 0xFF00) | v;
      else if (a === 0xDD05) this.cia2.latch = (this.cia2.latch & 0xFF) | v << 8;
      else if (a === 0xDD0D) { if (v & 1) this.cia2.nmi = !!(v & 0x80); }   // bit 7: set or clear the bits given
      else if (a === 0xDD0E) this.cia2.run = !!(v & 1);
      else if (a >= 0xDD06 && a <= 0xDD0F) this.note('cia2b', 'uses CIA 2 timer B or other CIA 2 features: not emulated');
      else if (a === 0xDC04) this.ciaLatch = (this.ciaLatch & 0xFF00) | v;
      else if (a === 0xDC05) this.ciaLatch = (this.ciaLatch & 0xFF) | v << 8;
      return;
    }
    this.mem[a] = v;
  }
  // A tune's SID write: always remembered, held back while a sound effect has the voice
  tuneWrite(r, v) {
    this.shadow[r] = v;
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
  nmiActive() { const t = this.cia2; return t.run && t.nmi && t.latch >= 40; }
  nmi() {
    const m = this.mem, v = m[1] & 2 ? m[0x318] | m[0x319] << 8 : m[0xFFFA] | m[0xFFFB] << 8;
    if (!v) return;
    const was = this.label; this.label = 'nmi';
    this.call(v, 0, 4000, 'irq');
    this.label = was;
  }
  // Run a routine until it returns. kind: 'jsr' (ends in RTS), 'irq' (RTI), 'kernal' (via $0314, may JMP $EA31)
  call(addr, a, max, kind) {
    const c = this.cpu;
    c.a = a & 255; c.x = 0; c.y = 0; c.s = 0xFF; c.p = 0x24 | (kind === 'jsr' ? 0 : 4);
    if (kind === 'jsr') { c.push(0xFF); c.push(0xFE); }
    else { c.push(0xFF); c.push(0xFF); c.push(c.p); if (kind === 'kernal') { c.push(0); c.push(0); c.push(0); } }
    c.pc = addr;
    const who = this.label;
    for (let n = 0; n < max; n++) {
      const pc = c.pc;
      if (pc === 0xFFFF || pc === 0xEA31 || pc === 0xEA81 || pc === 0xEA7E || pc === 0xFEBC) return true;
      const rom = this.romAt(pc);
      if (rom) { this.note(`rom-${who}-${pc}`, `${who} calls the ${rom} ROM at $${hex4(pc)}; this player has no ROMs`); return false; }
      if (!c.step()) {
        const op = this.mem[pc];
        if (NAME[op] === undefined) this.note(`op-${op}`, `${who}: unsupported 6502 opcode $${hex2(op)} at $${hex4(pc)}`);
        else this.note(`brk-${who}-${pc}`, `${who}: BRK at $${hex4(pc)}, the code ran into empty memory`);
        return false;
      }
    }
    this.note(`slow-${who}`, who === 'init'
      ? `init did not return within ${max.toLocaleString('en')} instructions (normal for RSID tunes that loop and play from an interrupt)`
      : `play did not return within ${max.toLocaleString('en')} instructions`);
    return false;
  }
}

// PSID: $01 before calling a routine at addr: all ROMs in below $A000, BASIC out below $D000, all out above
const psidBank = addr => addr < 0xA000 ? 0x37 : addr < 0xD000 ? 0x36 : 0x35;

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
    name: str(0x16), author: str(0x36), released: str(0x56), data: d.slice(p), model: ((flags >> 4) & 3) === 2 ? 8580 : 6581 };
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
    this.port.onmessage = e => this.cmd(e.data);
  }
  diag() {
    this.diagSent = this.c64.notes.size;
    this.port.postMessage({ type: 'diag', notes: [...this.c64.notes.values()].map(n => n.text + (n.count > 1 ? ` (×${n.count})` : '')) });
  }
  info() {
    const t = this.tune;
    this.port.postMessage(this.mode === 'tune'
      ? { type: 'info', mode: 'tune', name: t.name, author: t.author, released: t.released, song: this.song, songs: t.songs, hz: this.tickHz, model: this.sid.model, rsid: t.rsid }
      : { type: 'info', mode: this.mode, model: this.sid.model });
  }
  cmd(m) {
    try {
      switch (m.cmd) {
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
        case 'stop': this.mode = 'idle'; this.sid.reset(); this.driver.clear(); this.info(); break;
        case 'model': this.sid.model = m.model; this.sid.fcCache = -1; break;
        case 'volume': this.vol = m.v; break;
      }
    } catch (err) { this.port.postMessage({ type: 'error', msg: String(err && err.message || err) }); }
  }
  lendVoices() { let m = 0; for (const t of this.driver.tracks) for (const v of t.voices) m |= 1 << v; this.c64.lend(m); }
  toDriver() {
    if (this.mode === 'driver') return;
    this.mode = 'driver'; this.c64.borrowed = 0; this.sid.reset(); this.sid.write(0x18, 0x0F); this.driver.clear(); this.tickHz = 50; this.tickLeft = 0; this.info();
  }
  startSong(n) {
    const t = this.tune, c = this.c64;
    this.song = n; c.mem.fill(0);
    c.mem.set(t.data.subarray(0, Math.max(0, 65536 - t.load)), t.load);
    c.mem[1] = t.rsid ? 0x37 : psidBank(t.init); c.mem[0x02A6] = t.ntsc ? 0 : 1; c.ciaLatch = 0;
    c.tuneLo = t.load; c.tuneHi = Math.min(0x10000, t.load + t.data.length);
    c.cia2 = { latch: 0, run: false, nmi: false }; this.nmiLeft = 0; c.shadow.fill(0); c.borrowed = 0; this.sfxLeft = 0;
    c.notes.clear(); c.extraSids = t.extraSids; c.sidWrites = 0; c.volWrites = 0; this.ticks = 0; this.diagSent = -1;
    if (t.load < 0x07E8) c.note('lowload', `loads at $${hex4(t.load)}, below the usual $07E8: may overwrite system memory the tune expects`);
    if (t.load + t.data.length > 0x10000) c.note('long', 'the data runs past $FFFF and was cut off');
    if (t.extraSids.length) c.note('multi', `made for ${t.extraSids.length + 1} SIDs: only the first is emulated`);
    this.sid.reset(); this.driver.clear();
    c.label = 'init';
    c.call(t.init, n - 1, 3000000, 'jsr');
    c.label = 'play';
    this.speedCIA = !!((n - 1 < 32 ? t.speed >>> (n - 1) : t.speed >>> 31) & 1);
    this.mode = 'tune'; this.tickLeft = 0; this.tickHz = this.rate(); this.info(); this.diag();
  }
  rate() {
    const l = this.c64.ciaLatch;
    let r = this.speedCIA ? (l ? CLOCK / l : 60) : (this.tune.rsid && l ? CLOCK / l : this.tune.ntsc ? NTSC_VBI : PAL_VBI);
    return Math.max(10, Math.min(1000, r));
  }
  tick() {
    if (this.mode === 'driver') { this.driver.tick(); return; }
    const t = this.tune, m = this.c64.mem;
    let addr = t.play, kind = 'jsr';
    if (addr && !t.rsid) m[1] = psidBank(addr);
    if (!addr) {
      const k = m[0x314] | m[0x315] << 8;
      if ((m[1] & 2) && k) { addr = k; kind = 'kernal'; } else { addr = m[0xFFFE] | m[0xFFFF] << 8; kind = 'irq'; }
    }
    if (addr) this.c64.call(addr, 0, 40000, kind);
    else this.c64.note('noplay', 'no play address and no interrupt vector set by init: nothing to call');
    if (++this.ticks === 100) {
      const c = this.c64;
      if (!c.sidWrites) c.note('silent', 'no SID register writes in the first 100 play calls');
      else if (c.volWrites > 400) c.note('digi', 'writes the volume register very often: digi samples, only roughly emulated');
    }
    if (this.c64.notes.size !== this.diagSent) this.diag();
    const r = this.rate();
    if (Math.abs(r - this.tickHz) > .01) { this.tickHz = r; this.info(); }
  }
  process(_, outputs) {
    const out = outputs[0], L = out[0], n = L.length;
    for (let i = 0; i < n; i++) {
      if (this.mode !== 'idle' && --this.tickLeft <= 0) { this.tick(); this.tickLeft += sampleRate / this.tickHz; }
      if (this.mode === 'tune' && this.driver.tracks.length && --this.sfxLeft <= 0) {
        this.sfxLeft += sampleRate / 50;
        this.driver.tick(); this.lendVoices();   // finished effects give their voices back
      }
      if (this.mode === 'tune' && this.c64.nmiActive()) {
        this.nmiLeft -= CLOCK / sampleRate;
        for (let k = 0; this.nmiLeft <= 0 && k < 64; k++) { this.c64.nmi(); this.nmiLeft += this.c64.cia2.latch + 1; }
        if (this.nmiLeft <= 0) this.nmiLeft = 0;
      }
      L[i] = this.mode === 'idle' ? 0 : this.sid.sample() * this.vol;
    }
    for (let c = 1; c < out.length; c++) out[c].set(L);
    if ((this.vizLeft -= n) <= 0) {
      this.vizLeft += sampleRate / 60;
      // Only what the Pico itself knows: the registers it wrote, plus an envelope model.
      this.port.postMessage({ type: 'viz', regs: this.sid.reg.slice(0, 25), env: this.sid.v.map(v => v.env), mode: this.mode });
    }
    return true;
  }
}
registerProcessor('sid-player', SidPlayer);
return { SID, CPU6502, C64, parsePSID, SidPlayer, NAME };   // for tools/sid-check.js
}
if (typeof registerProcessor === 'function') sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor);
