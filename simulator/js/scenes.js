// Clock faces, test pattern and the Sound scene
// The two clock faces are ported to firmware/esp32-xy-game/src/clock.cpp: change both.
'use strict';

// ---------------------------------------------------------------------------
// Scenes
// ---------------------------------------------------------------------------
const WEEKDAYS = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'];
const p2 = n => String(n).padStart(2, '0');
function hourOf(d) { let h = d.getHours(); if (S.h12) { h %= 12; if (h === 0) h = 12; } return h; }

function sceneDigital(dl, d) {
  const sec = d.getSeconds() + d.getMilliseconds() / 1000;
  dl.text(`${p2(hourOf(d))}:${p2(d.getMinutes())}:${p2(d.getSeconds())}`, 0, .1, .36);
  dl.text(`${WEEKDAYS[d.getDay()]} ${p2(d.getDate())}.${p2(d.getMonth() + 1)}.${d.getFullYear()}`, 0, -.42, .12);
  for (let i = 0; i < 12; i++) {
    const a = i / 12 * TAU;
    dl.circle(Math.sin(a) * .92, Math.cos(a) * .92, .008);
  }
  const a = sec / 60 * TAU;
  dl.circle(Math.sin(a) * .92, Math.cos(a) * .92, .022);
}

function hand(dl, a, len, width, tail) {
  const sx = Math.sin(a), sy = Math.cos(a);
  if (width <= 0) { dl.line(-sx * tail, -sy * tail, sx * len, sy * len); return; }
  // A rotated ellipse is impossible (the generator's axes are fixed), so wide hands are diamonds.
  const mx = sx * len * .3, my = sy * len * .3, nx = -sy * width, ny = sx * width;
  dl.line(0, 0, mx + nx, my + ny); dl.line(mx + nx, my + ny, sx * len, sy * len);
  dl.line(0, 0, mx - nx, my - ny); dl.line(mx - nx, my - ny, sx * len, sy * len);
}
function sceneAnalog(dl, d) {
  const s = d.getSeconds() + d.getMilliseconds() / 1000, m = d.getMinutes() + s / 60, h = d.getHours() % 12 + m / 60;
  dl.circle(0, 0, .95);
  for (let i = 0; i < 12; i++) {
    const a = i / 12 * TAU, r0 = i % 3 === 0 ? .74 : .83;
    dl.line(Math.sin(a) * r0, Math.cos(a) * r0, Math.sin(a) * .9, Math.cos(a) * .9);
  }
  dl.text('12', 0, .6, .13); dl.text('3', .6, 0, .13); dl.text('6', 0, -.6, .13); dl.text('9', -.6, 0, .13);
  dl.text(`${WEEKDAYS[d.getDay()]} ${p2(d.getDate())}`, .34, 0, .07);
  hand(dl, h / 12 * TAU, .46, .04, 0);
  hand(dl, m / 60 * TAU, .72, .025, 0);
  hand(dl, s / 60 * TAU, .84, 0, .14);
  dl.circle(0, 0, .03);
}

function sceneTest(dl) {
  dl.circle(0, 0, .95); dl.circle(0, 0, .6); dl.circle(0, 0, .3);
  for (let k = 0; k < 12; k++) {
    const a = k * Math.PI / 12, c = Math.cos(a) * .9, s = Math.sin(a) * .9;
    dl.line(-c, -s, c, s);
  }
  // Octant demo: small circle k lights only octant k.
  for (let k = 0; k < 8; k++) {
    const ph = (k + .5) * OCT;
    dl.circle(-Math.cos(ph) * .78, Math.sin(ph) * .78, .07, 1 << k);
  }
  dl.ellipse(0, 0, .45, .15, 0xFF); dl.ellipse(0, 0, .15, .45, 0xFF);
}

