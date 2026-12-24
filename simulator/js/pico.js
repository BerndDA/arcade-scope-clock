// Pico viewer (pico.html): the controller's display list and SID writes over Web Serial,
// drawn by the simulator's renderer and played by its SID. The packets: firmware/controller/src/system/viewer.h
'use strict';

// This page's own defaults (index.html has others: js/ui.js), set by eye with the scope as the screen
const BEAM_DEFAULTS = { bright: .28, focus: .8, bloom: .19, persist: .025, quad: 0, dxy: 0, h3db: -44, blank: 0, leak: 0 };
const S = { display: 'scope', phos: 'green', vol: .7, chip: '6581', ...BEAM_DEFAULTS };
const S_DEFAULTS = { ...S };
// The scope at 0.5 V/cm, as the Pico draws for it (SCREEN SCOPE): ±1 (±2.5 V) over all 10 divisions, not index.html's 6.4
view.zoom = 1.5625;
for (const [k, v] of new URLSearchParams(location.hash.slice(1))) if (k in S && v !== '') S[k] = typeof S[k] === 'number' ? +v : v;
function saveHash() {   // what differs from the defaults, as index.html keeps its settings
  const q = new URLSearchParams();
  for (const k of Object.keys(S)) if (S[k] !== S_DEFAULTS[k]) q.set(k, typeof S[k] === 'number' ? String(+S[k].toPrecision(4)) : S[k]);
  const h = q.toString();
  history.replaceState(null, '', h ? '#' + h : location.pathname);
}

const $ = id => document.getElementById(id);
const logEl = $('log'), statsEl = $('stats'), connectBtn = $('connect'), soundBtn = $('sound');

// ---------------------------------------------------------------------------
// Log: the Pico's text, as make monitor shows it
// ---------------------------------------------------------------------------
// Only whole lines of plain ASCII: the Pico's log is nothing else. A line with any other byte is a
// piece of a packet read out of step (connected in the middle of one), and is dropped.
let logText = '', logDirty = false, line = '', lineBad = false;
function logAdd(s) {
  for (const ch of s) {
    if (ch === '\n') { if (!lineBad) logText += line + '\n'; line = ''; lineBad = false; }
    else if (ch === '\r') continue;
    else if (ch === '\b') line = line.slice(0, -1);
    else if (ch === '\t' || (ch >= ' ' && ch < '\x7f')) line += ch;
    else lineBad = true;
  }
  if (line.length > 400) lineBad = true;   // no log line is that long
  if (logText.length > 60000) logText = logText.slice(logText.indexOf('\n', logText.length - 40000) + 1);
  logDirty = true;
}
const note = s => logAdd('\n[viewer] ' + s + '\n');
function logFlush() {
  if (!logDirty) return;
  const atEnd = logEl.scrollTop + logEl.clientHeight >= logEl.scrollHeight - 30;
  logEl.textContent = logText + (lineBad ? '' : line);   // the line being typed (@wifi, a prompt) shows at once
  if (atEnd) logEl.scrollTop = logEl.scrollHeight;
  logDirty = false;
}

