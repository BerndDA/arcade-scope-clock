// kart.html: Super Mario Kart from the user's own ROM, on the firmware's SNES, as strokes and SID writes
// (wasm/kart-glue.c, js/kart-wasm.js), drawn by the simulator's renderer and played by its SID. The ROM stays in the page.
'use strict';

const S = { display: 'scope', phos: 'green', vol: .7, chip: '8580', bright: .28, focus: .8, bloom: .19, persist: .025 };
const S_DEFAULTS = { ...S };
for (const [k, v] of new URLSearchParams(location.hash.slice(1))) if (k in S && v !== '') S[k] = typeof S[k] === 'number' ? +v : v;
if (S.display !== 'scope' && !(S.display in TUBES)) S.display = 'scope';
function saveHash() {   // what differs from the defaults, as in index.html
  const q = new URLSearchParams();
  for (const k of Object.keys(S)) if (S[k] !== S_DEFAULTS[k]) q.set(k, S[k]);
  history.replaceState(null, '', q.size ? '#' + q : location.pathname + location.search);
}
const $ = id => document.getElementById(id);
const say = s => { $('say').textContent = s; };
view.zoom = 1.5625;   // the scope's V/div: the race fills its 10 x 8 divisions, as on the clock

// ---------------------------------------------------------------------------
// This browser's memory: the best times always, the ROM if wanted. Bytes as base64; without it the game runs all the same
// ---------------------------------------------------------------------------
const store = {
  get(k) { try { const s = localStorage.getItem('kart.' + k); return s ? Uint8Array.from(atob(s), c => c.charCodeAt(0)) : null; } catch (err) { return null; } },
  set(k, b) {
    let s = '';
    for (let i = 0; i < b.length; i += 8192) s += String.fromCharCode(...b.subarray(i, i + 8192));
    try { localStorage.setItem('kart.' + k, btoa(s)); return true; } catch (err) { return false; }
  },
  del(k) { try { localStorage.removeItem('kart.' + k); } catch (err) {} },
};

// ---------------------------------------------------------------------------
// Sound: the simulator's SID worklet, in its stream mode (as js/pico.js)
// ---------------------------------------------------------------------------
const audio = { ctx: null, node: null, starting: null };
const sidCmd = m => audio.node && audio.node.port.postMessage(m);
const soundOn = () => !!audio.node && audio.ctx.state === 'running';
function syncSound() { $('sound').classList.toggle('on', soundOn()); $('sound').textContent = soundOn() ? 'Sound on' : 'Sound off'; }
async function makeAudio() {
  const ctx = audio.ctx = new AudioContext();
  let node;
  try {
    await ctx.audioWorklet.addModule('js/sid-worklet.js');
    node = new AudioWorkletNode(ctx, 'sid-player', { numberOfInputs: 0, outputChannelCount: [2] });
  } catch (err) {   // file:// pages may not load worklets: the same code on the main thread
    let Proc;
    class Shim { constructor() { this.port = { postMessage() {}, onmessage: null }; } }
    sidWorklet(ctx.sampleRate, Shim, (n, c) => { Proc = c; });
    const proc = new Proc();
    node = ctx.createScriptProcessor(1024, 0, 2);
    node.onaudioprocess = e => {
      const L = e.outputBuffer.getChannelData(0), R = e.outputBuffer.getChannelData(1);
      for (let o = 0; o < L.length; o += 128) proc.process([], [[L.subarray(o, o + 128), R.subarray(o, o + 128)]]);
    };
    node.port = { postMessage: m => proc.port.onmessage({ data: m }) };
  }
  node.connect(ctx.destination);
  ctx.onstatechange = syncSound;
  audio.node = node;
  sidCmd({ cmd: 'volume', v: S.vol }); sidCmd({ cmd: 'model', model: +S.chip });
}
async function startAudio() {
  audio.muted = false;
  await (audio.starting ||= makeAudio());
  if (audio.ctx.state !== 'running') await audio.ctx.resume();
  syncSound();
}
// A browser starts sound only on a click or a key
const wake = () => { if (game.on && !audio.muted && !soundOn()) startAudio().catch(() => {}); };
$('sound').onclick = () => { if (soundOn()) { audio.muted = true; audio.ctx.suspend(); } else startAudio().catch(err => say('No sound: ' + err.message)); };

// ---------------------------------------------------------------------------
// The game
// ---------------------------------------------------------------------------
const FRAME_US = 16639, FRAME_MS = FRAME_US / 1000;   // 60.0988 a second
const game = { W: null, on: false, loading: false, items: null, orbits: 0, due: 0, streams: false, acc: 0, avg: FRAME_MS, frames: 0, writes: 0, saved: null, n: 0 };
const ready = (async () => {
  const bin = atob(KART_WASM), bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  game.W = (await WebAssembly.instantiate(bytes, {})).instance.exports;
  await scopeReady;
})();
const mem = (p, n) => new Uint8Array(game.W.memory.buffer, p, n);