// ---- Sound: drawn only from what the firmware knows (SID registers it wrote + envelope model)
const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const SID_CLOCK = 985248;
const bands = new Float32Array(16);
const sidHz = (r, v) => (r[v * 7] | r[v * 7 + 1] << 8) * SID_CLOCK / 16777216;
function cutoffHz(r) { const fc = (r[0x15] & 7) | r[0x16] << 3; return S.chip === '8580' ? 30 + fc * 5.8 : 220 + 11000 * Math.pow(fc / 2047, 1.8); }
const cleanText = t => String(t || '').split('').map(c => glyphOf(c) ? c : ' ').join('').replace(/\s+/g, ' ').trim();
function waveName(c) { const n = []; if (c & 0x10) n.push('TRI'); if (c & 0x20) n.push('SAW'); if (c & 0x40) n.push('PUL'); if (c & 0x80) n.push('NOI'); return n.join('+'); }
function waveVal(c, ph, pw) {     // combined waveforms AND their bits; min() is close enough for a picture
  let w = 1, any = false;
  if (c & 0x10) { w = Math.min(w, ph < .5 ? 2 * ph : 2 - 2 * ph); any = true; }
  if (c & 0x20) { w = Math.min(w, ph); any = true; }
  if (c & 0x40) { w = Math.min(w, ph >= pw ? 1 : 0); any = true; }
  if (c & 0x80) { w = Math.min(w, Math.random()); any = true; }
  return any ? w * 2 - 1 : 0;
}
function filterGain(r, f) {
  const m = r[0x18], x = f / cutoffHz(r); let g = 0;
  if (m & 0x10) g += 1 / (1 + x * x); if (m & 0x20) g += x / (1 + x * x); if (m & 0x40) g += x * x / (1 + x * x);
  return g;
}
function harmonic(c, n, pw) {
  let a = 0;
  if (c & 0x10) a = Math.max(a, n % 2 ? 1 / (n * n) : 0);
  if (c & 0x20) a = Math.max(a, 1 / n);
  if (c & 0x40) a = Math.max(a, Math.abs(Math.sin(Math.PI * n * pw)) / n);
  return a;
}
function sceneSound(dl, dt) {
  const v = audio.viz;
  if (!audio.on || !v) { dl.text('SID', 0, .3, .32); dl.text('SOUND OFF', 0, -.12, .11); dl.text(S.sound ? 'CLICK TO START SOUND' : 'PRESS ENABLE SOUND', 0, -.36, .08); return; }
  const r = v.regs, vol = (r[0x18] & 15) / 15, info = audio.info || {};
  if (info.mode === 'tune') { dl.text(cleanText(info.name).slice(0, 22), 0, .9, .08); dl.text(cleanText(info.author).slice(0, 26), 0, .78, .06); }
  else dl.text(v.mode === 'driver' ? 'CLOCK SOUND DRIVER' : 'SID IDLE', 0, .86, .09);
  const voices = [0, 1, 2].map(i => ({ c: r[i * 7 + 4], hz: sidHz(r, i), pw: (r[i * 7 + 2] | (r[i * 7 + 3] & 15) << 8) / 4096,
    e: v.env[i] / 255 * vol, filt: r[0x17] >> i & 1, muted: i === 2 && (r[0x18] & 0x80) && !(r[0x17] & 4) }));
  const act = voices.filter(x => x.e > .02 && (x.c & 0xF0) && x.hz > 15 && !x.muted);
  // A digi: samples written to the volume register; the worklet sends the last few ms of them
  let digi = null;
  if (v.digi) {
    let lo = 15, hi = 0, sum = 0;
    for (const x of v.digi) { lo = Math.min(lo, x); hi = Math.max(hi, x); sum += x; }
    const mid = sum / v.digi.length, half = Math.max(1.5, (hi - lo) / 2);   // a 2-bit digi fills the height too
    digi = Float32Array.from(v.digi, x => (x - mid) / half);
  }
  if (digi) {   // drawn on its own, or faintly over the voices' waveform
    const N = 64, b = act.length ? .35 : 1;
    let px = 0, py = 0;
    for (let k = 0; k <= N; k++) {
      const X = -.85 + 1.7 * k / N, Y = .47 + .2 * digi[Math.min(digi.length - 1, Math.round(k / N * (digi.length - 1)))];
      if (k) dl.line(px, py, X, Y, b);
      px = X; py = Y;
    }
    dl.text('DIGI', 0, -.37, .06);
  }
  // Waveform, rebuilt from the registers; two periods of the lowest voice, so it stands still
  if (act.length) {
    const win = clamp(2 / Math.min(...act.map(x => x.hz)), .002, .025), N = 64;
    const norm = Math.max(1, act.reduce((s, x) => s + x.e, 0));
    let px = 0, py = 0;
    for (let k = 0; k <= N; k++) {
      const t = k / N * win; let s = 0;
      for (const x of act) s += x.e * waveVal(x.c, (x.hz * t) % 1, x.pw);
      const X = -.85 + 1.7 * k / N, Y = .47 + .2 * s / norm;
      if (k) dl.line(px, py, X, Y);
      px = X; py = Y;
    }
  } else if (!digi) dl.line(-.85, .47, .85, .47);
  // One ring per voice: size = envelope, dot = pitch class (like an hour hand), note name inside
  for (let i = 0; i < 3; i++) {
    const x = voices[i], cx = (i - 1) * .55, cy = .02, rr = .045 + .15 * (x.muted ? 0 : x.e);
    dl.circle(cx, cy, rr);
    if (x.e > .03 && x.hz > 15 && !x.muted && (x.c & 0xF0)) {
      const mi = Math.round(69 + 12 * Math.log2(x.hz / 440)), pc = ((mi % 12) + 12) % 12;
      if (rr > .1) dl.text(NOTE_NAMES[pc] + Math.floor(mi / 12 - 1), cx, cy, .07);
      const a = pc / 12 * TAU;
      dl.circle(cx + Math.sin(a) * (rr + .03), cy + Math.cos(a) * (rr + .03), .012);
    }
    const lbl = waveName(x.c) + (x.c & 4 ? ' RM' : '') + (x.c & 2 ? ' SY' : '') + (x.filt ? ' F' : '');
    if (lbl) dl.text(lbl, cx, -.27, .065);
  }
  // Spectrum from the harmonics each waveform has, through the filter
  const tgt = new Float32Array(16), lo = 80, hi = 10000, LN = Math.log(hi / lo);
  for (const x of act) {
    if (x.c & 0x80) { for (let k = 0; k < 16; k++) tgt[k] += x.e * .25 * (x.filt ? filterGain(r, lo * Math.exp(LN * (k + .5) / 16)) : 1); continue; }
    for (let n = 1; n <= 48; n++) {
      const f = x.hz * n; if (f > hi) break; if (f < lo) continue;
      let a = x.e * harmonic(x.c, n, x.pw); if (x.filt) a *= filterGain(r, f);
      tgt[Math.floor(16 * Math.log(f / lo) / LN)] += a;
    }
  }
  if (digi) {   // the digi's own spectrum: Goertzel at each band's centre, Hann window
    const n = digi.length, w = act.length ? .5 : 1;
    for (let k = 0; k < 16; k++) {
      const c = 2 * Math.cos(TAU * lo * Math.exp(LN * (k + .5) / 16) / v.digiRate);
      let s1 = 0, s2 = 0;
      for (let j = 0; j < n; j++) { const s0 = digi[j] * (.5 - .5 * Math.cos(TAU * j / n)) + c * s1 - s2; s2 = s1; s1 = s0; }
      tgt[k] += w * 4 * Math.sqrt(Math.max(0, s1 * s1 + s2 * s2 - c * s1 * s2)) / n;
    }
  }
  for (let k = 0; k < 16; k++) {
    const h = tgt[k] > 0 ? clamp((20 * Math.log10(tgt[k]) + 42) / 42, 0, 1) : 0;
    bands[k] = Math.max(h, bands[k] - dt * 1.6);
    const X = -.75 + 1.5 * (k + .5) / 16;
    if (bands[k] > .02) dl.line(X, -.86, X, -.86 + .42 * bands[k]);
  }
  dl.line(-.8, -.9, .8, -.9);
  if (r[0x17] & 7) dl.circle(-.75 + 1.5 * clamp(Math.log(cutoffHz(r) / lo) / LN, 0, 1), -.95, .015);   // filter cutoff
}
