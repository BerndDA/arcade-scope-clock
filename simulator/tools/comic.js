#!/usr/bin/env node
// A line drawing (an xkcd comic, or any PNG) to orbits, to see how it would look on the clock.
//
//   node simulator/tools/comic.js <xkcd number | file.png> [options]
//     --screen tube|scope   the DG7-32's round screen (default) or the scope's ±1
//     --eps <px>            Douglas-Peucker tolerance in image pixels (default 1.2)
//     --min <px>            drop strokes shorter than this (default 4)
//     --budget <orbits>     raise the tolerance until the picture fits (default 625: 50 Hz)
//     --panel <n>           only the n-th panel of a strip (1, 2, ...; split at the white gutters)
//     --frame keep|drop     the panel's border (default drop: the drawing fills the round screen)
//     --out <dir>           default build/comics/<name>
//
// The image goes through ImageMagick (magick) to grey values; the rest is here: threshold, thinning
// to one pixel (Zhang-Suen), tracing the thin lines into polylines, simplifying them (Douglas-Peucker),
// closed round loops (xkcd's heads) as one ellipse. Then the firmware's own picture code (the
// simulator's WebAssembly) draws them: the real number of orbits. Writes preview.png (the original
// and the orbits), lines.json (the shapes in picture units) and prints what it costs.
//
// xkcd is Randall Munroe's, under Creative Commons BY-NC 2.5: credit it (the preview does), and
// nothing commercial.
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');

const ROOT = path.join(__dirname, '..', '..');
const ORBIT_HZ = 31250, BUDGET_50HZ = 625;

// ---- Options
const args = process.argv.slice(2);
const opt = { screen: 'tube', eps: 1.2, min: 4, budget: BUDGET_50HZ, out: null, panel: 0, frame: 'drop' };
let src = null;
for (let i = 0; i < args.length; i++) {
  const a = args[i];
  if (a.startsWith('--')) { const k = a.slice(2), v = args[++i]; opt[k] = ['screen', 'out', 'frame'].includes(k) ? v : +v; }
  else src = a;
}
if (!src) { console.error('usage: node simulator/tools/comic.js <xkcd number | file.png> [--screen tube|scope] [--eps px] [--min px] [--budget orbits] [--panel n] [--frame keep|drop] [--out dir]'); process.exit(1); }

// ---- The image: an xkcd comic (by number, cached) or a file
async function getImage() {
  if (/^\d+$/.test(src)) {
    const dir = path.join(ROOT, 'build', 'comics', 'xkcd-' + src);
    fs.mkdirSync(dir, { recursive: true });
    const infoFile = path.join(dir, 'info.json'), imgFile = path.join(dir, 'comic.png');
    if (!fs.existsSync(infoFile)) {
      const r = await fetch(`https://xkcd.com/${src}/info.0.json`, { headers: { 'User-Agent': 'scope-clock-comic-tool' } });
      if (!r.ok) throw new Error(`xkcd ${src}: HTTP ${r.status}`);
      fs.writeFileSync(infoFile, await r.text());
    }
    const info = JSON.parse(fs.readFileSync(infoFile, 'utf8'));
    if (!fs.existsSync(imgFile)) {
      const r = await fetch(info.img, { headers: { 'User-Agent': 'scope-clock-comic-tool' } });
      if (!r.ok) throw new Error(`${info.img}: HTTP ${r.status}`);
      fs.writeFileSync(imgFile, Buffer.from(await r.arrayBuffer()));
    }
    return { file: imgFile, dir, name: 'xkcd-' + src,
      credit: `xkcd ${src} "${info.safe_title}" by Randall Munroe, xkcd.com/${src}, CC BY-NC 2.5` };
  }
  const name = path.basename(src).replace(/\.[^.]+$/, '');
  return { file: path.resolve(src), dir: path.join(ROOT, 'build', 'comics', name), name, credit: path.basename(src) };
}

// Grey values through ImageMagick: a binary PGM (P5)
function readGrey(file) {
  const buf = execFileSync('magick', [file, '-background', 'white', '-flatten', '-colorspace', 'Gray', '-depth', '8', 'pgm:-'], { maxBuffer: 1 << 28 });
  let pos = 0;
  const tok = () => {
    while (/\s/.test(String.fromCharCode(buf[pos]))) pos++;
    if (buf[pos] === 0x23) { while (buf[pos] !== 0x0a) pos++; return tok(); }
    const s = pos; while (!/\s/.test(String.fromCharCode(buf[pos]))) pos++;
    return buf.toString('latin1', s, pos);
  };
  if (tok() !== 'P5') throw new Error('not a PGM');
  const w = +tok(), h = +tok(); tok(); pos++;
  return { w, h, px: buf.subarray(pos, pos + w * h) };
}

