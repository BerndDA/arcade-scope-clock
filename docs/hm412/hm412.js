// Hameg HM 412 front panel as SVG, redrawn from the manual's "Frontbild".
// A setup file says how each control is set and which ones to point out;
// they get a red ring, a number and a line in the legend below the panel.
//
//   node hm412.js                     renders every setups/*.json to *.svg here
//   node hm412.js setups/xy.json      one setup, SVG on stdout
//
// Setup file:
//   { "title": "...", "subtitle": "...",
//     "state": { "horExt": true, "ampl2": "0,5 V", "level": "AT", ... },
//     "steps": [ { "control": "horExt", "text": "press in: XY mode" }, ... ],
//     "screen": { "traces": [ { "points": [[x, y], ...], "closed": false } ],
//                 "labels": [ { "x": 0, "y": 3.5, "text": "CH I" } ] } }
// Screen coordinates are in cm (= divisions) from the centre: x -5..5, y -4..4, y up.
// Controls and values: see CONTROLS below. Push buttons: true = pressed in.
// Knob angles are degrees clockwise from straight up.
'use strict';
const fs = require('fs'), path = require('path');

// ---------------------------------------------------------------------------
// Scales of the rotary switches, in switch order
// ---------------------------------------------------------------------------
const AMPL = ['20 V', '10 V', '5 V', '2 V', '1 V', '0,5 V', '0,2 V', '0,1 V', '50 mV', '20 mV', '10 mV', '5 mV'];
const AMPL_TXT = ['20', '10', '5', '2', '1', '0,5', '0,2', '0,1', '50', '20', '10', '5'];
const amplAngle = k => -165 + 30 * k;
const TB = ['2 s', '1 s', '0,5 s', '0,2 s', '0,1 s', '50 ms', '20 ms', '10 ms', '5 ms', '2 ms', '1 ms', '0,5 ms', '0,2 ms',
  '0,1 ms', '50 µs', '20 µs', '10 µs', '5 µs', '2 µs', '1 µs', '0,5 µs'];
const tbAngle = k => -148 + 14.8 * k;
const DELAY = ['0,1µs', '1µs', '10µs', '100µs', '1ms', '10ms', '100ms'];

// Default state: as drawn in the manual
const DEFAULTS = {
  xpos: 0, intens: 0, focus: 0, xmagn: false, illum: 0, power: true, delay: 0, delayMode: 'norm', delayVernier: -60,
  ypos1: 0, ypos2: 0, invert1: false, monoDual: false, altChop: false,
  ampl1: '0,1 V', ampl2: '0,1 V', var1: 'cal', var2: 'cal', coupling1: 'DC', coupling2: 'DC',
  trigAcDc: false, tv: false, slope: false, horExt: false, trigSource: 'I', trigMode: 'int',
  timebase: '50 µs', level: -90, variable: 'cal',
};

// ---------------------------------------------------------------------------
// SVG helpers. Coordinates follow the manual's page (the panel is about 1500 wide).
// ---------------------------------------------------------------------------
const rad = a => (a - 90) * Math.PI / 180;   // clockwise from up
const px = (cx, r, a) => cx + r * Math.cos(rad(a)), py = (cy, r, a) => cy + r * Math.sin(rad(a));
const n2 = v => Math.round(v * 10) / 10;
const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const FONT = "font-family='Helvetica, Arial, sans-serif'";
function text(x, y, s, size = 22, opt = {}) {
  const anchor = opt.anchor || 'middle', weight = opt.bold ? " font-weight='bold'" : '';
  const fill = opt.fill ? ` fill='${opt.fill}'` : '', ls = opt.spacing ? ` letter-spacing='${opt.spacing}'` : '';
  return `<text x='${n2(x)}' y='${n2(y)}' font-size='${size}' text-anchor='${anchor}'${weight}${fill}${ls}>${esc(s)}</text>`;
}
const circle = (cx, cy, r, sw = 3, fill = 'none') => `<circle cx='${n2(cx)}' cy='${n2(cy)}' r='${n2(r)}' stroke='#000' stroke-width='${sw}' fill='${fill}'/>`;
const line = (x1, y1, x2, y2, sw = 3, col = '#000') => `<line x1='${n2(x1)}' y1='${n2(y1)}' x2='${n2(x2)}' y2='${n2(y2)}' stroke='${col}' stroke-width='${sw}' stroke-linecap='round'/>`;
const rect = (x, y, w, h, rx = 0, sw = 3, fill = 'none') => `<rect x='${n2(x)}' y='${n2(y)}' width='${n2(w)}' height='${n2(h)}' rx='${rx}' stroke='#000' stroke-width='${sw}' fill='${fill}'/>`;
function sector(cx, cy, r1, r2, a1, a2) {   // annular sector, a1 < a2
  const large = a2 - a1 > 180 ? 1 : 0;
  return `<path d='M${n2(px(cx, r2, a1))},${n2(py(cy, r2, a1))} A${r2},${r2} 0 ${large} 1 ${n2(px(cx, r2, a2))},${n2(py(cy, r2, a2))} ` +
    `L${n2(px(cx, r1, a2))},${n2(py(cy, r1, a2))} A${r1},${r1} 0 ${large} 0 ${n2(px(cx, r1, a1))},${n2(py(cy, r1, a1))} Z' stroke='#000' stroke-width='3' fill='none'/>`;
}

