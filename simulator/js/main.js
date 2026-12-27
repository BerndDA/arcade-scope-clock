// Input, frame building and the main loop
'use strict';

addEventListener('keydown', e => {
  if ((S.scene === 'game' || S.scene === 'crazy' || S.scene === 'runner' || S.scene === 'diver' || S.scene === 'kiwi' || S.scene === 'comics' || S.scene === 'giana' || S.scene === 'bubble' || S.scene === 'trailer') && ['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', ' ', 'a', 'd', 'w'].includes(e.key)) e.preventDefault();
  if (e.target.tagName !== 'SELECT') keys.add(e.key.toLowerCase());
});
addEventListener('keyup', e => keys.delete(e.key.toLowerCase()));
addEventListener('blur', () => keys.clear());
function readInput() {
  let left = keys.has('arrowleft') || keys.has('a'), right = keys.has('arrowright') || keys.has('d');
  let fire = keys.has(' ') || keys.has('arrowup') || keys.has('w') || keys.has('enter');
  let jump = fire, act = keys.has('x') || keys.has('f'), down = keys.has('arrowdown') || keys.has('s');   // GIANA SISTERS, BUBBLE BOBBLE
  for (const gp of (navigator.getGamepads ? navigator.getGamepads() : [])) {
    if (!gp) continue;
    const ax = gp.axes[0] || 0, b = i => gp.buttons[i] && gp.buttons[i].pressed;
    left ||= ax < -.4 || b(14); right ||= ax > .4 || b(15); fire ||= b(0) || b(1) || b(7);
    const ay = gp.axes[1] || 0;
    jump ||= b(0) || b(12) || ay < -.5; act ||= b(1) || b(2) || b(7); down ||= b(13) || ay > .5;
  }
  return { left, right, fire, jump, act, down };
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
  else if (S.scene === 'crazy') { sceneCrazy(dl, now, Math.min(dt, .05), readInput()); game.takeEvents(); }
  else if (S.scene === 'test') sceneTest(dl);
  else if (S.scene === 'tilt') sceneTilt(dl);
  else if (S.scene === 'spiral') sceneSpiral(dl);
  else if (S.scene === 'sound') sceneSound(dl, Math.min(dt, .1));
  else if (S.scene === 'font') sceneFont(dl, Math.min(dt, .1));
  else if (S.scene === 'sculpt') sceneSculpt(dl, Math.min(dt, .1));
  else if (S.scene === 'diver') { diver.update(Math.min(dt, .05), readInput()); diver.draw(dl); }
  else if (S.scene === 'kiwi') { kiwi.update(Math.min(dt, .05), readInput()); kiwi.draw(dl); }
  else if (S.scene === 'comics') { comics.update(Math.min(dt, .05), readInput()); comics.draw(dl); }
  else if (S.scene === 'trailer') { trailer.update(Math.min(dt, .1), readInput()); trailer.draw(dl); }
  else if (S.scene === 'giana') { giana.update(Math.min(dt, .05), readInput()); giana.draw(dl); }
  else if (S.scene === 'bubble') { bubble.update(Math.min(dt, .05), readInput()); bubble.draw(dl); }
  else if (S.scene === 'runner') { runner.update(Math.min(dt, .05), readInput()); runner.draw(dl); }
  else { game.update(Math.min(dt, .05), readInput()); game.draw(dl); }
  if (game.events.length) {
    if (audio.on && S.gameSnd) for (const e of game.events) sidCmd({ cmd: 'sfx', name: e });
    game.events.length = 0;
  }
  let orbits = 0;
  for (const it of dl.items) {
    orbits += it.orbits;
    it.n = orbitSegments(it);   // ~4 px per step
  }
  cosFilter(dl.items);
  dl.orbits = orbits;
  dl.frameS = Math.max(FRAME_S, orbits * ORBIT_S);   // over budget: the frame stretches
  return dl;
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------
const statsEl = document.getElementById('stats'), budgetEl = document.getElementById('budget'), dlEl = document.getElementById('dlist');
const dlDialog = document.getElementById('dlDialog'), dlFreeze = document.getElementById('dlFreeze');
document.getElementById('dlClose').onclick = () => dlDialog.close();
dlDialog.addEventListener('click', e => { if (e.target === dlDialog) dlDialog.close(); });   // click on the backdrop

// The display list in its own window, updated live. If the browser blocks the window, an in-page dialog instead.
let dlWin = null;
const DL_HEAD = 'One row per shape, as core 0 would send it: Y source from the mux, DAC8812 sizes, MCP4922 position, octant mask, orbits.';
function openDisplayList() {
  if (dlWin && !dlWin.closed) { dlWin.focus(); return; }
  const w = window.open('', 'scope-clock-dac-codes', 'popup,width=600,height=760');
  if (!w) { dlFreeze.checked = false; dlDialog.showModal(); statT = 0; return; }
  w.document.open();
  w.document.write(`<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>Display list (DAC codes)</title><style>
    html, body { margin: 0; height: 100%; background: #141816; color: #cfd8d2; font: 13px/1.45 ui-sans-serif, system-ui, -apple-system, sans-serif; }
    body { display: flex; flex-direction: column; padding: 12px 14px; box-sizing: border-box; gap: 6px; }
    header { display: flex; align-items: center; gap: 12px; } header span { flex: 1; color: #7f8c84; }
    p { margin: 0; color: #7f8c84; font-size: 12px; }
    pre { flex: 1; margin: 4px 0 0; overflow: auto; font: 12px/1.35 ui-monospace, Menlo, monospace; color: #a9c4b2; background: #0e1110; border: 1px solid #232a26; border-radius: 6px; padding: 8px; }
    label { cursor: pointer; }
  </style></head><body>
    <header><b>Display list</b><span id="dlSummary"></span><label><input type="checkbox" id="dlFreeze"> Freeze</label></header>
    <p>${DL_HEAD}</p><pre id="dlist"></pre></body></html>`);
  w.document.close();
  dlWin = w; statT = 0;
}
addEventListener('pagehide', () => { if (dlWin && !dlWin.closed) dlWin.close(); });   // it can't update without this page
document.getElementById('budgetBox').onclick = openDisplayList;
function dlTarget() {
  if (dlWin && !dlWin.closed) { const d = dlWin.document; return { summary: d.getElementById('dlSummary'), list: d.getElementById('dlist'), freeze: d.getElementById('dlFreeze') }; }
  if (dlDialog.open) return { summary: document.getElementById('dlSummary'), list: dlEl, freeze: dlFreeze };
  return null;
}
const fig = (v, n) => String(v).padStart(n, '\u2007');   // figure spaces: as wide as a digit, so the text doesn't jump
let lastT = performance.now(), statT = 0, lastDL = null;
const MUXN = ['cos ', 'sin ', '-sin', '0 V '];
const phaseN = it => it.phase ? '+' + String(it.phase).padStart(4) : '     ';   // the cosine square's phase, in 1/1024 orbit
const hex = (v, n) => v.toString(16).toUpperCase().padStart(n, '0');

function frame(now) {
  const dtReal = Math.min(.1, (now - lastT) / 1000); lastT = now;
  imp.quad = S.quad * Math.PI / 180; imp.dxy = S.dxy * Math.PI / 180;
  imp.h3 = Math.pow(10, S.h3db / 20); imp.beta = S.blank * Math.PI / 180; imp.leak = S.leak;
  audioFrame();
  if (now - statT > 250) saveHash();
  segCount = 0;
  let decay, G = S.bright * .033 * view.spot * (S.focus * view.spot / 250), head = null;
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
    statsEl.innerHTML = `${fig(lastDL.items.length, 3)} shapes · <b>${fig(o, 3)}</b> / ${ORBITS_PER_FRAME} orbits · ${fig((1 / lastDL.frameS).toFixed(1), 4)} Hz · DAC codes…`;
    document.getElementById('budgetBox').title = (o > ORBITS_PER_FRAME ? 'Over budget: the frame stretches past 20 ms and flickers. ' : '') + 'Click for the display list (DAC codes)';
    const tg = dlTarget();
    if (tg && !tg.freeze.checked) {
      tg.summary.textContent = `${lastDL.items.length} shapes, ${o} orbits`;
      const rows = lastDL.items.slice(0, 400).map((it, i) =>
        `${String(i).padStart(3)}  ${MUXN[it.mux]}${phaseN(it)}  ${hex(it.sx, 4)}  ${hex(it.sy, 4)}  ${hex(it.px, 3)}  ${hex(it.py, 3)}  ${hex(it.mask, 2)}  ${it.orbits}`);
      tg.list.textContent = '  #  Y  phase    sizeX sizeY posX posY mask n\n' + rows.join('\n') + (lastDL.items.length > 400 ? '\n…' : '');
    }
  }
  requestAnimationFrame(frame);
}
layout();
if (new URLSearchParams(location.hash.slice(1)).get('snd') === 'demo') ensureAudio().then(ok => ok && sidCmd({ cmd: 'demo' }));
scopeReady.then(() => {   // the display list is the firmware's code, as WebAssembly
  game.reset(true);
  runner.reset(true);
  diver.reset(true);
  kiwi.reset(true);
  comics.reset();
  trailer.reset();
  requestAnimationFrame(frame);
});