// ---- Panels: split at white gutters, columns first, then rows; the n-th of them (reading order)
function panels(img, threshold = 160, gap = 4) {
  const { w, h, px } = img;
  const runs = (n, dark) => {   // spans of lines with ink, apart by at least gap white lines
    const out = []; let s = -1, white = 0;
    for (let i = 0; i < n; i++) {
      if (dark(i)) { if (s < 0) s = i; white = 0; out.cur = i; }
      else if (s >= 0 && ++white >= gap) { out.push([s, out.cur + 1]); s = -1; }
    }
    if (s >= 0) out.push([s, out.cur + 1]);
    return out.filter(([a, b]) => b - a > 20);
  };
  const ink = (x0, x1, y0, y1) => ({
    // a gutter may have a few specks (scans): ink is more than 1 % dark
    col: x => { let n = 0; for (let y = y0; y < y1; y++) if (px[y * w + x] < threshold) n++; return n > 0.01 * (y1 - y0); },
    row: y => { let n = 0; for (let x = x0; x < x1; x++) if (px[y * w + x] < threshold) n++; return n > 0.01 * (x1 - x0); } });
  const rows = runs(h, ink(0, w, 0, h).row), out = [];
  for (const [y0, y1] of rows) for (const [x0, x1] of runs(w, ink(0, w, y0, y1).col)) out.push({ x0, x1, y0, y1 });
  return out;
}
function crop(img, r, pad = 2) {
  const x0 = Math.max(0, r.x0 - pad), y0 = Math.max(0, r.y0 - pad), x1 = Math.min(img.w, r.x1 + pad), y1 = Math.min(img.h, r.y1 + pad);
  const w = x1 - x0, h = y1 - y0, px = new Uint8Array(w * h);
  for (let y = 0; y < h; y++) px.set(img.px.subarray((y + y0) * img.w + x0, (y + y0) * img.w + x1), y * w);
  return { w, h, px, x0, y0 };
}

// ---- Thinning (Zhang-Suen): the strokes to one pixel
function thin(img, threshold = 160) {
  const { w, h } = img, b = new Uint8Array(w * h);
  for (let i = 0; i < w * h; i++) b[i] = img.px[i] < threshold ? 1 : 0;
  const at = (x, y) => (x < 0 || y < 0 || x >= w || y >= h ? 0 : b[y * w + x]);
  let changed = true;
  const del = [];
  while (changed) {
    changed = false;
    for (let step = 0; step < 2; step++) {
      del.length = 0;
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
        if (!b[y * w + x]) continue;
        const p = [at(x, y - 1), at(x + 1, y - 1), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1), at(x - 1, y + 1), at(x - 1, y), at(x - 1, y - 1)];
        const n = p.reduce((s, v) => s + v, 0);
        if (n < 2 || n > 6) continue;
        let a = 0; for (let k = 0; k < 8; k++) if (!p[k] && p[(k + 1) % 8]) a++;
        if (a !== 1) continue;
        if (step === 0 ? (p[0] && p[2] && p[4]) || (p[2] && p[4] && p[6]) : (p[0] && p[2] && p[6]) || (p[0] && p[4] && p[6])) continue;
        del.push(y * w + x);
      }
      for (const i of del) b[i] = 0;
      if (del.length) changed = true;
    }
  }
  return { w, h, b };
}

