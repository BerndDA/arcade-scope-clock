// Clock faces, test pattern and the Sound scene: drawn by the firmware's code
// (firmware/common/scope/clock.c and sound.c, as WebAssembly), fed from here.
'use strict';

const sceneTime = d => [d.getFullYear(), d.getMonth() + 1, d.getDate(), d.getDay(), d.getHours(), d.getMinutes(),
  d.getSeconds(), d.getMilliseconds() / 1000];
function sceneDigital(dl, d) { dl.scene('digital', ...sceneTime(d), S.h12 ? 1 : 0); }
function sceneAnalog(dl, d) { dl.scene('analog', ...sceneTime(d)); }
function sceneCrazy(dl, d, dt, i) { dl.scene('crazy', ...sceneTime(d), dt, i.left ? 1 : 0, i.right ? 1 : 0, i.fire ? 1 : 0); }   // the clock that is never left alone (firmware/common/crazy)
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
