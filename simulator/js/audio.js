// Sound: starts the SID worklet, talks to it, plays the chimes
'use strict';

// ---------------------------------------------------------------------------
// Audio: the SID worklet
// ---------------------------------------------------------------------------
const audio = { ctx: null, node: null, on: false, viz: null, info: null, sentVol: -1, sentChip: '' };
const sidInfo = document.getElementById('sidInfo'), sndOn = document.getElementById('sndOn');
function syncSnd() {
  sndOn.classList.toggle('on', audio.on);
  sndOn.textContent = audio.on ? 'Sound on (click to mute)' : S.sound ? 'Sound: click anywhere to start' : 'Enable sound';
}
async function ensureAudio() {
  try {
    if (!audio.ctx) {
      const ctx = new AudioContext();
      if (!ctx.audioWorklet) throw new Error('this browser has no AudioWorklet');
      let node;
      try {
        await addSidWorklet(ctx);
        node = new AudioWorkletNode(ctx, 'sid-player', { numberOfInputs: 0, outputChannelCount: [2] });
        node.port.onmessage = e => onAudioMsg(e.data);
      } catch (err) {
        node = mainThreadSid(ctx);   // no worklets: the same code on the main thread
      }
      node.connect(ctx.destination);
      // The C64 emulator (firmware/common/c64, as WebAssembly) travels as base64 in js/c64-wasm.js:
      // that needs no fetch, so it works from file:// too
      const bin = atob(C64_WASM), bytes = new Uint8Array(bin.length);
      for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
      node.port.postMessage({ cmd: 'wasm', bytes: bytes.buffer }, [bytes.buffer]);
      ctx.onstatechange = () => { audio.on = ctx.state === 'running'; syncSnd(); };
      Object.assign(audio, { ctx, node, sentVol: -1, sentChip: '' });
    }
    audio.on = audio.ctx.state === 'running'; syncSnd();
    if (audio.ctx.state !== 'running') audio.ctx.resume().catch(() => {});
    return true;
  } catch (err) { sidInfo.textContent = 'Sound failed: ' + err.message; return false; }
}
function mainThreadSid(ctx) {
  let Proc;
  class Shim { constructor() { this.port = { postMessage: m => onAudioMsg(m), onmessage: null }; } }
  sidWorklet(ctx.sampleRate, Shim, (n, c) => { Proc = c; });   // from js/sid-worklet.js
  const proc = new Proc(), sp = ctx.createScriptProcessor(1024, 0, 2);
  sp.onaudioprocess = e => {
    const L = e.outputBuffer.getChannelData(0), R = e.outputBuffer.getChannelData(1);
    for (let o = 0; o < L.length; o += 128) proc.process([], [[L.subarray(o, o + 128), R.subarray(o, o + 128)]]);
  };
  sp.port = { postMessage: m => proc.port.onmessage({ data: m }) };   // transfer lists are not needed here
  return sp;
}
const sidCmd = (m, transfer) => audio.node && audio.node.port.postMessage(m, transfer || []);
function onAudioMsg(m) {
  if (m.type === 'viz') audio.viz = m;
  else if (m.type === 'diag') {
    const el = document.getElementById('sidDiag');
    el.hidden = !m.notes.length;
    el.innerHTML = m.notes.length ? '<b>Problems found:</b><br>' + m.notes.map(t => '· ' + t.replace(/&/g, '&amp;').replace(/</g, '&lt;')).join('<br>') : '';
  }
  else if (m.type === 'error') { sidInfo.textContent = 'Could not play: ' + m.msg; document.getElementById('sidDiag').hidden = true; }
  else if (m.type === 'info') {
    audio.info = m;
    if (m.model && String(m.model) !== S.chip) { S.chip = String(m.model); audio.sentChip = S.chip; syncChip(); }
    document.getElementById('subtune').hidden = !(m.mode === 'tune' && m.songs > 1);
    sidInfo.textContent = m.mode === 'tune'
      ? `${m.name} · ${m.author}${m.released ? ' · ' + m.released : ''} · song ${m.song} of ${m.songs} · play rate ${m.hz.toFixed(1)} Hz${m.rsid ? ' · RSID, best effort' : ''}`
      : m.mode === 'driver' ? 'Clock sound driver: register writes at 50 Hz, as the firmware would do them.'
      : m.mode === 'stream' ? 'The C64 game\'s own SID writes.' : 'Stopped.';
  }
}
sndOn.onclick = async () => {
  if (audio.on) { audio.ctx.suspend(); S.sound = false; syncSnd(); saveHash(); return; }
  S.sound = true; saveHash();
  await ensureAudio();
};
// Sound was on when the link was saved: browsers only allow audio after a click or key press, so start at the first one
if (S.sound) {
  ensureAudio();
  syncSnd();
  const start = e => {
    if (e.target === sndOn) return;   // the button handles its own click
    if (audio.ctx && audio.ctx.state !== 'running') audio.ctx.resume();
    removeEventListener('pointerdown', start, true); removeEventListener('keydown', start, true);
  };
  addEventListener('pointerdown', start, true); addEventListener('keydown', start, true);
}
const hour12 = d => d.getHours() % 12 || 12;
document.querySelectorAll('[data-snd]').forEach(b => b.onclick = async () => {
  S.sound = true;
  if (!await ensureAudio()) return;
  const k = b.dataset.snd;
  if (k === 'demo') { setScene('sound'); sidCmd({ cmd: 'demo' }); }
  else if (k === 'stop') sidCmd({ cmd: 'stop' });
  else sidCmd({ cmd: 'chime', kind: k, hour: hour12(new Date()) });
});
async function loadSid(file) {
  if (!file) return;
  S.sound = true;
  if (!await ensureAudio()) return;
  const buf = await file.arrayBuffer();
  setScene('sound');   // first: a C64 game stops its sound then
  sidCmd({ cmd: 'load', data: buf }, [buf]);
}
document.getElementById('sidfile').onchange = e => { loadSid(e.target.files[0]); e.target.value = ''; };
addEventListener('dragover', e => e.preventDefault());
addEventListener('drop', e => {   // .lua acts for the crazy clock, a .sid file, a comics.bin (make comics) for COMICS, a .d64 for BUBBLE BOBBLE in its scene, else GIANA SISTERS
  e.preventDefault();
  const f = e.dataTransfer.files[0], lua = [...e.dataTransfer.files].filter(f => /\.lua$/i.test(f.name));
  if (lua.length) loadActs(lua);
  else if (f && /\.bin$/i.test(f.name)) loadComics(f); else if (f && /\.d64$/i.test(f.name)) (S.scene === 'bubble' ? bubble : giana).load(f); else loadSid(f);
});
document.getElementById('songPrev').onclick = () => audio.info && sidCmd({ cmd: 'song', n: audio.info.song - 1 });
document.getElementById('songNext').onclick = () => audio.info && sidCmd({ cmd: 'song', n: audio.info.song + 1 });
let lastChime = -1, tuneOn = -1;   // tuneOn: which music plays, -1: none
function audioFrame() {
  if (!audio.node) return;
  // Beam Runner's music, the level's, while a game runs (not in attract mode, not over a loaded .sid tune)
  const wantMusic = audio.on && S.music && S.scene === 'runner' && runner.state !== 'attract' && runner.state !== 'over' &&
    !(audio.info && audio.info.mode === 'tune');
  const tune = wantMusic ? runner.tune : -1;
  if (tune !== tuneOn) { tuneOn = tune; sidCmd({ cmd: 'music', on: wantMusic, tune }); }
  if (S.vol !== audio.sentVol) { sidCmd({ cmd: 'volume', v: S.vol }); audio.sentVol = S.vol; }
  if (S.chip !== audio.sentChip) { sidCmd({ cmd: 'model', model: +S.chip }); audio.sentChip = S.chip; }
  const d = new Date(), m = d.getMinutes();
  if (S.chimeQ && audio.on && !giana.playing && !bubble.playing && S.scene !== 'trailer' && m % 15 === 0 && d.getSeconds() === 0 && !(audio.info && audio.info.mode === 'tune')) {
    const key = d.getHours() * 60 + m;
    if (key !== lastChime) { lastChime = key; sidCmd({ cmd: 'chime', kind: m === 0 ? 'hour' : m === 15 ? 'q1' : m === 30 ? 'q2' : 'q3', hour: hour12(d) }); }
  }
}