// ---- Tracing: the one-pixel lines into polylines (from end and branch points, then the loops)
function trace(sk) {
  const { w, h, b } = sk;
  const nb = i => {
    const x = i % w, y = (i / w) | 0, out = [];
    const on = (X, Y) => X >= 0 && Y >= 0 && X < w && Y < h && b[Y * w + X];
    // m-adjacency: a diagonal neighbour only where no side neighbour joins the two already
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
      if (!dx && !dy || !on(x + dx, y + dy)) continue;
      if (dx && dy && (on(x + dx, y) || on(x, y + dy))) continue;
      out.push((y + dy) * w + x + dx);
    }
    return out;
  };
  const deg = new Map();
  for (let i = 0; i < w * h; i++) if (b[i]) deg.set(i, nb(i).length);
  const used = new Set(), key = (a, c) => (a < c ? a * 1e8 + c : c * 1e8 + a);
  const lines = [];
  const walk = (start, next) => {
    const pts = [start];
    let prev = start, cur = next;
    used.add(key(prev, cur));
    for (;;) {
      pts.push(cur);
      if (deg.get(cur) !== 2) break;
      const n = nb(cur).find(q => q !== prev && !used.has(key(cur, q)));
      if (n === undefined) break;
      used.add(key(cur, n));
      prev = cur; cur = n;
      if (cur === start) { pts.push(cur); break; }
    }
    return pts;
  };
  for (const [i, d] of deg) if (d !== 2) for (const n of nb(i)) if (!used.has(key(i, n))) lines.push(walk(i, n));
  for (const [i, d] of deg) if (d === 2) for (const n of nb(i)) if (!used.has(key(i, n))) lines.push(walk(i, n));
  return lines.map(l => l.map(i => [i % w, (i / w) | 0]));
}

// ---- Simplifying (Douglas-Peucker), and round closed loops as circles
function rdp(pts, eps) {
  if (pts.length < 3) return pts;
  const [ax, ay] = pts[0], [bx, by] = pts[pts.length - 1];
  const dx = bx - ax, dy = by - ay, L = Math.hypot(dx, dy);
  let far = 0, at = 0;
  for (let i = 1; i < pts.length - 1; i++) {
    const [x, y] = pts[i];
    const d = L < 1e-9 ? Math.hypot(x - ax, y - ay) : Math.abs(dy * x - dx * y + bx * ay - by * ax) / L;
    if (d > far) { far = d; at = i; }
  }
  if (far <= eps) return [pts[0], pts[pts.length - 1]];
  return rdp(pts.slice(0, at + 1), eps).slice(0, -1).concat(rdp(pts.slice(at), eps));
}
const length = pts => pts.reduce((s, p, i) => (i ? s + Math.hypot(p[0] - pts[i - 1][0], p[1] - pts[i - 1][1]) : 0), 0);
function asCircle(pts) {   // a closed loop that is round: centre, radii; else null
  if (pts.length < 12) return null;
  const [sx, sy] = pts[0], [ex, ey] = pts[pts.length - 1];
  if (Math.hypot(sx - ex, sy - ey) > 2.5) return null;
  let cx = 0, cy = 0; for (const [x, y] of pts) { cx += x; cy += y; } cx /= pts.length; cy /= pts.length;
  let rx = 0, ry = 0, r = 0;
  for (const [x, y] of pts) { rx = Math.max(rx, Math.abs(x - cx)); ry = Math.max(ry, Math.abs(y - cy)); r += Math.hypot(x - cx, y - cy); }
  r /= pts.length;
  let dev = 0; for (const [x, y] of pts) dev += (Math.hypot((x - cx) / rx, (y - cy) / ry) - 1) ** 2;
  return Math.sqrt(dev / pts.length) < 0.08 && r > 3 ? { cx, cy, rx, ry } : null;
}

// The panel's border: a stroke that spans nearly the whole picture both ways
function isFrame(p, w, h) {
  let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
  for (const [x, y] of p) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  if (x1 - x0 > 0.9 * w && y1 - y0 > 0.9 * h) return true;
  // or a piece of it: a long stroke all along one edge
  const m = 6, edge = (x0 > w - m || x1 < m) && y1 - y0 > 0.3 * h || (y0 > h - m || y1 < m) && x1 - x0 > 0.3 * w;
  return edge;
}
function vectorize(polys, eps, minLen) {
  const shapes = [];
  for (const p of polys) {
    if (length(p) < minLen) continue;
    const c = asCircle(p);
    if (c) { shapes.push({ t: 'e', ...c }); continue; }
    const s = rdp(p, eps);
    for (let i = 1; i < s.length; i++) shapes.push({ t: 'l', x1: s[i - 1][0], y1: s[i - 1][1], x2: s[i][0], y2: s[i][1] });
  }
  return shapes;
}