// ---------------------------------------------------------------------------
// Sound: the simulator's SID worklet, in its stream mode
// ---------------------------------------------------------------------------
const audio = { ctx: null, node: null };
const sidCmd = m => audio.node && audio.node.port.postMessage(m);
// What the Pico sends while nothing plays is not kept: when the sound starts, it says all again (0x02: the
// SID's registers, the SNES' sound RAM)
let hears = false;
async function startAudio() {
  if (!audio.ctx) {
    const ctx = new AudioContext();
    let node;
    try {
      await ctx.audioWorklet.addModule('js/sid-worklet.js');
      node = new AudioWorkletNode(ctx, 'sid-player', { numberOfInputs: 0, outputChannelCount: [2] });
    } catch (err) { node = mainThreadSid(ctx); }   // file:// pages may not load worklets
    node.connect(ctx.destination);
    node.port.onmessage = e => fromWorklet(e.data);
    audio.ctx = ctx; audio.node = node;
    sidCmd({ cmd: 'volume', v: S.vol }); sidCmd({ cmd: 'model', model: +S.chip });
    sidCmd({ cmd: 'sidkick', bytes: Uint8Array.from(atob(SIDKICK_WASM), c => c.charCodeAt(0)).buffer });
    ctx.onstatechange = syncSound;
  }
  if (audio.ctx.state !== 'running') await audio.ctx.resume();
  syncSound();
}
function fromWorklet(m) {
  if (m.type === 'stream') audio.lat = m.lat;
  else if (m.type === 'sidkick') { audio.kick = true; syncSound(); }
  else if (m.type === 'error') { note(m.msg); if (m.msg.startsWith('SIDKick')) { audio.kick = true; syncSound(); } }   // the SID plays without it
}
function mainThreadSid(ctx) {
  let Proc;
  class Shim { constructor() { this.port = { postMessage: m => fromWorklet(m), onmessage: null }; } }
  sidWorklet(ctx.sampleRate, Shim, (n, c) => { Proc = c; });
  const proc = new Proc(), sp = ctx.createScriptProcessor(1024, 0, 2);
  sp.onaudioprocess = e => {
    const L = e.outputBuffer.getChannelData(0), R = e.outputBuffer.getChannelData(1);
    for (let o = 0; o < L.length; o += 128) proc.process([], [[L.subarray(o, o + 128), R.subarray(o, o + 128)]]);
  };
  sp.port = { postMessage: m => proc.port.onmessage({ data: m }) };
  return sp;
}
const soundOn = () => audio.ctx && audio.ctx.state === 'running';
function syncSound() {
  const now = !!(soundOn() && audio.kick);
  if (now && !hears && !LIVE) { hears = true; if (port.p) send(new Uint8Array([0x02])); }
  hears = now;
  soundBtn.classList.toggle('on', soundOn()); soundBtn.textContent = soundOn() ? 'Sound on' : 'Sound off';
}
soundBtn.onclick = () => soundOn() ? audio.ctx.suspend() : startAudio();
$('vol').value = S.vol;
$('vol').oninput = e => { S.vol = +e.target.value; sidCmd({ cmd: 'volume', v: S.vol }); saveHash(); };
$('chip').value = S.chip;
$('chip').onchange = e => { S.chip = e.target.value; sidCmd({ cmd: 'model', model: +S.chip }); saveHash(); };
$('display').value = S.display;
$('display').onchange = e => { S.display = e.target.value; layout(); saveHash(); };
$('phos').value = S.phos;
$('phos').onchange = e => { S.phos = e.target.value; layout(); saveHash(); };

// The beam controls and the circle generator's faults, as in index.html (js/ui.js)
const SLIDERS = {
  beamSliders: [
    { k: 'bright', label: 'Brightness', min: .2, max: 3, step: .01, fmt: v => v.toFixed(2) },
    { k: 'focus', label: 'Focus', hint: 'Spot size: smaller is sharper.', min: .5, max: 4, step: .05, fmt: v => v.toFixed(2) },
    { k: 'bloom', label: 'Glow', min: 0, max: 2, step: .01, fmt: v => v.toFixed(2) },
    { k: 'persist', label: 'Persistence', min: .002, max: 2, log: true, fmt: v => v < 1 ? (v * 1000).toFixed(v < .01 ? 1 : 0) + ' ms' : v.toFixed(2) + ' s',
      hint: 'How long moving things leave a trail.' },
  ],
  hwSliders: [
    { k: 'quad', label: 'Sin/cos phase', min: -15, max: 15, step: .1, fmt: v => v.toFixed(1) + '°', hint: 'Sine/cosine phase error. Filter trimmers off: circles become tilted ellipses.' },
    { k: 'dxy', label: 'X/Y phase', min: -15, max: 15, step: .1, fmt: v => v.toFixed(1) + '°', hint: 'X/Y channel phase error: lines open into thin ellipses.' },
    { k: 'h3db', label: 'Third harmonic', min: -70, max: -15, step: 1, fmt: v => v + ' dB', hint: 'Design: about −44 dB. Higher makes circles lumpy.' },
    { k: 'blank', label: 'Blanking offset', min: -22.5, max: 22.5, step: .5, fmt: v => v.toFixed(1) + '°', hint: 'Blanking timing offset: arcs rotate against their shapes.' },
    { k: 'leak', label: 'Blanking leakage', min: 0, max: .3, step: .005, fmt: v => (v * 100).toFixed(1) + ' %', hint: 'Shows the blanked beam: retrace and jumps between shapes.' },
  ],
};
const sliderSet = {};
for (const [box, specs] of Object.entries(SLIDERS)) for (const sp of specs) {
  const row = document.createElement('div');
  row.className = 'row';
  row.innerHTML = `<span class="lbl"></span><input type="range"><span class="val"></span>`;
  row.querySelector('.lbl').textContent = sp.label;
  if (sp.hint) row.title = sp.hint;
  const inp = row.querySelector('input'), val = row.querySelector('.val');
  if (sp.log) { inp.min = 0; inp.max = 1000; inp.step = 1; } else { inp.min = sp.min; inp.max = sp.max; inp.step = sp.step; }
  const toVal = x => sp.log ? sp.min * Math.pow(sp.max / sp.min, x / 1000) : +x;
  const fromVal = v => sp.log ? Math.log(v / sp.min) / Math.log(sp.max / sp.min) * 1000 : v;
  const set = v => { S[sp.k] = v; inp.value = fromVal(v); val.textContent = sp.fmt(v); };
  inp.addEventListener('input', () => { set(toVal(inp.value)); saveHash(); });
  set(S[sp.k]);
  sliderSet[sp.k] = set;
  $(box).appendChild(row);
}
$('resetBeam').onclick = () => { for (const [k, v] of Object.entries(BEAM_DEFAULTS)) sliderSet[k](v); saveHash(); };

