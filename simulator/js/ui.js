// Settings, URL state and the control panel
'use strict';

// ---------------------------------------------------------------------------
// UI state
// ---------------------------------------------------------------------------
const S = {
  scene: 'digital', display: 'tube', speed: 1, drift: true, h12: false,
  phos: 'green', bright: .54, focus: .6, bloom: .18, persist: .006295,
  quad: 0, dxy: 0, h3db: -44, blank: 0, leak: 0,
  chip: '6581', vol: .7, chimeQ: true, gameSnd: true, music: true, sound: false,
  soundLegend: false, sculObj: 'globe', sculDetail: 4, sculMer: true, sculHide: false,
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
for (const ev of ['input', 'change', 'click']) document.getElementById('app').addEventListener(ev, () => setTimeout(saveHash, 0));
document.getElementById('speed').value = String(S.speed);
document.getElementById('drift').checked = S.drift;
document.getElementById('h12').checked = S.h12;
document.getElementById('chimeQ').checked = S.chimeQ;
document.getElementById('gameSnd').checked = S.gameSnd;
document.getElementById('music').checked = S.music;
document.getElementById('gamehelp').hidden = S.scene !== 'game';
document.getElementById('runnerhelp').hidden = S.scene !== 'runner';
document.getElementById('fonthelp').hidden = S.scene !== 'font';
document.getElementById('diverhelp').hidden = S.scene !== 'diver';
document.getElementById('kiwihelp').hidden = S.scene !== 'kiwi';
document.getElementById('crazyhelp').hidden = S.scene !== 'crazy';
document.getElementById('comichelp').hidden = S.scene !== 'comics';
document.getElementById('gianahelp').hidden = S.scene !== 'giana';
document.getElementById('bubblehelp').hidden = S.scene !== 'bubble';
document.getElementById('trailerhelp').hidden = S.scene !== 'trailer';
document.getElementById('sculhelp').hidden = S.scene !== 'sculpt';
document.getElementById('soundhelp').hidden = S.scene !== 'sound';
const SLIDERS = {
  pictureSliders: [
    { k: 'bright', label: 'Brightness', min: .2, max: 3, step: .01, fmt: v => v.toFixed(2) },
    { k: 'focus', label: 'Focus', hint: 'Spot size.', min: .5, max: 4, step: .05, fmt: v => v.toFixed(2) },
    { k: 'bloom', label: 'Glow', min: 0, max: 2, step: .01, fmt: v => v.toFixed(2) },
    { k: 'persist', label: 'Persistence', min: .002, max: 2, log: true, fmt: v => v < 1 ? (v * 1000).toFixed(v < .01 ? 1 : 0) + ' ms' : v.toFixed(2) + ' s',
      hint: 'In real time: how long moving things leave a trail. In slow motion: phosphor decay in simulated time.' },
  ],
  sndSliders: [
    { k: 'vol', label: 'Volume', min: 0, max: 1, step: .01, fmt: v => Math.round(v * 100) + ' %' },
  ],
  hwSliders: [
    { k: 'quad', label: 'Sin/cos phase', min: -15, max: 15, step: .1, fmt: v => v.toFixed(1) + '°',
      hint: 'Sine/cosine phase error. Filter trimmers off: circles become tilted ellipses.' },
    { k: 'dxy', label: 'X/Y phase', min: -15, max: 15, step: .1, fmt: v => v.toFixed(1) + '°',
      hint: 'X/Y channel phase error. Output stage or scope: lines open into thin ellipses (build-order step 4).' },
    { k: 'h3db', label: 'Third harmonic', min: -70, max: -15, step: 1, fmt: v => v + ' dB', hint: 'Design: about −44 dB. Higher makes circles lumpy.' },
    { k: 'blank', label: 'Blanking offset', min: -22.5, max: 22.5, step: .5, fmt: v => v.toFixed(1) + '°', hint: 'Blanking timing offset: arcs rotate against their shapes.' },
    { k: 'leak', label: 'Blanking leakage', min: 0, max: .3, step: .005, fmt: v => (v * 100).toFixed(1) + ' %', hint: 'Shows the blanked beam: retrace and jumps between shapes.' },
  ],
};
const sliderEls = {};
for (const [box, specs] of Object.entries(SLIDERS)) {
  const host = document.getElementById(box);
  for (const sp of specs) {
    const row = document.createElement('div');
    row.className = 'row';
    row.innerHTML = `<span>${sp.label}${sp.hint ? `<span class="info" tabindex="0" data-tip="${sp.hint.replace(/"/g, '&quot;')}">ⓘ</span>` : ''}</span><input type="range"><span class="val"></span>`;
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
  if (S.scene === 'kiwi') kiwi.reset(true);
  if (S.scene === 'comics') comics.reset();
  giana.reset(S.scene !== 'giana');
  bubble.reset(S.scene !== 'bubble');
  trailer.reset();
  document.getElementById('gamehelp').hidden = S.scene !== 'game';
  document.getElementById('runnerhelp').hidden = S.scene !== 'runner';
  document.getElementById('fonthelp').hidden = S.scene !== 'font';
  document.getElementById('diverhelp').hidden = S.scene !== 'diver';
  document.getElementById('kiwihelp').hidden = S.scene !== 'kiwi';
  document.getElementById('crazyhelp').hidden = S.scene !== 'crazy';
  document.getElementById('comichelp').hidden = S.scene !== 'comics';
  document.getElementById('gianahelp').hidden = S.scene !== 'giana';
  document.getElementById('bubblehelp').hidden = S.scene !== 'bubble';
  document.getElementById('trailerhelp').hidden = S.scene !== 'trailer';
  document.getElementById('sculhelp').hidden = S.scene !== 'sculpt';
  document.getElementById('soundhelp').hidden = S.scene !== 'sound';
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
document.getElementById('music').onchange = e => S.music = e.target.checked;

// ⓘ tips: hover, keyboard focus or tap; one shared bubble, kept inside the window
const tipEl = document.getElementById('tip');
function showTip(el) {
  tipEl.textContent = el.dataset.tip; tipEl.hidden = false;
  const r = el.getBoundingClientRect(), t = tipEl.getBoundingClientRect();
  const x = Math.max(8, Math.min(innerWidth - t.width - 8, r.left + r.width / 2 - t.width / 2));
  const y = r.top - t.height - 8 > 8 ? r.top - t.height - 8 : r.bottom + 8;
  tipEl.style.left = x + 'px'; tipEl.style.top = y + 'px';
}
const hideTip = () => { tipEl.hidden = true; };
document.addEventListener('mouseover', e => { const el = e.target.closest('.info'); if (el) showTip(el); });
document.addEventListener('mouseout', e => { if (e.target.closest('.info') && document.activeElement !== e.target.closest('.info')) hideTip(); });
document.addEventListener('focusin', e => { const el = e.target.closest('.info'); if (el) showTip(el); });
document.addEventListener('focusout', e => { if (e.target.closest('.info')) hideTip(); });

// The Sound scene's legend: closed by default, its state kept in the URL
const soundLegendEl = document.getElementById('soundhelp');
soundLegendEl.open = S.soundLegend;
soundLegendEl.addEventListener('toggle', () => { S.soundLegend = soundLegendEl.open; saveHash(); });