// A round knob: thick ring and a pointer line
function knob(cx, cy, r, angle) {
  return circle(cx, cy, r - r * .14, r * .28, '#fff') + line(cx, cy, px(cx, r * .86, angle), py(cy, r * .86, angle), 4);
}
// Small knob with the travel arcs drawn beside it (INTENS, FOCUS)
function smallKnob(cx, cy, r, angle) {
  return `<path d='M${n2(cx - r - 14)},${n2(cy - 22)} A${r + 16},${r + 16} 0 0 0 ${n2(cx - r - 14)},${n2(cy + 22)}' stroke='#000' stroke-width='2' fill='none'/>` +
    `<path d='M${n2(cx + r + 14)},${n2(cy - 22)} A${r + 16},${r + 16} 0 0 1 ${n2(cx + r + 14)},${n2(cy + 22)}' stroke='#000' stroke-width='2' fill='none'/>` +
    knob(cx, cy, r, angle);
}
// Knob with a triangular pointer (LEVEL, VARIABLE, the attenuators' fine knobs)
function triKnob(cx, cy, r, angle, sw = 7) {
  const a = rad(angle), ca = Math.cos(a), sa = Math.sin(a);
  const tip = [cx + ca * r * .72, cy + sa * r * .72], b1 = [cx - ca * r * .2 - sa * r * .28, cy - sa * r * .2 + ca * r * .28],
    b2 = [cx - ca * r * .2 + sa * r * .28, cy - sa * r * .2 - ca * r * .28];
  return circle(cx, cy, r, sw, '#fff') + `<path d='M${tip.map(n2)} L${b1.map(n2)} L${b2.map(n2)} Z' fill='#000'/>`;
}
// Push button (as drawn: black with white end bars). Pressed: sunk, with "IN" on it.
function button(x, y, w, h, pressed) {
  if (!pressed) return rect(x, y, w, h, 2, 3, '#000') + rect(x + 6, y + 5, 6, h - 10, 1, 0, '#fff') + rect(x + w - 12, y + 5, 6, h - 10, 1, 0, '#fff');
  return rect(x, y, w, h, 2, 3, '#fff') + rect(x + 8, y + 8, w - 16, h - 16, 2, 3, '#000') + text(x + w / 2, y + h / 2 + 8, 'IN', 22, { bold: true, fill: '#fff' });
}
// Slide switch with n positions; black block at pos
function slider(x, y, w, h, n, pos, vertical) {
  let s = rect(x, y, w, h, 0, 3, '#fff');
  if (vertical) { const sh = h / n; s += rect(x, y + sh * pos, w, sh, 0, 3, '#000'); }
  else { const sw = w / n; s += rect(x + sw * pos, y, sw, h, 0, 3, '#000'); }
  return s;
}
function bnc(cx, cy, r) { return circle(cx, cy, r, 4) + circle(cx, cy, r * .78, 3) + circle(cx, cy, r * .5, 3) + circle(cx, cy, r * .22, 3); }
function ground(x, y) { return line(x, y - 22, x, y, 3) + line(x - 14, y, x + 14, y, 3); }
const led = (cx, cy, r) => circle(cx, cy, r, 3, '#fff');