// ---------------------------------------------------------------------------
// The packets (viewer.h): 0xFE 'V' type, then escaped (0xFD n for 0xFD + n): len(u16) payload sum(u8)
// ---------------------------------------------------------------------------
const stat = { frames: 0, bytes: 0, sid: 0, snes: 0, bad: 0 };
let frame = null;   // the display list drawn: { items, orbits, frameS, t (Pico µs), tunes }

// SID TUNES (the frame's flag): the picture waits as long as the sound, so the two match. A game or
// the menu shows each frame as it comes: the pad must not lag. Each frame is due at its Pico time on
// the page's clock (earliest arrival of the last 3 s, as the worklet does it for the sound) plus that
// delay; the delay grows at half speed (no frozen picture) and drops at once (the pad answers).
const pic = { q: [], xs: [], tUn: 0, lastT: undefined, delay: 0, want: 0 };
const soundLagMs = () => soundOn() && audio.lat ? audio.lat / 1000 + (audio.ctx.baseLatency + (audio.ctx.outputLatency || 0)) * 1000 : 0;
function frameIn(f) {
  const step = pic.lastT === undefined ? 0 : (f.t - pic.lastT) | 0;
  if (pic.lastT === undefined || Math.abs(step) > 2e6) { pic.tUn = f.t; pic.xs = []; pic.q = []; }   // a new start
  else pic.tUn += step;
  pic.lastT = f.t;
  f.at = pic.tUn / 1000;   // Pico ms, unwrapped
  pic.xs.push(performance.now() - f.at);
  if (pic.xs.length > 150) pic.xs.shift();
  pic.want = f.tunes ? soundLagMs() : 0;
  pic.q.push(f);
  if (pic.q.length > 100) pic.q.shift();   // 2 s: more than the sound ever waits
}
function frameNow(now, dt) {
  if (pic.want < pic.delay) pic.delay = pic.want;
  else pic.delay = Math.min(pic.want, pic.delay + dt * 500);
  if (!pic.q.length) return;
  if (pic.delay <= 0) { frame = pic.q[pic.q.length - 1]; pic.q = []; return; }
  const due = now - Math.min(...pic.xs) - pic.delay;   // Pico ms whose frame shows now
  let i = -1;
  while (i + 1 < pic.q.length && pic.q[i + 1].at <= due) i++;
  if (i >= 0) { frame = pic.q[i]; pic.q.splice(0, i + 1); }
}

