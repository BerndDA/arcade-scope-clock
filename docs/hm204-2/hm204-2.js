// Hameg HM 204-2 front panel and the sockets on its back as SVG, redrawn from the manual's "Frontbild".
// Setup files as for the HM 412 (../hm412/hm412.js), with this scope's controls: DEFAULTS and CONTROLS below.
//
//   node hm204-2.js                       renders every setups/*.json to *.svg here
//   node hm204-2.js setups/01-....json    one setup, SVG on stdout
//
// Push buttons: true = pressed in. Knob angles are degrees clockwise from straight up; 'cal': the arrow to the right.
// Coordinates follow the manual's page at 300 dpi.
'use strict';
const fs = require('fs'), path = require('path');
const { px, py, n2, text, circle, line, rect, bnc, wrap } = require('../hm412/hm412.js');

const VOLTS = ['20 V', '10 V', '5 V', '2 V', '1 V', '.5 V', '.2 V', '.1 V', '50 mV', '20 mV', '10 mV', '5 mV'];
const voltsAngle = k => -165 + 30 * k;
const TIME = ['.5 s', '.2 s', '.1 s', '50 ms', '20 ms', '10 ms', '5 ms', '2 ms', '1 ms', '.5 ms', '.2 ms', '.1 ms', '50 µs', '20 µs', '10 µs', '5 µs', '2 µs', '1 µs', '.5 µs', '.2 µs', '.1 µs'];
const timeAngle = k => -150 + 15 * k;
const DELAY = ['.1 µs', '1 µs', '10 µs', '.1 ms', '1 ms', '10 ms', '100 ms'];
const TRIG = ['AC', 'DC', 'HF', 'LF', 'LINE'], COUPLING = ['DC', 'AC', 'GD'], DELAYMODE = ['NORM.', 'SEARCH', 'DELAY'];

// Everything out, calibrated, as drawn in the manual
const DEFAULTS = {
  power: true, xy: false, single: false, xpos: 0, xmag: false, delay: '.1 µs', delayMode: 'NORM.', holdOff: 'cal', trig: 'AC',
  trigCh2: false, alt: false, ext: false, slope: false, level: 0, normal: false, timebase: '50 µs', variable: 'cal',
  ypos1: 0, ypos2: 0, coupling1: 'DC', coupling2: 'DC', volts1: '.1 V', volts2: '.1 V', var1: 'cal', var2: 'cal', mag1: false, mag2: false,
  inv1: false, ch12: false, dual: false, add: false, intens: 0, focus: 0, illum: 0, calFast: false, tester: false,
};

const GREY = '#d4d4d4', RED = '#d0021b';
const B = { bold: true };
const left = { bold: true, anchor: 'start' }, right = { bold: true, anchor: 'end' };
const pick = (list, v, what) => { const k = list.indexOf(v); if (k < 0) throw new Error(`${what}: unknown value ${v} (use ${list.join(', ')})`); return k; };
const grey = (x, y, w, h, rx = 0) => `<rect x='${x}' y='${y}' width='${w}' height='${h}' rx='${rx}' fill='${GREY}'/>`;
const path2 = (pts, w = 16, col = GREY) => `<polyline points='${pts}' stroke='${col}' stroke-width='${w}' fill='none'/>`;
const white = (x, y, w, h) => `<rect x='${x}' y='${y}' width='${w}' height='${h}' fill='#fff'/>`;

