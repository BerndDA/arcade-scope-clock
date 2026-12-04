// Settings, URL state and the control panel
'use strict';

// ---------------------------------------------------------------------------
// UI state
// ---------------------------------------------------------------------------
const S = {
  scene: 'digital', display: 'tube', speed: 1, drift: true, h12: false,
  phos: 'green', bright: 1, focus: 1.3, bloom: .7, persist: .025,
  quad: 0, dxy: 0, h3db: -44, blank: 0, leak: 0,
  chip: '6581', vol: .7, chimeQ: true, gameSnd: true, sound: false,
  glyph: 'A', fontMode: 'one', fontAuto: true, fontGuides: true, fontText: 'The quick brown fox jumps over the lazy dog',
};
const HW_DEFAULTS = { quad: 0, dxy: 0, h3db: -44, blank: 0, leak: 0 };
const S_DEFAULTS = { ...S };
// Settings live in the URL, e.g. index.html#scene=analog&display=scope: reload or bookmark to come back
for (const [k, v] of new URLSearchParams(location.hash.slice(1))) {
  if (!(k in S)) continue;
  if (typeof S[k] === 'number') { if (v !== '' && isFinite(+v)) S[k] = +v; }
  else S[k] = typeof S[k] === 'boolean' ? v === '1' || v === 'true' : v;
}
let lastHash = null;
function saveHash() {
  const q = new URLSearchParams();
  for (const k of Object.keys(S)) {
    let v = S[k];
    if (v === S_DEFAULTS[k]) continue;
    q.set(k, typeof v === 'boolean' ? (v ? '1' : '0') : typeof v === 'number' ? String(+v.toPrecision(4)) : v);
  }
  const h = q.toString();
  if (h !== lastHash) { lastHash = h; history.replaceState(null, '', h ? '#' + h : location.pathname + location.search); }
}
addEventListener('hashchange', () => location.reload());   // a pasted link in the same tab
for (const ev of ['input', 'change', 'click']) document.getElementById('panel').addEventListener(ev, () => setTimeout(saveHash, 0));
document.getElementById('speed').value = String(S.speed);
document.getElementById('drift').checked = S.drift;
document.getElementById('h12').checked = S.h12;
document.getElementById('chimeQ').checked = S.chimeQ;
document.getElementById('gameSnd').checked = S.gameSnd;
document.getElementById('gamehelp').hidden = S.scene !== 'game';
document.getElementById('runnerhelp').hidden = S.scene !== 'runner';
document.getElementById('fonthelp').hidden = S.scene !== 'font';
document.getElementById('diverhelp').hidden = S.scene !== 'diver';
const SLIDERS = {
  pictureSliders: [
    { k: 'bright', label: 'Brightness', min: .2, max: 3, step: .01, fmt: v => v.toFixed(2) },
    { k: 'focus', label: 'Focus (spot size)', min: .5, max: 4, step: .05, fmt: v => v.toFixed(2) },
    { k: 'bloom', label: 'Glow', min: 0, max: 2, step: .01, fmt: v => v.toFixed(2) },
    { k: 'persist', label: 'Persistence', min: .002, max: 2, log: true, fmt: v => v < 1 ? (v * 1000).toFixed(v < .01 ? 1 : 0) + ' ms' : v.toFixed(2) + ' s',
      hint: 'In real time: how long moving things leave a trail. In slow motion: phosphor decay in simulated time.' },
  ],
  sndSliders: [
    { k: 'vol', label: 'Volume', min: 0, max: 1, step: .01, fmt: v => Math.round(v * 100) + ' %' },
  ],
  hwSliders: [
    { k: 'quad', label: 'Sine/cosine phase error', min: -15, max: 15, step: .1, fmt: v => v.toFixed(1) + '°',
      hint: 'Filter trimmers off: circles become tilted ellipses.' },
    { k: 'dxy', label: 'X/Y channel phase error', min: -15, max: 15, step: .1, fmt: v => v.toFixed(1) + '°',
      hint: 'Output stage or scope: lines open into thin ellipses (build-order step 4).' },
    { k: 'h3db', label: 'Third harmonic', min: -70, max: -15, step: 1, fmt: v => v + ' dB', hint: 'Design: about −44 dB. Higher makes circles lumpy.' },
    { k: 'blank', label: 'Blanking timing offset', min: -22.5, max: 22.5, step: .5, fmt: v => v.toFixed(1) + '°', hint: 'Arcs rotate against their shapes.' },
    { k: 'leak', label: 'Blanking leakage', min: 0, max: .3, step: .005, fmt: v => (v * 100).toFixed(1) + ' %', hint: 'Shows the blanked beam: retrace and jumps between shapes.' },
  ],
};
const sliderEls = {};
for (const [box, specs] of Object.entries(SLIDERS)) {
  const host = document.getElementById(box);
  for (const sp of specs) {
    const row = document.createElement('div');
    row.innerHTML = `<div class="row"><span>${sp.label}</span><span class="val"></span></div><input type="range">${sp.hint ? `<p class="hint">${sp.hint}</p>` : ''}`;
    const inp = row.querySelector('input'), val = row.querySelector('.val');
    if (sp.log) { inp.min = 0; inp.max = 1000; inp.step = 1; } else { inp.min = sp.min; inp.max = sp.max; inp.step = sp.step; }
    const toVal = x => sp.log ? sp.min * Math.pow(sp.max / sp.min, x / 1000) : +x;
    const fromVal = v => sp.log ? Math.log(v / sp.min) / Math.log(sp.max / sp.min) * 1000 : v;
    const set = v => { S[sp.k] = v; inp.value = fromVal(v); val.textContent = sp.fmt(v); };
    inp.addEventListener('input', () => { S[sp.k] = toVal(inp.value); val.textContent = sp.fmt(S[sp.k]); });
    set(S[sp.k]);
    sliderEls[sp.k] = set;
    host.appendChild(row);
  }
}
document.getElementById('resetHw').onclick = () => { for (const [k, v] of Object.entries(HW_DEFAULTS)) sliderEls[k](v); };

function segGroup(id, key, onChange) {
  const el = document.getElementById(id);
  const sync = () => el.querySelectorAll('button').forEach(b => b.classList.toggle('on', b.dataset.v === S[key]));
  el.addEventListener('click', e => { const b = e.target.closest('button'); if (!b) return; S[key] = b.dataset.v; sync(); onChange && onChange(); });
  sync();
  return sync;
}
function onScene() {
  if (S.scene === 'game') game.reset(true);
  if (S.scene === 'runner') runner.reset(true);
  if (S.scene === 'diver') diver.reset(true);
  document.getElementById('gamehelp').hidden = S.scene !== 'game';
  document.getElementById('runnerhelp').hidden = S.scene !== 'runner';
  document.getElementById('fonthelp').hidden = S.scene !== 'font';
  document.getElementById('diverhelp').hidden = S.scene !== 'diver';
  liveReset();
}
const syncScene = segGroup('scene', 'scene', onScene);
function setScene(v) { if (S.scene !== v) { S.scene = v; syncScene(); onScene(); } }
const syncChip = segGroup('chip', 'chip');
segGroup('display', 'display', () => { layout(); });
segGroup('phos', 'phos', () => { layout(); });
document.getElementById('speed').onchange = e => { S.speed = +e.target.value; liveReset(); clearAccum(); };
document.getElementById('drift').onchange = e => S.drift = e.target.checked;
document.getElementById('h12').onchange = e => S.h12 = e.target.checked;
document.getElementById('chimeQ').onchange = e => S.chimeQ = e.target.checked;
document.getElementById('gameSnd').onchange = e => S.gameSnd = e.target.checked;