// The Pico's screen (its SCREEN setting, the tube it was built for): shown when it changes, so a
// screen picked here to compare stays until then
let picoScreen = null;
function followScreen(want) {
  if (want === picoScreen) return;
  picoScreen = want;
  if (S.display === want) return;
  S.display = want; $('display').value = want; layout(); saveHash();
  note(`screen: ${$('display').selectedOptions[0].textContent}, as the Pico draws for`);
}
// The SID chip the Pico plays on (SID CHIP, with AUTO the tune's): the chip menu follows it
let picoChip = null;
function followChip(want) {
  if (want === picoChip) return;
  picoChip = want;
  if (S.chip === want) return;
  S.chip = want; $('chip').value = want; sidCmd({ cmd: 'model', model: +S.chip }); saveHash();
  note(`SID ${want}, as the Pico plays on`);
}
function onFrame(v, len) {
  const n = v.getUint16(4, true), orbits = v.getUint16(6, true), items = [];
  if (8 + n * 16 > len) return false;
  for (let i = 0; i < n; i++) {
    const o = 8 + i * 16, sx = v.getUint16(o, true), sy = v.getUint16(o + 2, true), px0 = v.getUint16(o + 4, true), py0 = v.getUint16(o + 6, true);
    const m = v.getUint8(o + 8), px = px0 & 0xFFF, py = py0 & 0xFFF;
    items.push({ mux: m & 3, phase: orbitPhase(m, py0), spiral: !!(px0 & POS_SPIRAL), mask: v.getUint8(o + 9), orbits: v.getUint8(o + 10), pathLen: v.getFloat32(o + 12, true),
      sx, sy, px, py, ax: sizeVal(sx), ay: sizeVal(sy), cx: posVal(px), cy: posVal(py) });
  }
  cosFilter(items);
  const flags = 8 + n * 16 < len ? v.getUint8(8 + n * 16) : 0;   // older firmware sends none
  const t = v.getUint32(0, true), tunes = (flags & 1) === 1;
  if (flags & 2) followScreen(flags & 4 ? (flags & 8 ? 'tube74' : 'tube') : 'scope');
  if (flags & 16) followChip(flags & 32 ? '8580' : '6581');
  frameIn({ items, orbits, frameS: Math.max(FRAME_S, orbits * ORBIT_S), t, tunes });
  if (hears) sidCmd({ cmd: 'streamClock', now: t });   // the sound's timing follows every frame
  stat.frames++;
  return true;
}
function onSid(v, len) {
  const now = v.getUint32(0, true), clock = v.getUint32(4, true), n = v.getUint16(8, true);
  if (10 + n * 6 > len) return false;
  const w = new Array(n * 2);
  for (let i = 0; i < n; i++) { const o = 10 + i * 6; w[2 * i] = v.getUint32(o, true); w[2 * i + 1] = v.getUint8(o + 4) << 8 | v.getUint8(o + 5); }
  stat.sid += n;
  if (hears) sidCmd({ cmd: 'streamWrites', now, clock, w });
  return true;
}

// Writes to the SNES' sound chip: 4 us steps from now. In the worklet's queue beside the SID's, bit 15 set
function onSnes(v, len) {
  const now = v.getUint32(0, true), n = v.getUint16(4, true);
  if (6 + n * 4 > len) return false;
  const w = new Array(n * 2);
  for (let i = 0; i < n; i++) { const o = 6 + i * 4; w[2 * i] = (now + 4 * v.getInt16(o, true)) >>> 0; w[2 * i + 1] = 0x8000 | (v.getUint8(o + 2) & 31) << 8 | v.getUint8(o + 3); }
  stat.snes += n;
  if (hears) sidCmd({ cmd: 'streamWrites', now, w });
  return true;
}

// The byte stream: log text, with packets in between
let buf = new Uint8Array(0);
const text = new TextDecoder('latin1');   // byte for byte: anything above 0x7F marks the line as noise
function onBytes(chunk) {
  if (!LIVE) askLoan();
  stat.bytes += chunk.length;
  const b = new Uint8Array(buf.length + chunk.length);
  b.set(buf); b.set(chunk, buf.length);
  let i = 0, textFrom = 0;
  const flushText = to => { if (to > textFrom) logAdd(text.decode(b.subarray(textFrom, to))); textFrom = to; };
  // Unescape the body from j: 0xFD n stands for 0xFD + n. null: not all here yet; -1: broken
  let at;
  const next = () => {
    if (at >= b.length) return null;
    const c = b[at++];
    if (c < 0xFD) return c;
    if (c !== 0xFD) return -1;   // 0xFE, 0xFF: never inside a packet
    if (at >= b.length) return null;
    const d = b[at++];
    return d <= 2 ? 0xFD + d : -1;
  };
  outer: while (i < b.length) {
    if (b[i] !== 0xFE) { i++; continue; }
    flushText(i);
    if (b.length - i < 3) break;   // the header isn't all here yet
    const type = String.fromCharCode(b[i + 2]);
    if (b[i + 1] !== 0x56 || !'FSNR'.includes(type)) { stat.bad++; textFrom = ++i; continue; }
    at = i + 3;
    const lo = next(), hi = lo === null || lo < 0 ? lo : next();
    if (lo === null || hi === null) break;
    const len = lo | hi << 8;
    if (lo < 0 || hi < 0 || len > 40000) { stat.bad++; textFrom = ++i; continue; }
    const p = new Uint8Array(len);
    let sum = 0;
    for (let k = 0; k < len; k++) {
      const c = next();
      if (c === null) break outer;
      if (c < 0) { stat.bad++; textFrom = ++i; continue outer; }
      p[k] = c; sum += c;
    }
    const s = next();
    if (s === null) break;
    if (s !== (sum & 255)) { stat.bad++; textFrom = ++i; continue; }
    const v = new DataView(p.buffer);
    const ok = type === 'F' ? onFrame(v, len) : type === 'S' ? onSid(v, len) : type === 'N' ? onSnes(v, len)
      : (sidCmd({ cmd: 'streamReset' }), true);
    if (!ok) stat.bad++;
    if (lineBad) { line = ''; lineBad = false; }   // a packet is never inside a log line: a dropped line ends here
    i = at; textFrom = i;
  }
  if (i >= b.length) flushText(b.length);
  buf = b.slice(textFrom);
}