// ---------------------------------------------------------------------------
// The attenuator (AMPL. I / II): 12 positions, fine knob in the centre
// ---------------------------------------------------------------------------
function attenuator(cx, cy, value, variable, unitSide) {
  let k = AMPL.indexOf(value); if (k < 0) throw new Error(`AMPL: unknown value ${value} (use ${AMPL.join(', ')})`);
  let s = sector(cx, cy, 106, 166, -180, 60) + sector(cx, cy, 106, 166, 60, 180);
  for (let i = 0; i < 12; i++) {
    const a = amplAngle(i), lr = 137;
    if (i !== 0 && i !== 8) s += line(px(cx, 106, a - 15), py(cy, 106, a - 15), px(cx, 166, a - 15), py(cy, 166, a - 15), 3);
    s += text(px(cx, lr, a), py(cy, lr, a) + 9, AMPL_TXT[i], 26);
  }
  s += text(cx - 185, cy - 52, 'V', 22) + line(cx - 199, cy - 44, cx - 171, cy - 44, 2) + text(cx - 185, cy - 22, 'cm', 20);
  s += text(cx + 172, cy + 128, 'mV', 22) + line(cx + 152, cy + 135, cx + 192, cy + 135, 2) + text(cx + 172, cy + 156, 'cm', 20);
  // skirt with a pointer nub
  const a = amplAngle(k);
  s += circle(cx, cy, 72, 18, '#fff');
  s += `<path d='M${n2(px(cx, 92, a))},${n2(py(cy, 92, a))} L${n2(px(cx, 70, a - 9))},${n2(py(cy, 70, a - 9))} L${n2(px(cx, 70, a + 9))},${n2(py(cy, 70, a + 9))} Z' fill='#000'/>`;
  s += line(px(cx, 56, a), py(cy, 56, a), px(cx, 88, a), py(cy, 88, a), 4, '#fff');
  // fine knob: calibrated with the pointer at the C dot (left)
  s += circle(cx - 95, cy, 4, 2, '#000') + text(cx - 95, cy - 12, 'C', 22, { bold: true });
  s += triKnob(cx, cy, 42, variable === 'cal' ? -90 : variable, 6);
  return s;
}