function knob(cx, cy, angle, r = 36) { return circle(cx, cy, r, 7, '#fff') + line(cx, cy, px(cx, r - 4, angle), py(cy, r - 4, angle), 9); }
function arrow(cx, cy, r, value, sw = 6) {   // a small knob with a triangle; 'cal': to the right
  const a = value === 'cal' ? 90 : value;
  return circle(cx, cy, r, sw, '#fff') + `<path d='M${n2(px(cx, r * .68, a))},${n2(py(cy, r * .68, a))} L${n2(px(cx, r * .68, a + 145))},${n2(py(cy, r * .68, a + 145))} L${n2(px(cx, r * .68, a - 145))},${n2(py(cy, r * .68, a - 145))} Z' stroke='#000' stroke-width='4' fill='#fff' stroke-linejoin='round'/>`;
}
function button(cx, cy, pressed) {   // the large ones
  const s = rect(cx - 42, cy - 29, 84, 58, 0, 6, '#fff');
  return pressed ? s + rect(cx - 36, cy - 23, 72, 46, 0, 0, RED) + text(cx, cy + 12, 'IN', 34, { bold: true, fill: '#fff' }) : s + rect(cx - 32, cy - 20, 64, 40, 0, 0, '#000');
}
const small = (cx, cy, pressed) => rect(cx - 20, cy - 20, 40, 40, 0, 2, pressed ? RED : '#000') + (pressed ? text(cx, cy + 9, 'IN', 24, { bold: true, fill: '#fff' }) : '');
function slider(cx, y, w, h, n, pos) { const b = Math.max(h / n, 30); return rect(cx - w / 2, y, w, h, 0, 5, '#fff') + rect(cx - w / 2, y + (h - b) * pos / (n - 1), w, b, 0, 0, '#000'); }
const led = (cx, cy) => rect(cx - 22, cy - 12, 44, 24, 0, 4, '#fff');
const ground = (cx, y1, y2) => line(cx, y1, cx, y2, 3) + rect(cx - 16, y2, 32, 8, 0, 0, '#000');
function rotary(cx, cy, angle) {   // four grips, a white mark on the one that points
  let s = '';
  for (const d of [0, 90, 180, 270]) s += `<rect x='${cx - 18}' y='${cy - 101}' width='36' height='40' fill='#000' transform='rotate(${n2(angle + d)} ${cx} ${cy})'/>`;
  return s + circle(cx, cy, 78, 8, '#fff') + `<rect x='${cx - 5}' y='${cy - 98}' width='10' height='26' fill='#fff' transform='rotate(${n2(angle)} ${cx} ${cy})'/>`;
}
const pulled = (x, y, what) => text(x, y, what, 24, { bold: true, fill: RED });

function volts(cx, cy, value, variable, mag) {
  const k = pick(VOLTS, value, 'volts');
  let s = grey(cx - 149, cy - 149, 298, 298, 30);
  for (let i = 0; i < 12; i++) {
    const a = voltsAngle(i) + 15;
    s += line(px(cx, 100, a), py(cy, 100, a), px(cx, i === 11 || i === 7 ? 190 : 150, a), py(cy, i === 11 || i === 7 ? 190 : 150, a), i === 11 || i === 7 ? 9 : 4, '#fff');
  }
  s += circle(cx, cy, 104, 0, '#fff');
  for (let i = 0; i < 12; i++) {
    const a = voltsAngle(i), x = px(cx, 134, a), y = py(cy, 134, a);
    if (i === k) s += `<circle cx='${n2(x)}' cy='${n2(y)}' r='25' fill='#fff'/>`;
    s += text(x, y + 9, VOLTS[i].split(' ')[0], 26, B);
  }
  return s + rotary(cx, cy, voltsAngle(k)) + arrow(cx, cy, 36, variable) + (mag ? pulled(cx, cy + 180, 'pulled') : '');
}

// Screen coordinates (cm from the centre) to the drawing
const SX = x => 710 + x * 79, SY = y => 929 - y * 79;