// ---------------------------------------------------------------------------
// Web Serial
// ---------------------------------------------------------------------------
const port = { p: null, reader: null, writer: null };
const enc = new TextEncoder();
const send = data => port.writer && port.writer.write(typeof data === 'string' ? enc.encode(data) : data).catch(() => {});
let wanted = null;   // the port picked: after a restart of the Pico it comes back, and we open it again
async function connect() {
  if (port.p) { wanted = null; await disconnect(); return; }
  startAudio().catch(() => {});   // the click allows the sound to start
  let p;
  try { p = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x2E8A }] }); }   // Raspberry Pi
  catch (err) { return; }   // no port picked
  wanted = p;
  openPort(p);
}
// A tool on this Mac that needs the port (make monitor: firmware/controller/tools/port_loan.py) answers here
// while it runs, else nobody does. The answer ends when the tool does, however that ends: then we take the port again
const LENDER = 'http://127.0.0.1:8764/';
let lent = false, asked = 0;
async function loan() {
  if (lent) return true;
  let rd;
  try {
    rd = (await fetch(LENDER, { cache: 'no-store' })).body.getReader();
    await rd.read();
  } catch (err) { return false; }
  if (lent) { rd.cancel(); return true; }
  lent = true;
  if (port.p) await disconnect();
  note('the port is lent to a tool (make monitor ...): back when it is done');
  try { while (!(await rd.read()).done); } catch (err) {}
  await new Promise(r => setTimeout(r, 300));
  lent = false;
  if (wanted && !port.p) openPort(wanted);
  return true;
}
// Once a second: from the data that comes, as Chrome slows the timers of a page in the background; and a timer
function askLoan() {
  if (!port.p || lent || performance.now() - asked < 1000) return;
  asked = performance.now();
  loan();
}
async function openPort(p) {
  if (await loan()) return;   // it opens the port afterwards
  try { await p.open({ baudRate: 115200, bufferSize: 1 << 16 }); }
  catch (err) { note('could not open the port (make monitor still running?): ' + err.message); return; }
  try { await p.setSignals({ dataTerminalReady: true }); } catch (err) {}   // the Pico sends only while DTR is set
  port.p = p; port.writer = p.writable.getWriter();
  line = ''; lineBad = true;   // joined in the middle: the first line's start is unknown
  connectBtn.textContent = 'Disconnect'; connectBtn.classList.add('on');
  note('connected');
  send(new Uint8Array([0x02]));   // viewer on
  readLoop(p);
}
async function readLoop(p) {
  while (port.p === p && p.readable) {
    port.reader = p.readable.getReader();
    try {
      for (;;) { const { value, done } = await port.reader.read(); if (done) break; onBytes(value); }
    } catch (err) { if (port.p === p) note('read: ' + err.message); }
    finally { port.reader.releaseLock(); port.reader = null; }
    if (port.p === p && !p.readable) break;
  }
  if (port.p === p) closed();
}
async function disconnect() {
  const p = port.p;
  if (!p) return;
  try { await port.writer.write(new Uint8Array([0x03])); } catch (err) {}   // viewer off
  port.p = null;
  try { if (port.reader) await port.reader.cancel(); } catch (err) {}
  try { port.writer.releaseLock(); } catch (err) {}
  try { await p.close(); } catch (err) {}
  closed();
}
function closed() {
  port.p = null; port.writer = null; frame = null; pic.q = []; pic.lastT = undefined; buf = new Uint8Array(0);
  sidCmd({ cmd: 'stop' });
  connectBtn.textContent = 'Connect to the Pico'; connectBtn.classList.remove('on');
  note('disconnected');
}
// pico.html?live: no Pico, but a program on this Mac that sends the same packets, from the server the page came
// from (tools/mario-kart/play.js). It plays its own sound, has its own keys, and uses the scope's whole 10 x 8 cm
const LIVE = new URLSearchParams(location.search).has('live');
async function fromServer() {
  connectBtn.hidden = soundBtn.hidden = true;
  for (;;) {
    try {
      const rd = (await fetch('/live')).body.getReader();
      port.p = 'live';
      for (;;) { const { value, done } = await rd.read(); if (done) break; onBytes(value); }
    } catch (err) {}
    if (port.p) closed();
    await new Promise(r => setTimeout(r, 1000));
  }
}
if (LIVE) fromServer();
else if (!navigator.serial) { $('noSerial').hidden = false; connectBtn.disabled = true; }
else {
  navigator.serial.addEventListener('disconnect', e => { if (e.target === port.p) { port.p = null; closed(); note('the Pico went away (a restart?): waiting for it'); } });
  navigator.serial.addEventListener('connect', e => { if (!wanted || port.p || e.target.getInfo().usbVendorId !== 0x2E8A) return; wanted = e.target; if (!lent) setTimeout(() => openPort(e.target), 300); });
  setInterval(askLoan, 1000);
}
connectBtn.onclick = connect;
addEventListener('pagehide', () => { if (port.writer) port.writer.write(new Uint8Array([0x03])).catch(() => {}); });