// ---------------------------------------------------------------------------
// The panel
// ---------------------------------------------------------------------------
function panel(st) {
  const p = [];
  p.push(rect(70, 395, 1500, 1695, 30, 4, '#fff'));
  p.push(text(632, 462, 'OSCILLOSCOPE HM 412', 42, { bold: true, spacing: 2 }));
  p.push(text(1348, 500, 'HAMEG', 44, { bold: true, spacing: 8 }));

  // Screen: bezel, tube face, 10 × 8 cm graticule
  for (const [x1, y1, x2, y2, r] of [[157, 478, 1118, 1316, 26], [167, 488, 1106, 1304, 22], [182, 502, 1090, 1288, 20], [206, 528, 1066, 1262, 18]])
    p.push(rect(x1, y1, x2 - x1, y2 - y1, r, 3));
  p.push(rect(245, 583, 785, 655, 90, 3, '#fff'));
  p.push(`<clipPath id='tube'><rect x='262' y='595' width='750' height='604' rx='60'/></clipPath>`);
  const g = [];
  for (let i = 0; i <= 10; i++) g.push(line(SX(i - 5), SY(4), SX(i - 5), SY(-4), 2));
  for (let j = 0; j <= 8; j++) g.push(line(SX(-5), SY(j - 4), SX(5), SY(j - 4), 2));
  for (let t = -25; t <= 25; t++) if (t % 5) g.push(line(SX(t / 5), SY(0) - 8, SX(t / 5), SY(0) + 8, 2));
  for (let t = -20; t <= 20; t++) if (t % 5) g.push(line(SX(0) - 10, SY(t / 5), SX(0) + 10, SY(t / 5), 2));
  p.push(`<g clip-path='url(#tube)'>${g.join('')}</g>`);

  // Top right: position, intensity, focus, power
  p.push(rect(1155, 520, 380, 430, 18, 3));
  p.push(text(1257, 545, 'X-POS.', 22, { bold: true, spacing: 2 }), knob(1257, 600, 46, st.xpos));
  p.push(text(1443, 552, 'INTENS.', 20, { bold: true, spacing: 2 }), smallKnob(1443, 612, 27, st.intens));
  p.push(text(1262, 690, 'X-MAGN.', 22, { bold: true, spacing: 1 }), text(1262, 716, 'x5: pull', 20));
  if (st.xmagn) p.push(text(1257, 662, 'pulled', 18, { fill: '#c00', bold: true }));
  p.push(text(1443, 712, 'FOCUS', 20, { bold: true, spacing: 2 }), smallKnob(1443, 765, 27, st.focus));
  p.push(text(1255, 765, 'ILLUM.', 20, { bold: true, spacing: 2 }));
  for (let i = 0; i < 4; i++) p.push(line(1218 + i * 26, 778, 1218 + i * 26, 790, 2));
  p.push(line(1218, 778, 1296, 778, 2), slider(1205, 790, 100, 28, 4, st.illum, false));
  p.push(text(1255, 850, 'POWER', 22, { bold: true, spacing: 2 }), button(1200, 862, 106, 50, false), circle(1357, 887, 15));
  p.push(line(1306, 887, 1342, 887, 3), text(1362, 852, '~', 30));
  p.push(text(1262, 940, 'off / on', 20), rect(1182, 928, 20, 12, 0, 2), rect(1296, 928, 12, 12, 0, 2));
  p.push(rect(1415, 850, 55, 65, 8, 3), text(1442, 873, 'TR', 20, { bold: true }), circle(1442, 893, 13));

  // Delay
  p.push(rect(1145, 983, 385, 347, 18, 3));
  p.push(text(1245, 1030, 'DELAY', 24, { bold: true, spacing: 3 }));
  const dk = Math.max(0, DELAY.indexOf(st.delay === 0 ? DELAY[0] : st.delay));
  DELAY.forEach((d, i) => {
    const a = 40 + i * 22, y = 1028 + i * 28.5;
    p.push(`<polyline points='${n2(px(1255, 54, a))},${n2(py(1100, 54, a))} ${n2(1320 + i * 2)},${n2(y)} 1452,${n2(y)}' stroke='#000' stroke-width='2' fill='none'/>`);
    p.push(line(1452, y - 10, 1452, y, 2), text(1440, y - 6, d, 20, { anchor: 'end' }));
  });
  p.push(knob(1255, 1100, 46, 40 + dk * 22));
  p.push(text(1243, 1250, 'norm. search delay', 19));
  p.push(slider(1200, 1262, 96, 30, 3, ['norm', 'search', 'delay'].indexOf(st.delayMode), false));
  p.push(`<polyline points='1248,1292 1248,1312 1352,1312 1352,1286' stroke='#000' stroke-width='2' fill='none'/>`, led(1352, 1270, 16));
  p.push(text(1397, 1258, 'x1', 19), text(1490, 1258, 'x10', 19));
  p.push(`<path d='M1400,1238 A48,48 0 0 1 1472,1238' stroke='#000' stroke-width='2' fill='none'/>`, knob(1435, 1272, 34, st.delayVernier));

  // Vertical: Y position, mode buttons, attenuators, inputs
  p.push(rect(75, 1378, 805, 697, 22, 3));
  p.push(text(215, 1400, 'Y-POS.I', 22, { bold: true, spacing: 2 }), knob(215, 1460, 30, st.ypos1));
  p.push(text(765, 1400, 'Y-POS.II', 22, { bold: true, spacing: 2 }), knob(765, 1458, 30, st.ypos2));
  p.push(rect(300, 1408, 383, 98, 12, 2));
  p.push(text(376, 1420, 'Invert I', 20), text(498, 1420, 'Mono/Dual', 20), text(616, 1420, 'Alt/Chop', 20));
  p.push(button(320, 1432, 112, 56, st.invert1), button(443, 1432, 110, 56, st.monoDual), button(563, 1432, 106, 56, st.altChop));
  p.push(rect(530, 1498, 52, 16, 0, 0, '#fff'), text(556, 1512, 'I + II', 18));
  p.push(text(295, 1563, 'AMPL. I', 28, { bold: true }), circle(395, 1555, 10), text(435, 1562, 'Bal.', 20));
  p.push(text(690, 1560, 'AMPL. II', 28, { bold: true }), circle(777, 1553, 10), text(817, 1560, 'Bal.', 20));
  p.push(led(498, 1555, 19), text(555, 1548, 'Over-', 18), text(555, 1570, 'drive', 18), led(500, 1608, 18));
  p.push(`<polyline points='488,1520 498,1512 508,1520' stroke='#000' stroke-width='2' fill='none'/>`);
  p.push(`<polyline points='490,1640 500,1648 510,1640' stroke='#000' stroke-width='2' fill='none'/>`);
  p.push(attenuator(300, 1745, st.ampl1, st.var1, 'left'));
  p.push(attenuator(683, 1745, st.ampl2, st.var2, 'left'));
  p.push(text(490, 1916, 'VERT.INPUT', 22, { bold: true, spacing: 2 }));
  p.push(text(205, 1942, 'DC', 20), text(205, 1972, 'AC', 20), text(205, 2002, 'GD', 20));
  p.push(slider(236, 1918, 24, 100, 3, ['DC', 'AC', 'GD'].indexOf(st.coupling1), true), line(260, 1968, 330, 1968, 2), ground(248, 2058), line(248, 2018, 248, 2036, 3));
  p.push(text(318, 1938, 'I', 24, { bold: true }), bnc(375, 1975, 45));
  p.push(text(490, 1985, '1MΩ', 20), text(490, 2012, '25pF', 20));
  p.push(text(665, 1938, 'II', 24, { bold: true }), bnc(605, 1975, 45), text(690, 2020, 'Hor.', 19), text(690, 2042, 'Inp.', 19));
  p.push(slider(728, 1912, 24, 100, 3, ['DC', 'AC', 'GD'].indexOf(st.coupling2), true), line(652, 1962, 728, 1962, 2), ground(740, 2058), line(740, 2012, 740, 2036, 3));
  p.push(text(785, 1932, 'DC', 20), text(785, 1962, 'AC', 20), text(785, 1992, 'GD', 20));

  // Timebase and trigger
  p.push(rect(905, 1378, 620, 697, 22, 3));
  p.push(rect(970, 1408, 480, 92, 12, 2));
  p.push(text(1037, 1420, 'AC/DC', 20), text(1150, 1420, 'TV', 20), text(1265, 1420, '+/−', 20), text(1385, 1420, 'Hor.ext.', 20));
  p.push(button(985, 1432, 104, 56, st.trigAcDc), button(1101, 1432, 98, 56, st.tv), button(1216, 1432, 98, 56, st.slope), button(1330, 1432, 106, 56, st.horExt));
  p.push(rect(1000, 1492, 200, 16, 0, 0, '#fff'), text(1060, 1506, 'Trigger Coupling', 18), rect(1370, 1492, 34, 16, 0, 0, '#fff'), text(1387, 1506, 'XY', 18));
  p.push(text(1170, 1555, 'TIMEBASE', 28, { bold: true, spacing: 2 }), text(1305, 1555, 'Trig.', 20), led(1347, 1548, 16));
  p.push(text(955, 1590, 'Trigger', 19, { bold: true }), text(955, 1612, 'Source', 19, { bold: true }));
  p.push(slider(928, 1630, 22, 96, 3, ['I', 'II', 'I/II'].indexOf(st.trigSource), true));
  p.push(text(962, 1655, 'I', 19, { anchor: 'start' }), text(962, 1687, 'II', 19, { anchor: 'start' }), text(962, 1718, 'I/II', 19, { anchor: 'start' }));
  p.push(line(939, 1726, 939, 1810, 2));
  p.push(slider(928, 1810, 22, 96, 3, ['int', 'Line', 'ext'].indexOf(st.trigMode), true));
  p.push(text(962, 1835, 'int.', 19, { anchor: 'start' }), text(962, 1867, 'Line', 19, { anchor: 'start' }), text(962, 1898, 'ext.', 19, { anchor: 'start' }));
  // Time/cm switch
  const tc = [1165, 1730];
  p.push(rect(1005, 1585, 325, 295, 30, 3));
  const tk = TB.indexOf(st.timebase); if (tk < 0) throw new Error(`timebase: unknown value ${st.timebase}`);
  TB.forEach((v, i) => p.push(text(px(tc[0], 133, tbAngle(i)), py(tc[1], 133, tbAngle(i)) + 8, v.split(' ')[0], 22)));
  for (const k of [4.5, 13.5]) p.push(line(px(tc[0], 100, tbAngle(k)), py(tc[1], 100, tbAngle(k)), px(tc[0], 165, tbAngle(k)), py(tc[1], 165, tbAngle(k)), 2));
  p.push(text(1128, 1650, 'ms', 22, { bold: true }), text(1100, 1808, 's', 22, { bold: true }), text(1230, 1808, 'µs', 22, { bold: true }));
  p.push(line(1112, 1880, 1135, 1838, 2), line(1218, 1880, 1195, 1838, 2), text(1165, 1872, 'Time/cm', 20));
  p.push(circle(tc[0], tc[1], 72, 16, '#fff'), line(tc[0], tc[1], px(tc[0], 122, tbAngle(tk)), py(tc[1], 122, tbAngle(tk)), 4));
  // Level (AT = auto), variable (Cal.)
  p.push(text(1430, 1582, 'LEVEL', 22, { bold: true, spacing: 2 }), circle(1365, 1645, 4, 2, '#000'), text(1368, 1690, 'AT', 20, { bold: true }));
  p.push(line(1495, 1625, 1505, 1620, 3), triKnob(1430, 1645, 33, st.level === 'AT' ? -90 : st.level));
  p.push(text(1425, 1770, 'VARIABLE', 22, { bold: true, spacing: 2 }), circle(1365, 1810, 4, 2, '#000'), text(1362, 1860, 'Cal.', 20));
  p.push(triKnob(1425, 1832, 33, st.variable === 'cal' ? -90 : st.variable));
  // Bottom row
  p.push(circle(1040, 1955, 22, 8), `<polyline points='1018,1955 1012,1955 1012,2030' stroke='#000' stroke-width='2' fill='none'/>`, ground(1012, 2052));
  p.push(text(1150, 1958, 'TRIG.', 22, { bold: true }), text(1150, 1984, 'EXT.', 22, { bold: true }), bnc(1255, 1955, 45));
  p.push(text(1425, 1925, 'Calibrator', 20), circle(1425, 1962, 12, 6));
  p.push(`<polyline points='1345,1972 1345,1952 1362,1952 1362,1972 1379,1972 1379,1952' stroke='#000' stroke-width='2' fill='none'/>`, text(1362, 1996, '0,2V', 20));
  return p.join('\n');
}