// ---- Into picture units, and through the firmware's picture code
function loadScope() {
  const ctx = {}; vm.createContext(ctx);
  vm.runInContext(fs.readFileSync(path.join(ROOT, 'simulator', 'js', 'scope-wasm.js'), 'utf8').replace(/^const /m, 'var '), ctx);
  return new WebAssembly.Module(Buffer.from(ctx.SCOPE_WASM, 'base64'));
}
// The scale and offset from pixels to picture units: the drawing centred, as large as fits. On the
// scope inside ±0.97; on the tube every point inside the round edge (1.3, less a margin) and every
// shape's centre within ±1 (the MCP4922's range)
function fit(shapes, screen) {
  const pts = [], mids = [];
  for (const s of shapes) {
    if (s.t === 'l') { pts.push([s.x1, s.y1], [s.x2, s.y2]); mids.push([(s.x1 + s.x2) / 2, (s.y1 + s.y2) / 2]); }
    else { for (let k = 0; k < 16; k++) pts.push([s.cx + s.rx * Math.cos(k * Math.PI / 8), s.cy + s.ry * Math.sin(k * Math.PI / 8)]); mids.push([s.cx, s.cy]); }
  }
  let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
  for (const [x, y] of pts) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  const mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
  let k = 1e9;
  if (screen === 'tube') {
    for (const [x, y] of pts) k = Math.min(k, 1.25 / Math.max(1e-9, Math.hypot(x - mx, y - my)));
    for (const [x, y] of mids) k = Math.min(k, 1.0 / Math.max(1e-9, Math.abs(x - mx), Math.abs(y - my)));
  } else k = 0.97 / Math.max(1e-9, (x1 - x0) / 2, (y1 - y0) / 2);
  return { X: x => (x - mx) * k, Y: y => (my - y) * k, k };
}
function toOrbits(mod, shapes, screen) {
  const W = new WebAssembly.Instance(mod, {}).exports, f = fit(shapes, screen), X = f.X, Y = f.Y;
  W.dl_begin(0, 0, 1); W.dl_round(screen === 'tube' ? W.tube_r() : 0); W.dl_gain(1, 1);
  const pic = shapes.map(s => s.t === 'l' ? { t: 'l', x1: X(s.x1), y1: Y(s.y1), x2: X(s.x2), y2: Y(s.y2) }
    : { t: 'e', cx: X(s.cx), cy: Y(s.cy), rx: s.rx * f.k, ry: s.ry * f.k });
  for (const s of pic) s.t === 'l' ? W.dl_line(s.x1, s.y1, s.x2, s.y2) : W.dl_ellipse(s.cx, s.cy, s.rx, s.ry, 0xFF);
  const n = W.dl_count(), sz = W.dl_item_size(), v = new DataView(W.memory.buffer, W.dl_items(), n * sz), items = [];
  let orbits = 0;
  for (let i = 0; i < n; i++) {
    const o = i * sz, it = { mux: v.getUint8(o + 8), mask: v.getUint8(o + 9), rep: v.getUint8(o + 10),
      ax: v.getUint16(o, true) / 65535 * 0.96, ay: v.getUint16(o + 2, true) / 65535 * 0.96,
      cx: v.getUint16(o + 4, true) / 4095 * 2 - 1, cy: v.getUint16(o + 6, true) / 4095 * 2 - 1 };
    orbits += it.rep; items.push(it);
  }
  return { pic, items, orbits, dropped: W.dl_dropped() };
}

