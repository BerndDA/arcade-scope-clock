// Clock faces, test pattern and the Sound scene: drawn by the firmware's code
// (firmware/common/scope/clock.c and sound.c, as WebAssembly), fed from here.
'use strict';

const sceneTime = d => [d.getFullYear(), d.getMonth() + 1, d.getDate(), d.getDay(), d.getHours(), d.getMinutes(),
  d.getSeconds(), d.getMilliseconds() / 1000];
function sceneDigital(dl, d) { dl.scene('digital', ...sceneTime(d), S.h12 ? 1 : 0); }
function sceneAnalog(dl, d) { dl.scene('analog', ...sceneTime(d)); }
// The clock that is never left alone (firmware/common/crazy). Acts dropped on the page (.lua) come in as the server's do on the clock
const acts = { files: [], error: '' };
function sceneCrazy(dl, d, dt, i) {
  SW.crazy_files(acts.files.length);
  const want = SW.crazy_file_wanted();
  if (want >= 0) {
    const f = acts.files[want];
    scopeText(f.name);
    new Uint8Array(SW.memory.buffer, SW.crazy_text(), f.text.length).set(f.text);
    SW.crazy_file(f.text.length);
  }
  dl.scene('crazy', ...sceneTime(d), dt, i.left ? 1 : 0, i.right ? 1 : 0, i.fire ? 1 : 0);
  const error = wasmString(SW.crazy_act_error());
  if (error !== acts.error) {
    acts.error = error;
    if (error) console.warn(`${wasmString(SW.crazy_act_name())}: ${error}`);
    document.getElementById('crazyerror').textContent = error && `${wasmString(SW.crazy_act_name())}, ${error}`;
  }
}
async function loadActs(files) {   // the last one dropped plays now; a name again: the new text
  let last = -1;
  for (const file of files) {
    const text = new Uint8Array(await file.arrayBuffer());
    if (!text.length || text.length > SW.crazy_text_max()) { console.warn(`${file.name}: empty or too long`); continue; }
    last = acts.files.findIndex(f => f.name === file.name);
    if (last < 0) last = acts.files.length;
    acts.files[last] = { name: file.name, text };
  }
  if (last < 0) return;
  setScene('crazy');
  SW.crazy_files(acts.files.length);
  SW.crazy_play_file(last);
}
function sceneTest(dl) { dl.scene('test'); }
function sceneTilt(dl) { dl.scene('tilt', simClock); }   // tilted ellipses (firmware/common/scope/tilt.c)
function sceneSpiral(dl) { dl.scene('spiral', simClock, 10); }   // a spiral of quarter ellipses (spiral.c), 10 turns as @spiral starts

// ---- Sound: only what the firmware knows (SID registers it wrote + envelope model, see sid-worklet.js)
function sceneSound(dl, dt) {
  const v = audio.viz, info = audio.info || {}, on = !!(audio.on && v);
  const mode = info.mode === 'tune' ? 2 : v && v.mode === 'driver' ? 1 : 0;
  SW.snd_state(on ? 1 : 0, mode, S.chip === '8580' ? 1 : 0);
  if (!on) { scopeText(S.sound ? 'CLICK TO START SOUND' : 'PRESS ENABLE SOUND'); SW.snd_text(2); }
  else {
    new Uint8Array(SW.memory.buffer, SW.snd_regs(), 25).set(Array.from(v.regs).slice(0, 25));
    for (let i = 0; i < 3; i++) SW.snd_env(i, v.env[i]);
    if (mode === 2) { scopeText(info.name || ''); SW.snd_text(0); scopeText(info.author || ''); SW.snd_text(1); }
    if (v.digi) {
      const n = Math.min(256, v.digi.length);
      new Uint8Array(SW.memory.buffer, SW.snd_digi_buf(), n).set(v.digi.subarray(0, n));
      SW.snd_digi(n, v.digiRate);
    }
  }
  dl.scene('sound', dt);
}
