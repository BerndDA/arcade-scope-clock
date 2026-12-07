// Font test scene: step or loop through every glyph, see them all at once, or try a text
'use strict';

// The font's characters (from the firmware's font, once its WebAssembly is loaded): digits, capitals, lowercase, the rest
let FONT_ORDER = [];
function fontOrder() {
  const k = fontChars(), is = re => k.filter(c => re.test(c));
  const digits = is(/[0-9]/), upper = is(/\p{Lu}/u), lower = is(/\p{Ll}/u);   // accented letters with their case
  return [...digits, ...upper, ...lower, ...k.filter(c => !/[0-9\p{L}]/u.test(c))];
}
const FONT_STEP_S = 1.2;
const fontView = { idx: 0, t: 0 };

function glyphStats(ch, h) {
  const dl = new DisplayList();
  dl.text(ch, 0, 0, h);
  return { shapes: dl.items.length, orbits: dl.items.reduce((n, it) => n + it.orbits, 0) };
}

// Guide ticks left and right of the cell, so they never cover a stroke:
// descender, baseline, x-height, cap height. Their inner ends mark the cell's width.
function fontGuides(dl, x0, y0, s, w) {
  const gap = .12 * s, len = .35 * s;
  for (const gy of [-.7, 0, 1.2, 2]) {
    dl.line(x0 - gap - len, y0 + gy * s, x0 - gap, y0 + gy * s);
    dl.line(x0 + w * s + gap, y0 + gy * s, x0 + w * s + gap + len, y0 + gy * s);
  }
}

function sceneFont(dl, dt) {
  const N = FONT_ORDER.length;
  if (S.fontMode === 'one') {
    if (S.fontAuto && (fontView.t += dt) >= FONT_STEP_S) { fontView.t = 0; fontStep(1); }
    const ch = FONT_ORDER[fontView.idx], w = fontWidth(ch), s = .42;
    const x0 = -w * s / 2, y0 = .1 - .65 * s;            // cell (-0.7 … 2) centred a little above the middle
    if (S.fontGuides) fontGuides(dl, x0, y0, s, w);
    dl.glyph(ch, x0, y0, s);
    dl.text('U+' + ch.charCodeAt(0).toString(16).toUpperCase().padStart(4, '0'), 0, .84, .07);
    // Neighbours along the bottom, the current one underlined
    const strip = [];
    for (let k = -4; k <= 4; k++) strip.push(FONT_ORDER[(fontView.idx + k + N) % N]);
    const step = .17;
    strip.forEach((c, k) => dl.text(c, (k - 4) * step, -.7, .09));
    dl.line(-.05, -.81, .05, -.81);
  } else if (S.fontMode === 'all') {
    const rows = [];
    for (let i = 0; i < N; i += 13) rows.push(FONT_ORDER.slice(i, i + 13).join(''));
    const gap = 1.5 / Math.max(1, rows.length - 1);
    rows.forEach((r, i) => dl.text(r.split('').join(' '), 0, .72 - i * gap, .1));
  } else {
    // Wrap the text at word boundaries, about 14 characters a line
    const lines = [];
    for (const word of String(S.fontText).split(/\s+/).filter(Boolean)) {
      const last = lines[lines.length - 1];
      if (last !== undefined && (last + ' ' + word).length <= 14) lines[lines.length - 1] = last + ' ' + word;
      else lines.push(word);
    }
    const shown = lines.slice(0, 6), gap = .3;
    shown.forEach((l, i) => dl.text(l, 0, (shown.length - 1) / 2 * gap - i * gap, .15));
  }
}

// ---- Panel and keys
const fontInfoEl = document.getElementById('fontInfo'), fontPlayEl = document.getElementById('fontPlay');
function fontStep(d) {
  const N = FONT_ORDER.length;
  fontView.idx = (fontView.idx + d + N) % N; fontView.t = 0;
  S.glyph = FONT_ORDER[fontView.idx];
  fontSync();
}
function fontSync() {
  fontPlayEl.textContent = S.fontAuto ? '❚❚ pause' : '▶ loop';
  document.getElementById('fontStepRow').hidden = S.fontMode !== 'one';
  document.getElementById('fontTextRow').hidden = S.fontMode !== 'text';
  document.getElementById('fontGuidesRow').hidden = S.fontMode !== 'one';
  if (S.fontMode === 'one') {
    const ch = FONT_ORDER[fontView.idx], st = glyphStats(ch, .84);
    fontInfoEl.textContent = `“${ch}”, ${fontView.idx + 1} of ${FONT_ORDER.length}: ${st.shapes} shape${st.shapes > 1 ? 's' : ''}, ` +
      `${glyphStats(ch, .1).orbits} orbits at clock text size, ${st.orbits} at this size.`;
  } else if (S.fontMode === 'all') {
    fontInfoEl.textContent = `${FONT_ORDER.length} glyphs.`;
  } else {
    const missing = [...new Set([...S.fontText].filter(c => c !== ' ' && !fontHas(c)))];
    fontInfoEl.textContent = missing.length ? `No glyph yet for: ${missing.join(' ')}` : '';
  }
}
segGroup('fontMode', 'fontMode', fontSync);
fontPlayEl.onclick = () => { S.fontAuto = !S.fontAuto; fontView.t = 0; fontSync(); };
document.getElementById('fontPrev').onclick = () => { S.fontAuto = false; fontStep(-1); };
document.getElementById('fontNext').onclick = () => { S.fontAuto = false; fontStep(1); };
const fontGuidesEl = document.getElementById('fontGuides');
fontGuidesEl.checked = S.fontGuides;
fontGuidesEl.onchange = () => { S.fontGuides = fontGuidesEl.checked; };
const fontTextEl = document.getElementById('fontText');
fontTextEl.value = S.fontText;
fontTextEl.oninput = () => { S.fontText = fontTextEl.value; fontSync(); };
addEventListener('keydown', e => {
  if (S.scene !== 'font' || S.fontMode !== 'one' || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName)) return;
  if (e.key === 'ArrowLeft' || e.key === 'ArrowRight') { e.preventDefault(); S.fontAuto = false; fontStep(e.key === 'ArrowLeft' ? -1 : 1); saveHash(); }
  else if (e.key === ' ') { e.preventDefault(); fontPlayEl.onclick(); saveHash(); }
  else if (e.key.length === 1 && fontHas(e.key) && FONT_ORDER.includes(e.key)) {   // type a character to jump to it
    S.fontAuto = false; fontView.idx = FONT_ORDER.indexOf(e.key); fontStep(0); saveHash();
  }
});
scopeReady.then(() => {
  FONT_ORDER = fontOrder();
  fontView.idx = Math.max(0, FONT_ORDER.indexOf(S.glyph));
  fontSync();
});