function romOf(b) {   // the ROM without a copier's header; or why not
  if (b.length % 1024 === 512) b = b.subarray(512);
  const name = String.fromCharCode(...b.subarray(0xFFC0, 0xFFD5));
  if (b.length !== 0x80000 || !name.startsWith('SUPER MARIO KART')) return "This isn't Super Mario Kart: a file of 512 KB, not zipped, is needed.";
  return b[0xFFD9] === 1 ? b : 'This is the Japanese or the European version: only the American one (USA) works.';
}
async function load(bytes) {
  if (game.loading) return;
  const rom = romOf(bytes);
  if (typeof rom === 'string') { say(rom); return; }
  game.loading = true;
  $('load').disabled = $('reset').disabled = true;
  stop();
  say('');
  try {
    await ready;
    const W = game.W;
    mem(W.rom_buf(), rom.length).set(rom);
    for (let k = 0; k < W.tracks(); k++) {   // a twentieth of a second each
      title(`TRACK ${k + 1} OF ${W.tracks()}`);
      await new Promise(r => setTimeout(r));
      if (!W.trace(k)) throw new Error('its tracks were not found. A changed version?');
    }
    powerOn();
    keepRom();
  } catch (err) { say('The game did not start: ' + err.message); title('LOAD YOUR ROM'); }
  game.loading = false;
  $('load').disabled = false; $('reset').disabled = !game.on;
}
// The box: the ROM kept in this browser, or removed from it. The best times stay
function keepRom() {
  if (!$('keep').checked) store.del('rom');
  else if (game.on && !store.set('rom', mem(game.W.rom_buf(), game.W.rom_size()))) {
    $('keep').checked = false;
    say('This browser did not keep the ROM (no room, or not allowed). The game runs all the same.');
  }
}
function powerOn() {
  const W = game.W, sram = store.get('times');
  hush();
  W.power_on();
  if (sram && sram.length === 2048) mem(W.sram_buf(), 2048).set(sram);
  game.saved = mem(W.sram_buf(), 2048).slice();
  game.on = true; game.acc = 0; game.n = 0;
}
function stop() { hush(); game.on = false; }
// The SID silent; written to anew when the game goes on
function hush() { if (game.streams) { game.W.frame_hush(); game.streams = false; sidCmd({ cmd: 'stop' }); } }

function saveTimes() {
  if (!game.on) return;
  const now = mem(game.W.sram_buf(), 2048);
  if (now.every((v, i) => v === game.saved[i])) return;
  game.saved = now.slice();
  store.set('times', game.saved);
}

function step(now) {   // one frame of the game
  const W = game.W, sound = soundOn();
  if (!sound) hush();
  // Its sound is due 20 ms from now; gently led there, as the display's 60 Hz aren't the game's
  const at = Math.round((now + 20) * 1000);
  game.due += game.period * 1000;
  if (Math.abs(at - game.due) > 60000) game.due = at; else game.due += (at - game.due) * .02;
  W.frame(buttons(), Math.round(game.due) >>> 0, sound ? 1 : 0);
  game.frames++;
  if (sound) {
    game.streams = true;
    const n = W.sid_count();
    if (n) sidCmd({ cmd: 'streamWrites', now: Math.round(now * 1000) >>> 0, clock: 1e6, w: Array.from(new Uint32Array(W.memory.buffer, W.sid_writes(), 2 * n)) });
    game.writes += n;
  }
  if (++game.n % 30 === 0) saveTimes();
}
function show(f, W) {   // the strokes for the renderer
  const dl = new DisplayList();
  dl.run(f, 1, W);
  cosFilter(dl.items);
  game.items = dl.items;
  game.orbits = dl.items.reduce((n, it) => n + it.orbits, 0);
}
function title(line) { if (SW) show(() => { scopeText('KART'); SW.dl_text(0, .15, .2); scopeText(line); SW.dl_text(0, -.25, .08); }); }