function panel(st) {
  const p = [];
  p.push(rect(125, 447, 2255, 1155, 44, 7, '#fff'), rect(137, 459, 2231, 1131, 36, 5), rect(149, 471, 2207, 1107, 30, 5));
  // The tube
  p.push(`<path d='M208,490 H1212 L1220,560 L1238,929 L1220,1300 L1212,1372 H208 L200,1300 L184,929 L200,560 Z' stroke='#000' stroke-width='7' fill='#fff'/>`);
  p.push(rect(222, 508, 976, 842, 20, 4), rect(274, 558, 872, 742, 34, 5), rect(306, 598, 812, 662, 26, 7, '#fff'));
  const g = [];
  for (let i = -4; i <= 4; i++) g.push(line(SX(i), SY(4), SX(i), SY(-4), 2));
  for (let j = -3; j <= 3; j++) g.push(line(SX(-5), SY(j), SX(5), SY(j), 2));
  for (let t = -49; t <= 49; t += 2) g.push(line(SX(t / 10), SY(0) - 7, SX(t / 10), SY(0) + 7, 2));
  for (let t = -39; t <= 39; t += 2) g.push(line(SX(0) - 8, SY(t / 10), SX(0) + 8, SY(t / 10), 2));
  for (const y of [2.5, -2.5]) for (let t = -48; t <= 48; t += 2) g.push(circle(SX(t / 10), SY(y), 2, 0, '#000'));
  p.push(g.join(''));

  // Below it
  p.push(rect(182, 1380, 1064, 176, 26, 6), grey(230, 1385, 116, 166), grey(448, 1385, 78, 166));
  p.push(text(288, 1414, 'INTENS.', 24, B), knob(288, 1466, st.intens), circle(388, 1468, 17, 5, '#fff'), text(388, 1516, 'TR', 22, B));
  p.push(text(485, 1414, 'FOCUS', 24, B), knob(485, 1466, st.focus));
  p.push(text(612, 1414, 'ILLUM.', 22, B), ...['0', '1', '2'].map((t, i) => text(570, 1452 + i * 25, t, 20, B)), slider(612, 1422, 32, 94, 3, st.illum));
  p.push(text(690, 1414, 'OVER', 22, B), text(690, 1540, 'SCAN', 22, B), `<path d='M690,1430 L702,1460 H678 Z M690,1512 L702,1480 H678 Z' stroke='#000' stroke-width='4' fill='#fff'/>`);
  p.push(text(772, 1414, '1kHz', 22, B), text(772, 1540, '1MHz', 22, B), small(774, 1470, st.calFast), path2('796,1470 824,1470', 12));
  p.push(text(888, 1425, 'CAL.', 22, B), rect(824, 1434, 128, 66, 12, 5, '#fff'), circle(856, 1467, 17, 4, '#fff'), circle(918, 1467, 17, 4, '#fff'), text(856, 1524, '0.2V', 20, B), text(918, 1524, '2V', 20, B));
  p.push(`<rect x='978' y='1406' width='222' height='120' rx='16' stroke='${GREY}' stroke-width='12' fill='none'/>`, white(1004, 1392, 170, 26), white(1030, 1512, 116, 26));
  p.push(text(1089, 1414, 'COMPONENT', 22, B), text(1088, 1534, 'TESTER', 22, B), button(1034, 1470, st.tester), circle(1152, 1470, 22, 16, '#fff'));

  // Top right: time base and trigger
  p.push(rect(1274, 497, 1058, 498, 22, 7), grey(1302, 502, 160, 116));
  p.push(text(1363, 530, 'POWER', 24, B), text(1363, 551, 'on/off', 20, B), button(1354, 584, false), line(1396, 584, 1420, 584, 3), led(1442, 584));
  p.push(text(1551, 543, 'X-Y', 26, B), button(1553, 583, st.xy));
  p.push(path2('1710,584 1762,584 1762,640', 18), text(1670, 543, 'SINGLE', 24, B), button(1670, 583, st.single), text(1768, 558, 'RESET', 22, B), led(1768, 584), rect(1748, 636, 40, 38, 0, 0, '#000'));
  p.push(`<rect x='1294' y='640' width='222' height='318' rx='18' stroke='${GREY}' stroke-width='12' fill='none'/>`, white(1316, 624, 96, 30), text(1364, 648, 'DELAY', 24, B));
  const dk = pick(DELAY, st.delay, 'delay');
  DELAY.forEach((d, i) => {
    const a = 58 + i * 16, y = 668 + i * 24.6;
    p.push(`<polyline points='${n2(px(1364, 54, a))},${n2(py(720, 54, a))} ${n2(px(1364, 78, a))},${n2(y)} 1446,${n2(y)}' stroke='#000' stroke-width='3' fill='none'/>`, text(1504, y + 6, d.replace(' ', ''), 17, right));
  });
  p.push(circle(1364, 720, 51, 7, '#fff'), circle(1364, 720, 36, 7, '#fff'), line(px(1364, 40, 58 + dk * 16), py(720, 40, 58 + dk * 16), px(1364, 50, 58 + dk * 16), py(720, 50, 58 + dk * 16), 5, '#fff'));
  p.push(text(1362, 818, 'VAR.', 20, B), text(1362, 840, '10:1', 20, B));
  DELAYMODE.forEach((t, i) => p.push(text(1390, 890 + i * 24, t, 19, right)));
  p.push(slider(1422, 860, 34, 94, 3, pick(DELAYMODE, st.delayMode, 'delayMode')), led(1500, 908));
  p.push(text(1602, 660, 'X-POS.', 24, B), knob(1612, 718, st.xpos), text(1692, 660, 'MAG', 20, B), text(1692, 680, 'X10:', 20, B), text(1692, 700, 'pull', 20, B));
  if (st.xmag) p.push(pulled(1612, 780, 'pulled'));
  p.push(led(1701, 785), text(1768, 793, 'TRIG.', 22, B));
  p.push(grey(1556, 812, 122, 178), text(1616, 840, 'HOLD', 22, B), text(1616, 862, 'OFF', 22, B), arrow(1617, 908, 36, st.holdOff, 7), text(1610, 978, 'X10-X1', 20, B));
  p.push(path2('1790,822 1790,940 2148,940 2148,908 2190,908', 14));
  TRIG.forEach((t, i) => p.push(text(1746, 844 + i * 24, t, 21, right)));
  p.push(slider(1772, 806, 34, 144, 5, pick(TRIG, st.trig, 'trig')));
  p.push(text(1853, 903, 'I/II', 22, B), small(1853, 940, st.trigCh2), text(1932, 903, 'ALT.', 22, B), small(1930, 940, st.alt), text(2088, 903, 'EXT.', 22, B), small(2087, 940, st.ext));
  // TIME/DIV.
  const tx = 1992, ty = 708, tk = pick(TIME, st.timebase, 'timebase');
  p.push(text(1992, 540, 'TIME/DIV.', 27, B), grey(1834, 555, 316, 316, 36), `<path d='M1970,700 L1950,875 H2034 L2014,700 Z' fill='#fff'/>`, circle(tx, ty, 108, 0, '#fff'));
  for (const k of [2.5, 11.5]) p.push(line(px(tx, 100, timeAngle(k)), py(ty, 100, timeAngle(k)), px(tx, 176, timeAngle(k)), py(ty, 176, timeAngle(k)), 5, '#fff'));
  TIME.forEach((t, i) => { const x = px(tx, 134, timeAngle(i)), y = py(ty, 134, timeAngle(i)); p.push(text(x, y + 8, t.split(' ')[0], 23, B)); });
  p.push(text(1866, 588, 'ms', 22, B), text(2118, 588, 'µs', 22, B), text(1862, 855, 's', 22, B), text(2122, 855, 'µs', 22, B));
  p.push(rotary(tx, ty, timeAngle(tk)), arrow(tx, ty, 36, st.variable), arrow(1992, 843, 18, 'cal', 3), text(1992, 886, 'CAL.', 20, B));
  p.push(path2('2280,572 2306,572 2306,720 2276,720', 16), text(2238, 543, 'SLOPE +/−', 24, B), button(2238, 584, st.slope), text(2238, 663, 'LEVEL', 22, B), knob(2238, 718, st.level));
  p.push(text(2174, 780, 'PEAK', 20, left), line(2174, 785, 2232, 785, 2), text(2174, 804, 'NORMAL: pull', 20, left), text(2238, 838, 'TRIG. INP.', 22, B));
  if (st.normal) p.push(pulled(2316, 690, 'pulled'));
  p.push(bnc(2238, 908, 58), ground(2238, 966, 978), text(2182, 968, '100Vp-p', 18, right), text(2182, 986, 'max.', 18, right));

  // Bottom right: the two channels
  p.push(rect(1274, 1019, 1058, 536, 22, 7));
  p.push(text(1458, 1062, 'HAMEG', 34, { bold: true, anchor: 'start', spacing: 9 }), text(1722, 1061, '20MHz Oscilloscope', 26, { anchor: 'start' }), text(2014, 1061, 'HM 204-2', 28, left));
  p.push(text(1364, 1062, 'Y-POS. I', 24, B), knob(1366, 1120, st.ypos1), text(2242, 1062, 'Y-POS. II', 24, B), knob(2240, 1120, st.ypos2));
  for (const [c, s, ch, coup] of [[1366, 1, 'CH. I', st.coupling1], [2240, -1, 'CH. II', st.coupling2]]) {
    p.push(text(c, 1208, ch, 24, B), path2(`${c + s * 90},1232 ${c - s * 64},1232 ${c - s * 64},1336 ${c + s * 6},1336`, 14), path2(`${c},1336 ${c},1410`, 22));
    COUPLING.forEach((t, i) => p.push(text(c - s * 36, 1262 + i * 30, t, 21, B)));
    p.push(slider(c, 1230, 34, 112, 3, pick(COUPLING, coup, 'coupling')), text(c - 42, 1380, '1MΩ', 19, B), text(c + 44, 1380, '30pF', 19, B));
    p.push(bnc(c, 1462, 60), ground(c, 1522, 1534));
  }
  p.push(volts(1606, 1232, st.volts1, st.var1, st.mag1), volts(2000, 1232, st.volts2, st.var2, st.mag2));
  for (const [x, t] of [[1434, 'V'], [1778, 'mV'], [1828, 'V'], [2174, 'mV']]) p.push(text(x, 1322, t, 20, B), line(x - 20, 1328, x + 20, 1328, 3), text(x, 1348, 'DIV.', 20, B));
  p.push(rect(1794, 1106, 16, 30, 0, 3, '#fff'), rect(1794, 1106, 16, 14, 0, 0, '#000'), text(1802, 1158, 'MAG', 20, B), text(1802, 1178, 'X5:', 20, B), text(1802, 1198, 'pull', 20, B), arrow(1804, 1232, 18, 'cal', 3), text(1806, 1273, 'CAL.', 20, B));
  p.push(`<rect x='1572' y='1422' width='462' height='98' rx='16' stroke='${GREY}' stroke-width='12' fill='none'/>`);
  for (const [x, t, on] of [[1626, 'INV. I', st.inv1], [1744, 'CHI/II', st.ch12], [1862, 'DUAL', st.dual], [1982, 'ADD', st.add]]) p.push(white(x - 40, 1408, 80, 26), text(x, 1428, t, 22, B), button(x, 1470, on));
  p.push(white(1940, 1508, 90, 26), text(1985, 1530, 'CHOP.', 22, B));
  for (const x of [1500, 2106]) p.push(circle(x, 1470, 22, 18, '#fff'), ground(x, 1500, 1534));
  p.push(text(1490, 1402, '400Vp-p', 18, B), text(1500, 1422, 'max.', 18, B), text(2118, 1402, '400Vp-p', 18, B), text(2108, 1422, 'max.', 18, B), text(2158, 1518, 'HOR.', 20, B), text(2158, 1538, 'INP.', 20, B));
  return p.join('\n');
}