// Keys to the Pico, as a terminal sends them
const KEYS = { ArrowUp: '\x1b[A', ArrowDown: '\x1b[B', ArrowRight: '\x1b[C', ArrowLeft: '\x1b[D', Enter: '\r', Backspace: '\x7f', Tab: '\t' };
addEventListener('keydown', e => {
  if (e.metaKey || e.ctrlKey || e.target.tagName === 'SELECT' || e.target.tagName === 'INPUT') return;   // copy, reload, the controls
  // Option types characters on a Mac (German layout: @ is Option+L): those go, Option with other keys doesn't
  const k = e.altKey ? (e.key.length === 1 ? e.key : null) : KEYS[e.key] || (e.key.length === 1 ? e.key : null);
  if (!k) return;
  e.preventDefault();
  if (port.p) send(k);
});

// ---------------------------------------------------------------------------
// Drawing: the latest list, as the main simulator draws a frame in real time
// ---------------------------------------------------------------------------
let lastT = performance.now(), statT = 0;
function draw(now) {
  const dt = Math.min(.1, (now - lastT) / 1000); lastT = now;
  imp.quad = S.quad * Math.PI / 180; imp.dxy = S.dxy * Math.PI / 180;
  imp.h3 = Math.pow(10, S.h3db / 20); imp.beta = S.blank * Math.PI / 180; imp.leak = S.leak;
  segCount = 0;
  frameNow(now, dt);
  const decay = Math.exp(-dt / S.persist), G = S.bright * .033 * view.spot * (S.focus * view.spot / 250);
  if (frame) {
    const scale = (1 - decay) / frame.frameS;
    let prev = null;
    for (const it of frame.items) {
      it.n = orbitSegments(it);   // ~4 px per step
      emitOrbit(it, it.orbits * scale);
      emitJump(prev, it, scale); prev = it;
    }
  }
  render(decay, G, null);
  logFlush();
  if (now - statT >= 1000) {
    const s = (now - statT) / 1000;
    statsEl.textContent = port.p
      ? `${(stat.frames / s).toFixed(0)} frames/s · ${frame ? frame.items.length : 0} shapes, ${frame ? frame.orbits : 0} orbits · ` +
        `${(stat.sid / s).toFixed(0)} SID writes/s · ${stat.snes ? (stat.snes / s).toFixed(0) + ' to the SNES chip/s · ' : ''}${(stat.bytes / s / 1024).toFixed(0)} KB/s` +
        (!soundLagMs() ? '' : frame && frame.tunes ? ` · picture held back ${Math.round(pic.delay)} ms to the sound`
          : ` · sound ${Math.round(soundLagMs())} ms after the picture`) +
        (stat.bad ? ` · ${stat.bad} bad packets` : '')
      : 'not connected';
    stat.frames = stat.bytes = stat.sid = stat.snes = 0;
    statT = now;
  }
  requestAnimationFrame(draw);
}
syncSound();
layout();
requestAnimationFrame(draw);