// ---- The preview: the original next to the orbits as the beam draws them
function orbitPath(it, S, cx0, cy0) {
  let d = '';
  for (let j = 0; j <= 64; j++) {
    const phi = j / 64 * 2 * Math.PI;
    const x = -Math.cos(phi) * it.ax;
    const y = it.mux === 0 ? Math.sin(phi) * it.ay : it.mux === 1 ? -Math.cos(phi) * it.ay : it.mux === 2 ? Math.cos(phi) * it.ay : 0;
    const lit = j > 0 && (it.mask >> (((j - 1) / 8) | 0) & 1);
    d += (lit ? 'L' : 'M') + (cx0 + (it.cx + x) * S).toFixed(1) + ',' + (cy0 - (it.cy + y) * S).toFixed(1);
  }
  return d;
}
function preview(file, out, img, res, credit, screen, eps) {
  const S = 300, P = 2 * S * 1.4, ih = Math.round(P * img.h / img.w), H = Math.max(P, ih) + 70;
  const cx0 = P + P / 2, cy0 = H / 2 - 10, hz = ORBIT_HZ / Math.max(1, res.orbits);
  let g = '';
  for (const it of res.items) g += `<path d="${orbitPath(it, S, cx0, cy0)}"/>`;
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="${2 * P}" height="${H}" font-family="Helvetica">
<defs><filter id="glow" x="-5%" y="-5%" width="110%" height="110%"><feGaussianBlur stdDeviation="2.2" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>
<rect width="100%" height="100%" fill="#111"/>
<svg x="10" y="${(H - 60 - ih) / 2}" width="${P - 20}" height="${ih}" viewBox="${img.x0 || 0} ${img.y0 || 0} ${img.w} ${img.h}"><image xlink:href="${file}" width="${img.fw}" height="${img.fh}"/></svg>
${screen === 'tube' ? `<circle cx="${cx0}" cy="${cy0}" r="${1.3 * S}" fill="#010401" stroke="#333" stroke-width="10"/>` : `<rect x="${cx0 - S * 1.25}" y="${cy0 - S}" width="${S * 2.5}" height="${S * 2}" fill="#010401" stroke="#333" stroke-width="6"/>`}
<g fill="none" stroke="#8f8" stroke-width="1.6" filter="url(#glow)">${g}</g>
<text x="${P + 20}" y="${H - 38}" fill="#ccc" font-size="20">${res.items.length} shapes, ${res.orbits} orbits: ${hz >= 50 ? '50' : hz.toFixed(1)} Hz${res.orbits > BUDGET_50HZ ? ' (over 625: the frame stretches)' : ''} · tolerance ${eps.toFixed(2)} px</text>
<text x="20" y="${H - 14}" fill="#999" font-size="16">${credit.replace(/&/g, '&amp;').replace(/</g, '&lt;')}</text>
</svg>`;
  const svgFile = path.join(out, 'preview.svg');
  fs.writeFileSync(svgFile, svg);
  execFileSync('rsvg-convert', ['-w', '1600', svgFile, '-o', path.join(out, 'preview.png')], { cwd: out });
}

(async () => {
  const im = await getImage();
  const out = opt.out ? path.resolve(opt.out) : im.dir;
  fs.mkdirSync(out, { recursive: true });
  let img = readGrey(im.file);
  const fw = img.w, fh = img.h;
  const all = panels(img);
  if (opt.panel) {
    if (!all[opt.panel - 1]) throw new Error(`panel ${opt.panel}: the comic has ${all.length}`);
    img = crop(img, all[opt.panel - 1]);
  }
  img.fw = fw; img.fh = fh;
  let polys = trace(thin(img));
  const framed = polys.filter(p => isFrame(p, img.w, img.h)).length;
  if (opt.frame === 'drop') polys = polys.filter(p => !isFrame(p, img.w, img.h));
  const mod = loadScope();
  let eps = opt.eps, res, shapes;
  for (;;) {
    shapes = vectorize(polys, eps, opt.min);
    res = toOrbits(mod, shapes, opt.screen);
    if (res.orbits <= opt.budget || eps > 8) break;
    eps *= 1.25;
  }
  const local = path.join(out, path.basename(im.file));
  if (path.resolve(im.file) !== local) fs.copyFileSync(im.file, local);
  preview(path.basename(local), out, img, res, im.credit, opt.screen, eps);
  fs.writeFileSync(path.join(out, 'lines.json'), JSON.stringify({ credit: im.credit, screen: opt.screen, eps, shapes: res.pic }, null, 0));
  const hz = ORBIT_HZ / Math.max(1, res.orbits);
  console.log(`${im.credit}\n  ${all.length} panel(s)${opt.panel ? `, panel ${opt.panel}` : ''}${framed && opt.frame === 'drop' ? ', border dropped' : ''}; ${img.w} x ${img.h} px, ${polys.length} strokes traced -> ${shapes.length} shapes (${shapes.filter(s => s.t === 'e').length} circles), tolerance ${eps.toFixed(2)} px`);
  console.log(`  ${res.orbits} orbits a frame: ${hz >= 50 ? '50 Hz' : hz.toFixed(1) + ' Hz (over the 625 of 50 Hz)'}${res.dropped ? `, ${res.dropped} shapes dropped (list full)` : ''}`);
  console.log(`  ${path.join(out, 'preview.png')}`);
})().catch(e => { console.error(e.message); process.exit(1); });