// The strip of the back with its three BNC sockets
function back() {
  const p = [`<path d='M125,1900 V1690 Q125,1655 165,1655 H2340 Q2380,1655 2380,1690 V1900' stroke='#000' stroke-width='7' fill='#fff'/>`];
  p.push(text(180, 1722, 'ON THE BACK', 30, left), text(180, 1762, 'upper edge, seen from behind', 26, { anchor: 'start' }));
  p.push(`<polyline points='1550,1722 1572,1698 1572,1722 1594,1698 1594,1722' stroke='#000' stroke-width='4' fill='none'/>`, text(1722, 1722, 'Z', 36, B), text(1872, 1722, 'Y', 36, B));
  for (const x of [1572, 1722, 1872]) p.push(bnc(x, 1800, 56));
  p.push(text(1572, 1888, 'sawtooth out', 22), text(1722, 1888, 'input', 22, B), text(1872, 1888, 'out', 22));
  return p.join('\n');
}

// For the red rings: [x, y, radius]
const CONTROLS = {
  intens: [288, 1466, 44], tr: [388, 1468, 26], focus: [485, 1466, 44], illum: [612, 1470, 56], cal: [888, 1467, 70], calFast: [774, 1470, 34], tester: [1034, 1470, 54],
  power: [1354, 584, 54], xy: [1553, 583, 50], single: [1670, 583, 54], xpos: [1612, 718, 44], xmag: [1612, 718, 44], delay: [1364, 720, 58], delayMode: [1422, 908, 58], holdOff: [1617, 908, 44],
  trig: [1772, 878, 80], trigCh2: [1853, 940, 32], alt: [1930, 940, 32], ext: [2087, 940, 32], slope: [2238, 584, 54], level: [2238, 718, 44], timebase: [1992, 708, 160], variable: [1992, 708, 44], trigInp: [2238, 908, 64],
  ypos1: [1366, 1120, 44], ypos2: [2240, 1120, 44], coupling1: [1354, 1286, 66], coupling2: [2252, 1286, 66], volts1: [1606, 1232, 152], volts2: [2000, 1232, 152], var1: [1606, 1232, 44], var2: [2000, 1232, 44],
  bnc1: [1366, 1462, 66], bnc2: [2240, 1462, 66], inv1: [1626, 1470, 52], ch12: [1744, 1470, 52], dual: [1862, 1470, 52], add: [1982, 1470, 52], buttons: [1804, 1470, 0], z: [1722, 1800, 62], screen: [345, 640, 0],
};

