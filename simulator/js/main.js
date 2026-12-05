// Input, frame building and the main loop
'use strict';

addEventListener('keydown', e => {
  if ((S.scene === 'game' || S.scene === 'runner' || S.scene === 'diver') && ['ArrowLeft', 'ArrowRight', 'ArrowUp', ' ', 'a', 'd', 'w'].includes(e.key)) e.preventDefault();
  if (e.target.tagName !== 'SELECT') keys.add(e.key.toLowerCase());
});
addEventListener('keyup', e => keys.delete(e.key.toLowerCase()));
addEventListener('blur', () => keys.clear());
function readInput() {
  let left = keys.has('arrowleft') || keys.has('a'), right = keys.has('arrowright') || keys.has('d');
  let fire = keys.has(' ') || keys.has('arrowup') || keys.has('w') || keys.has('enter');
  for (const gp of (navigator.getGamepads ? navigator.getGamepads() : [])) {
    if (!gp) continue;
    const ax = gp.axes[0] || 0, b = i => gp.buttons[i] && gp.buttons[i].pressed;
    left ||= ax < -.4 || b(14); right ||= ax > .4 || b(15); fire ||= b(0) || b(1) || b(7);
  }
  return { left, right, fire };
}

// ---------------------------------------------------------------------------
// Frame building: what the firmware would put in the display list this frame
// ---------------------------------------------------------------------------
let simClock = 0;
function buildFrame(dt) {
  simClock += dt;
  const t = Date.now() / 1000;
  const ox = S.drift ? .03 * Math.sin(t / 97) : 0, oy = S.drift ? .03 * Math.sin(t / 131 + 1) : 0;
  const dl = new DisplayList(ox, oy);
  const now = new Date();
  if (S.scene === 'digital') sceneDigital(dl, now);
  else if (S.scene === 'analog') sceneAnalog(dl, now);
  else if (S.scene === 'test') sceneTest(dl);
  else if (S.scene === 'sound') sceneSound(dl, Math.min(dt, .1));
  else if (S.scene === 'font') sceneFont(dl, Math.min(dt, .1));
  else if (S.scene === 'diver') { diver.update(Math.min(dt, .05), readInput()); diver.draw(dl); }
  else if (S.scene === 'runner') { runner.update(Math.min(dt, .05), readInput()); runner.draw(dl); }
  else { game.update(Math.min(dt, .05), readInput()); game.draw(dl); }
  if (game.events.length) {
    if (audio.on && S.gameSnd && !(audio.info && audio.info.mode === 'tune')) for (const e of game.events) sidCmd({ cmd: 'sfx', name: e });
    game.events.length = 0;
  }
  let orbits = 0;
  for (const it of dl.items) {
    orbits += it.orbits;
    it.n = clamp(8 * Math.ceil(it.pathLen * view.unit / 32), 16, 512);   // ~4 px per step
  }
  dl.orbits = orbits;
  dl.frameS = Math.max(FRAME_S, orbits * ORBIT_S);   // over budget: the frame stretches
  return dl;
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------
const statsEl = document.getElementById('stats'), budgetEl = document.getElementById('budget'), dlEl = document.getElementById('dlist'), dlDetails = document.getElementById('dldetails');
let lastT = performance.now(), statT = 0, lastDL = null;
const MUXN = ['cos ', 'sin ', '-sin', '0 V '];
const hex = (v, n) => v.toString(16).toUpperCase().padStart(n, '0');

function frame(now) {
  const dtReal = Math.min(.1, (now - lastT) / 1000); lastT = now;
  imp.quad = S.quad * Math.PI / 180; imp.dxy = S.dxy * Math.PI / 180;
  imp.h3 = Math.pow(10, S.h3db / 20); imp.beta = S.blank * Math.PI / 180; imp.leak = S.leak;
  audioFrame();
  if (now - statT > 250) saveHash();
  segCount = 0;
  let decay, G = S.bright * .033 * view.unit * (S.focus * view.unit / 250), head = null;
  if (S.speed >= 1) {
    // Real time: draw the whole display list once, as its average light output.
    const dl = buildFrame(Math.min(dtReal, .05));
    decay = Math.exp(-dtReal / S.persist);
    const scale = (1 - decay) / dl.frameS;
    let prev = null;
    for (const it of dl.items) { emitOrbit(it, it.orbits * scale); emitJump(prev, it, scale); prev = it; }
    // Below about 45 Hz refresh the picture visibly flickers.
    const slow = dl.frameS - 1 / 45;
    if (slow > 0) G *= 1 - Math.min(.6, slow * 30) * (.5 + .5 * Math.sin(TAU * now / 1000 / dl.frameS));
    lastDL = dl;
  } else {
    const simDt = dtReal * S.speed;
    decay = Math.exp(-simDt / S.persist);
    liveAdvance(simDt, S.persist);
    if (live.headLit) head = { x: live.headX, y: live.headY };
    lastDL = live.dl;
  }
  render(decay, G, head);

  if (now - statT > 250 && lastDL) {
    statT = now;
    const o = lastDL.orbits, pct = o / ORBITS_PER_FRAME * 100;
    budgetEl.firstElementChild.style.width = Math.min(100, pct) + '%';
    budgetEl.classList.toggle('over', o > ORBITS_PER_FRAME);
    statsEl.innerHTML = `${lastDL.items.length} shapes · <b>${o}</b> of ${ORBITS_PER_FRAME} orbits (${pct.toFixed(0)} %)<br>` +
      `Refresh ${(1 / lastDL.frameS).toFixed(1)} Hz` + (o > ORBITS_PER_FRAME ? ' · over budget: the frame stretches and flickers' : ' · 50 Hz frame, beam blanked for the rest');
    if (dlDetails.open) {
      const rows = lastDL.items.slice(0, 400).map((it, i) =>
        `${String(i).padStart(3)}  ${MUXN[it.mux]}  ${hex(it.sx, 4)}  ${hex(it.sy, 4)}  ${hex(it.px, 3)}  ${hex(it.py, 3)}  ${hex(it.mask, 2)}  ${it.orbits}`);
      dlEl.textContent = '  #  Y     sizeX sizeY posX posY mask n\n' + rows.join('\n') + (lastDL.items.length > 400 ? '\n…' : '');
    }
  }
  requestAnimationFrame(frame);
}
game.reset(true);
runner.reset(true);
diver.reset(true);
layout();
if (new URLSearchParams(location.hash.slice(1)).get('snd') === 'demo') ensureAudio().then(ok => ok && sidCmd({ cmd: 'demo' }));
requestAnimationFrame(frame);