// Screen coordinates (cm from the centre) to the drawing
const SX = x => 637 + x * 73.6, SY = y => 898 - y * 73.6;

// Where each control sits, for the red rings: [x, y, radius]
const CONTROLS = {
  xpos: [1257, 600, 50], xmagn: [1257, 600, 50], intens: [1443, 612, 34], focus: [1443, 765, 34], illum: [1255, 804, 58],
  power: [1253, 887, 60], tr: [1442, 882, 38], delay: [1255, 1100, 50], delayMode: [1248, 1277, 56], delayVernier: [1435, 1272, 38],
  ypos1: [215, 1460, 36], ypos2: [765, 1458, 36], invert1: [376, 1460, 62], monoDual: [498, 1460, 62], altChop: [616, 1460, 60],
  ampl1: [300, 1745, 168], ampl2: [683, 1745, 168], var1: [300, 1745, 48], var2: [683, 1745, 48],
  coupling1: [235, 1968, 60], coupling2: [755, 1962, 60], bnc1: [375, 1975, 50], bnc2: [605, 1975, 50],
  trigAcDc: [1037, 1460, 60], tv: [1150, 1460, 56], slope: [1265, 1460, 56], horExt: [1383, 1460, 60],
  trigSource: [950, 1675, 52], trigMode: [950, 1858, 52], timebase: [1167, 1732, 170], level: [1430, 1645, 40],
  variable: [1425, 1832, 40], trigExt: [1255, 1955, 50], calibrator: [1425, 1962, 22], gnd: [1040, 1955, 28], screen: [637, 898, 0],
};