function screen(sc) {
  if (!sc) return '';
  const out = [];
  for (const t of sc.traces || []) out.push(`<${t.closed ? 'polygon' : 'polyline'} points='${t.points.map(([x, y]) => `${n2(SX(x))},${n2(SY(y))}`).join(' ')}' stroke='${t.color || '#0a8f3c'}' stroke-width='${t.width || 5}' fill='none' stroke-linejoin='round' stroke-linecap='round' opacity='.9'/>`);
  for (const l of sc.labels || []) out.push(text(SX(l.x), SY(l.y) + 8, l.text, l.size || 26, { bold: true, fill: l.color || '#0a6b2e', anchor: l.anchor || 'middle' }));
  return out.join('');
}

function render(setup) {
  const st = { ...DEFAULTS, ...setup.state }, steps = setup.steps || [], marks = [], legend = [];
  for (const k of Object.keys(setup.state || {})) if (!(k in DEFAULTS)) throw new Error(`unknown state ${k} (known: ${Object.keys(DEFAULTS).join(', ')})`);
  const dot = (x, y, n) => `<circle cx='${n2(x)}' cy='${n2(y)}' r='31' fill='${RED}' stroke='#fff' stroke-width='4'/>` + text(x, y + 13, n, 36, { bold: true, fill: '#fff' });
  let y = 1990;
  steps.forEach((s, i) => {
    const lines = wrap(s.text, 116);
    legend.push(dot(156, y - 13, i + 1), ...lines.map((t, j) => text(210, y + j * 50, t, 38, { anchor: 'start' })));
    y += lines.length * 50 + 22;
    // One step may point at several controls: "control": ["volts1", "volts2"]
    for (const name of [].concat(s.control)) {
      const c = CONTROLS[name]; if (!c) throw new Error(`unknown control ${name} (known: ${Object.keys(CONTROLS).join(', ')})`);
      const [cx, cy, r] = c;
      if (name === 'buttons') { marks.push(`<rect x='1566' y='1404' width='476' height='132' rx='30' stroke='${RED}' stroke-width='8' fill='none' opacity='.85'/>`, dot(2042, 1404, i + 1)); continue; }
      if (!r) { marks.push(dot(cx, cy, i + 1)); continue; }
      const a = (s.badge && s.badge[name]) ?? -45;
      marks.push(`<circle cx='${cx}' cy='${cy}' r='${r + 8}' stroke='${RED}' stroke-width='8' fill='none' opacity='.85'/>`, dot(px(cx, r + 22, a), py(cy, r + 22, a), i + 1));
    }
  });
  const H = (steps.length ? y : 1930) + 10;
  return `<svg xmlns='http://www.w3.org/2000/svg' viewBox='85 270 2335 ${H - 270}' width='1400' font-family='Helvetica, Arial, sans-serif'>
<rect x='85' y='270' width='2335' height='${H - 270}' fill='#fff'/>
${setup.title ? text(125, 350, setup.title, 60, left) : ''}
${setup.subtitle ? text(125, 405, setup.subtitle, 36, { anchor: 'start' }) : ''}
${panel(st)}
${back()}
${screen(setup.screen)}
${marks.join('\n')}
${legend.join('\n')}
</svg>
`;
}

module.exports = { render, DEFAULTS, CONTROLS, VOLTS, TIME };

if (require.main === module) {
  const arg = process.argv[2];
  if (arg) process.stdout.write(render(JSON.parse(fs.readFileSync(arg, 'utf8'))));
  else {
    const dir = path.join(__dirname, 'setups');
    for (const f of fs.readdirSync(dir).filter(f => f.endsWith('.json')).sort()) {
      const out = path.join(__dirname, f.replace(/\.json$/, '.svg'));
      fs.writeFileSync(out, render(JSON.parse(fs.readFileSync(path.join(dir, f), 'utf8'))));
      console.log(path.relative(process.cwd(), out));
    }
  }
}