// ---------------------------------------------------------------------------
// Keys and gamepads: the SNES pad's buttons from bit 15 down: B Y Select Start up down left right A X L R
// ---------------------------------------------------------------------------
const bit = i => 0x8000 >> i;
const KEYS = { KeyX: 0, KeyY: 1, KeyZ: 1, Backspace: 2, Enter: 3, ArrowUp: 4, ArrowDown: 5, ArrowLeft: 6, ArrowRight: 7, KeyC: 8, KeyS: 9, KeyA: 10, Space: 11 };
const PAD = [0, 8, 1, 9, 10, 11, 10, 11, 2, 3, , , 4, 5, 6, 7];   // the standard gamepad's buttons, by their places
const down = new Set();
function buttons() {
  let b = 0;
  for (const c of down) b |= bit(KEYS[c]);
  for (const p of navigator.getGamepads ? navigator.getGamepads() : []) {
    if (!p || p.mapping !== 'standard') continue;
    p.buttons.forEach((k, i) => { if (k.pressed && PAD[i] !== undefined) b |= bit(PAD[i]); });
    const [x, y] = p.axes;
    b |= (y < -.5 ? bit(4) : 0) | (y > .5 ? bit(5) : 0) | (x < -.35 ? bit(6) : 0) | (x > .35 ? bit(7) : 0);
  }
  return b;
}
addEventListener('keydown', e => {
  if (!(e.code in KEYS) || e.metaKey || e.ctrlKey || e.altKey || !game.on) return;
  e.preventDefault();
  down.add(e.code);
  wake();
});
addEventListener('keyup', e => down.delete(e.code));
addEventListener('blur', () => down.clear());

// ---------------------------------------------------------------------------
// The controls. After a click the keys belong to the game again
// ---------------------------------------------------------------------------
for (const [id, after] of [['vol', () => sidCmd({ cmd: 'volume', v: S.vol })], ['bright'], ['bloom'], ['display', () => layout()], ['phos', () => layout()], ['chip', () => sidCmd({ cmd: 'model', model: +S.chip })]]) {
  const el = $(id), number = typeof S[id] === 'number';
  el.value = S[id];
  el.oninput = () => { S[id] = number ? +el.value : el.value; if (after) after(); if (id === 'display' && !game.on && !game.loading) title('LOAD YOUR ROM'); saveHash(); };
  el.onchange = () => el.blur();
}
document.querySelectorAll('button').forEach(b => b.addEventListener('click', () => b.blur()));
async function take(file) { if (!file) return; startAudio().catch(() => {}); load(new Uint8Array(await file.arrayBuffer())); }
$('load').onclick = () => $('file').click();
$('file').onchange = e => { take(e.target.files[0]); e.target.value = ''; };
$('reset').onclick = powerOn;
$('keep').onchange = e => { e.target.blur(); say(''); keepRom(); };
addEventListener('dragover', e => { e.preventDefault(); $('drop').classList.add('over'); });
addEventListener('dragleave', () => $('drop').classList.remove('over'));
addEventListener('drop', e => { e.preventDefault(); $('drop').classList.remove('over'); take(e.dataTransfer.files[0]); });
document.addEventListener('visibilitychange', () => { if (document.hidden && game.on) { saveTimes(); hush(); down.clear(); } });
addEventListener('pagehide', saveTimes);

// ---------------------------------------------------------------------------
// The loop. On a 60 Hz display a frame of the game each time it is refreshed (nothing stutters, 0.2 % slower), else by the clock
// ---------------------------------------------------------------------------
let lastT = performance.now(), statT = lastT;
game.period = FRAME_MS;
function draw(now) {
  const ms = Math.min(100, now - lastT); lastT = now;
  if (game.on) {
    if (ms < 40) game.avg += (ms - game.avg) * .02;
    const locked = Math.abs(game.avg - FRAME_MS) < .3;
    game.period = locked ? game.avg : FRAME_MS;
    game.acc += ms;
    let n = Math.floor(game.acc / game.period + (locked ? .5 : 0));
    game.acc -= n * game.period;
    if (n > 3) { n = 3; game.acc = 0; }
    try {
      for (let i = 0; i < n; i++) step(now + (i - n + 1) * game.period);
      if (n) show(() => game.W.draw(), game.W);
    } catch (err) { game.on = false; $('reset').disabled = false; say('The game stopped: ' + err.message); }
  }
  segCount = 0;
  const decay = Math.exp(-ms / 1000 / S.persist), G = S.bright * .033 * view.spot * (S.focus * view.spot / 250);
  if (game.items) {
    const scale = (1 - decay) / Math.max(FRAME_MS / 1000, game.orbits * ORBIT_S);
    for (const it of game.items) { it.n = orbitSegments(it); emitOrbit(it, it.orbits * scale); }
  }
  render(decay, G, null);
  if (now - statT >= 1000) {
    const s = (now - statT) / 1000;
    $('stats').textContent = game.on ? `${(game.frames / s).toFixed(0)} frames/s · ${game.items.length} strokes, ${game.orbits} orbits · ${(game.writes / s).toFixed(0)} SID writes/s` : '';
    game.frames = game.writes = 0; statT = now;
  }
  requestAnimationFrame(draw);
}
syncSound();
layout();
ready.then(() => {
  const rom = store.get('rom');
  $('keep').checked = !!rom;
  if (rom) load(rom); else if (!game.loading) title('LOAD YOUR ROM');
}, err => say('This browser cannot run it: ' + err.message));
requestAnimationFrame(draw);