// Expected picture on the screen
function screen(sc) {
  if (!sc) return '';
  const out = [];
  for (const t of sc.traces || []) {
    const pts = t.points.map(([x, y]) => `${n2(SX(x))},${n2(SY(y))}`).join(' ');
    out.push(`<${t.closed ? 'polygon' : 'polyline'} points='${pts}' stroke='${t.color || '#0a8f3c'}' stroke-width='${t.width || 5}' fill='none' stroke-linejoin='round' stroke-linecap='round' opacity='.9'/>`);
  }
  for (const l of sc.labels || []) out.push(text(SX(l.x), SY(l.y) + 8, l.text, l.size || 24, { bold: true, fill: l.color || '#0a6b2e', anchor: l.anchor || 'middle' }));
  return `<g clip-path='url(#tube)'>${out.join('')}</g>`;
}

// Text wrapping for the legend
function wrap(s, max) {
  const out = []; let cur = '';
  for (const w of s.split(' ')) { if ((cur + ' ' + w).trim().length > max) { out.push(cur); cur = w; } else cur = (cur + ' ' + w).trim(); }
  if (cur) out.push(cur);
  return out;
}

function render(setup) {
  const st = Object.assign({}, DEFAULTS, setup.state || {});
  const steps = setup.steps || [];
  // Legend layout first, for the height
  const LH = 38, legend = [];
  let y = 2160;
  steps.forEach((s, i) => {
    const lines = wrap(s.text, 74);
    legend.push({ n: i + 1, y, lines });
    y += lines.length * LH + 14;
  });
  const H = y + 30;
  const marks = [];
  steps.forEach((s, i) => {
    const c = CONTROLS[s.control]; if (!c) throw new Error(`unknown control ${s.control} (known: ${Object.keys(CONTROLS).join(', ')})`);
    if (s.control === 'screen') {   // just the number, in the screen's upper left corner
      marks.push(`<circle cx='300' cy='630' r='24' fill='#d0021b'/>` + text(300, 640, i + 1, 28, { bold: true, fill: '#fff' }));
      return;
    }
    const [cx, cy, r] = c, a = s.badge ?? -45, bx = px(cx, r + 30, a), by = py(cy, r + 30, a);
    marks.push(`<circle cx='${cx}' cy='${cy}' r='${r + 10}' stroke='#d0021b' stroke-width='7' fill='none' opacity='.85'/>`);
    marks.push(`<circle cx='${n2(bx)}' cy='${n2(by)}' r='24' fill='#d0021b'/>` + text(bx, by + 10, i + 1, 28, { bold: true, fill: '#fff' }));
  });
  const leg = legend.map(l => `<circle cx='112' cy='${l.y - 10}' r='22' fill='#d0021b'/>` + text(112, l.y, l.n, 26, { bold: true, fill: '#fff' }) +
    l.lines.map((t, j) => text(150, l.y + j * LH, t, 30, { anchor: 'start' })).join('')).join('\n');
  const head = (setup.title ? text(70, 330, setup.title, 46, { anchor: 'start', bold: true }) : '') +
    (setup.subtitle ? text(70, 372, setup.subtitle, 28, { anchor: 'start' }) : '');
  return `<svg xmlns='http://www.w3.org/2000/svg' viewBox='40 270 1560 ${H - 270}' width='1170' ${FONT}>
<rect x='40' y='270' width='1560' height='${H - 270}' fill='#fff'/>
${head}
${panel(st)}
${screen(setup.screen)}
${marks.join('\n')}
${leg}
</svg>
`;
}

// The drawing helpers are also for ../hm204-2/hm204-2.js
module.exports = { render, AMPL, TB, CONTROLS, px, py, n2, text, circle, line, rect, bnc, wrap };

if (require.main === module) {
  const arg = process.argv[2];
  if (arg) { process.stdout.write(render(JSON.parse(fs.readFileSync(arg, 'utf8')))); }
  else {
    const dir = path.join(__dirname, 'setups');
    for (const f of fs.readdirSync(dir).filter(f => f.endsWith('.json')).sort()) {
      const out = path.join(__dirname, f.replace(/\.json$/, '.svg'));
      fs.writeFileSync(out, render(JSON.parse(fs.readFileSync(path.join(dir, f), 'utf8'))));
      console.log(path.relative(process.cwd(), out));
    }
  }
}
