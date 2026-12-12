#!/usr/bin/env node
// A line drawing (an xkcd comic, or any PNG) to orbits, to see how it would look on the clock.
//
//   node simulator/tools/comic.js <xkcd number | file.png> [options]
//     --screen tube|scope   the DG7-32's round screen (default) or the scope's ±1
//     --eps <px>            Douglas-Peucker tolerance in image pixels (default 1.2)
//     --min <px>            drop strokes shorter than this (default 4)
//   or a traced SVG (autotrace --centerline, xkcd-trace.sh): its paths are flattened and go the same way
//     --budget <orbits>     raise the tolerance until the picture fits (default 625: 50 Hz)
//     --panel <n>           only the n-th panel of a strip (1, 2, ...; split at the white gutters)
//     --frame keep|drop     the panel's border (default drop: the drawing fills the round screen)
//     --panels auto|whole   with --pages, a strip of panels each with its own border (split at the
//                           white gutters): auto (default) shows them one after another, each without
//                           its border and as large as fits, its own speeches on its own pages;
//                           whole keeps the strip as one picture
//     --pages               the text apart from the picture: the picture on every page, the speech in
//                           reading order, as many blocks a page as fit the budget (page-N.png,
//                           pages.png; classes.png shows what was taken for text). Finds the text
//                           with macOS's text recognition (ocr.swift, compiled into build/comics)
//     --font                the text in the clock's own font instead of the handwriting (the lines
//                           as recognised; one size and even lines a speech, left-aligned or centred as drawn; the tails stay drawn)
//     --ocr <png>           the picture to read the text from (default: the one traced; for an SVG
//                           from xkcd-trace.sh its dl/comic.png, the boxes scaled to the trace)
//     --trace               (an xkcd number) trace with autotrace's centre lines instead (xkcd-trace.sh,
//                           the 2x image): smoother; the tolerance then in its 4x pixels (4.8, --min 6)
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
const args = process.argv.slice(2).flatMap(a => (['--pages', '--font', '--trace'].includes(a) ? [a, '1'] : [a]));
const opt = { screen: 'tube', eps: 1.2, min: 4, budget: BUDGET_50HZ, out: null, panel: 0, panels: 'auto', frame: 'drop', pages: 0, font: 0, ocr: null, trace: 0 };
const given = new Set();
let src = null;
for (let i = 0; i < args.length; i++) {
  const a = args[i];
  if (a.startsWith('--')) { const k = a.slice(2), v = args[++i]; given.add(k); opt[k] = ['screen', 'out', 'frame', 'ocr', 'panels'].includes(k) ? v : +v; }
  else src = a;
}
if (!src) { console.error('usage: node simulator/tools/comic.js <xkcd number | file.png> [--screen tube|scope] [--eps px] [--min px] [--budget orbits] [--panel n] [--panels auto|whole] [--frame keep|drop] [--pages] [--font] [--ocr png] [--trace] [--out dir]'); process.exit(1); }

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
    if (opt.trace) {   // xkcd-trace.sh writes xkcd-N/ (dl/comic.png, the 2x image, and trace.svg) where it runs
      const svgFile = path.join(dir, 'xkcd-' + src, 'trace.svg');
      if (!fs.existsSync(svgFile)) execFileSync('bash', [path.join(__dirname, 'xkcd-trace.sh'), src], { cwd: dir, stdio: ['ignore', 'ignore', 'inherit'] });
      if (!given.has('eps')) opt.eps = 4.8;
      if (!given.has('min')) opt.min = 6;
      return { file: svgFile, dir, name: 'xkcd-' + src, num: +src, title: info.safe_title,
        credit: `xkcd ${src} "${info.safe_title}" by Randall Munroe, xkcd.com/${src}, CC BY-NC 2.5` };
    }
    return { file: imgFile, dir, name: 'xkcd-' + src, num: +src, title: info.safe_title,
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

// ---- Or the strokes of a traced SVG: every path's subpaths as polylines (M L C Q Z, absolute, as
// autotrace writes them), curves in steps of about one pixel
function svgStrokes(text) {
  const polys = [];
  for (const m of text.matchAll(/<path[^>]*\sd="([^"]*)"/g)) {
    const tok = m[1].match(/[MLCQZ]|-?[\d.]+(?:e-?\d+)?/gi);
    let i = 0, cmd = '', cur = null, x = 0, y = 0, x0 = 0, y0 = 0;
    const num = () => +tok[i++];
    const curve = (pts) => {
      const L = pts.reduce((s, p, k) => (k ? s + Math.hypot(p[0] - pts[k - 1][0], p[1] - pts[k - 1][1]) : 0), 0), n = Math.max(2, Math.ceil(L));
      for (let k = 1; k <= n; k++) {
        const t = k / n, u = 1 - t;
        cur.push(pts.length === 4
          ? [0, 1].map(a => u * u * u * pts[0][a] + 3 * u * u * t * pts[1][a] + 3 * u * t * t * pts[2][a] + t * t * t * pts[3][a])
          : [0, 1].map(a => u * u * pts[0][a] + 2 * u * t * pts[1][a] + t * t * pts[2][a]));
      }
    };
    while (i < tok.length) {
      if (/[A-Z]/i.test(tok[i])) cmd = tok[i++].toUpperCase();
      if (cmd === 'M') { if (cur && cur.length > 1) polys.push(cur); x = x0 = num(); y = y0 = num(); cur = [[x, y]]; cmd = 'L'; }
      else if (cmd === 'L') { x = num(); y = num(); cur.push([x, y]); }
      else if (cmd === 'C') { const p = [[x, y], [num(), num()], [num(), num()], [num(), num()]]; curve(p); [x, y] = p[3]; }
      else if (cmd === 'Q') { const p = [[x, y], [num(), num()], [num(), num()]]; curve(p); [x, y] = p[2]; }
      else if (cmd === 'Z') { cur.push([x0, y0]); x = x0; y = y0; cmd = ''; }
      else i++;
    }
    if (cur && cur.length > 1) polys.push(cur);
  }
  return polys;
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
function isFrame(p, w, h, ox = 0, oy = 0) {   // ox, oy: where the panel starts in the picture
  let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
  for (const [x, y] of p) { x0 = Math.min(x0, x - ox); x1 = Math.max(x1, x - ox); y0 = Math.min(y0, y - oy); y1 = Math.max(y1, y - oy); }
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

// ---- Text apart from the picture, with macOS's text recognition (Vision, ocr.swift): its text lines,
// stacked at about one line spacing and overlapping sideways, are a block (a speech); a stroke mostly
// inside a block's box is its text. A speech's tail is a thin stroke with one end at the block.
// Returns the blocks in reading order (indices into polys) and the rest: the picture.
function box(p) {
  let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
  for (const [x, y] of p) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  return { x0, x1, y0, y1, w: x1 - x0, h: y1 - y0 };
}
function ocr(img, out, srcFile) {   // the text lines; srcFile: another picture of the same, scaled to img
  const bin = path.join(ROOT, 'build', 'comics', 'ocr'), src = path.join(__dirname, 'ocr.swift');
  if (!fs.existsSync(bin) || fs.statSync(bin).mtimeMs < fs.statSync(src).mtimeMs) {
    fs.mkdirSync(path.dirname(bin), { recursive: true });
    execFileSync('swiftc', ['-O', src, '-o', bin]);
  }
  // read at 1600 px or more on the long side: small handwriting comes out better (no lost apostrophes)
  const png = path.join(out, 'ocr.png');
  let pic = img, input = null;
  if (srcFile) {
    pic = readGrey(srcFile);
    if (Math.abs((img.w / pic.w) / (img.h / pic.h) - 1) > 0.02) throw new Error(`--ocr ${srcFile}: not the same shape as the picture traced`);
  }
  input = Buffer.concat([Buffer.from(`P5 ${pic.w} ${pic.h} 255\n`), Buffer.from(pic.px)]);
  const up = Math.max(1, Math.ceil(1600 / Math.max(pic.w, pic.h)));
  execFileSync('magick', ['pgm:-', '-filter', 'Lanczos', '-resize', `${up * 100}%`, png], { input });
  const sx = img.w / (pic.w * up), sy = img.h / (pic.h * up);
  const lines = execFileSync(bin, [png], { encoding: 'utf8' }).trim().split('\n').filter(Boolean).map(l => JSON.parse(l));
  fs.unlinkSync(png);
  return lines.filter(l => l.conf > 0.3).map(l => ({ text: l.text, x0: l.box[0] * sx, y0: l.box[1] * sy, x1: l.box[2] * sx, y1: l.box[3] * sy }));
}
function splitText(polys, lines) {
  const B = polys.map(box), n = polys.length;
  if (!lines.length) return { H: 0, blocks: [], rest: [...Array(n).keys()] };
  const H = lines.map(l => l.y1 - l.y0).sort((a, b) => a - b)[lines.length >> 1];   // line height
  // a speech: lines one under the other (less than half a line apart) that line up with the line
  // above (left edge, centre or right edge within a line height, or mostly over it): two speakers
  // side by side or one above the other stay apart
  const rows = [];
  for (const l of lines.slice().sort((a, c) => a.x0 - c.x0)) {   // pieces of one row, side by side, as one line
    const r = rows.find(r => Math.min(r.y1, l.y1) - Math.max(r.y0, l.y0) > 0.5 * Math.min(r.y1 - r.y0, l.y1 - l.y0) && l.x0 - r.x1 < 0.8 * H && l.x0 > r.x0);
    if (r) { r.text += ' ' + l.text; r.x1 = Math.max(r.x1, l.x1); r.y0 = Math.min(r.y0, l.y0); r.y1 = Math.max(r.y1, l.y1); }
    else rows.push({ ...l });
  }
  lines = rows;
  let blocks = [];
  for (const l of lines.slice().sort((a, c) => a.y0 - c.y0)) {
    const cx = (l.x0 + l.x1) / 2;
    const k = blocks.find(k => {
      const u = k.lines[k.lines.length - 1], ucx = (u.x0 + u.x1) / 2;
      const vgap = l.y0 - u.y1, hov = Math.min(l.x1, u.x1) - Math.max(l.x0, u.x0);
      const lined = Math.abs(l.x0 - u.x0) < H || Math.abs(cx - ucx) < H || Math.abs(l.x1 - u.x1) < H ||
        hov > 0.6 * Math.min(l.x1 - l.x0, u.x1 - u.x0);   // handwriting wanders: or mostly one over the other
      return vgap < 0.5 * H && vgap > -0.5 * H && hov > 0 && lined;
    });
    if (k) { k.lines.push(l); k.text.push(l.text); k.b = { x0: Math.min(k.b.x0, l.x0), y0: Math.min(k.b.y0, l.y0), x1: Math.max(k.b.x1, l.x1), y1: Math.max(k.b.y1, l.y1) }; }
    else blocks.push({ b: { ...l }, text: [l.text], lines: [l], m: [] });
  }
  const taken = new Set(), m = 0.15 * H;
  const inside = (x, y, b) => x >= b.x0 - m && x <= b.x1 + m && y >= b.y0 - m && y <= b.y1 + m;
  for (let i = 0; i < n; i++) {   // text: at least 80 % of the stroke inside the lines of one speech
    const k = blocks.find(k => polys[i].filter(([x, y]) => k.lines.some(l => inside(x, y, l))).length >= 0.8 * polys[i].length);
    if (k) { k.m.push(i); taken.add(i); }
  }
  for (let i = 0; i < n; i++) {   // tails: thin, fairly straight (at most twice as long as from end to end), one end at a block
    if (taken.has(i)) continue;
    const p = polys[i], L = length(p), chord = Math.hypot(p[0][0] - p[p.length - 1][0], p[0][1] - p[p.length - 1][1]);
    if (L < 0.3 * H || L > 12 * H || Math.min(B[i].w, B[i].h) > 3 * H || L > 2 * chord + 0.5 * H) continue;
    const near = ([x, y], b) => x > b.x0 - 0.5 * H && x < b.x1 + 0.5 * H && y > b.y0 - 0.7 * H && y < b.y1 + 0.7 * H;
    const k = blocks.find(k => near(p[0], k.b) || near(p[p.length - 1], k.b));
    if (k) { k.m.push(i); taken.add(i); k.tail = (k.tail || 0) + 1; (k.tails = k.tails || []).push(i); }
  }
  // a tail stays in the picture, on every page: what looks like one may be part of the drawing, and
  // a page without it would lose that
  for (const k of blocks) for (const i of k.tails || []) { taken.delete(i); k.m.splice(k.m.indexOf(i), 1); }
  blocks = blocks.filter(k => k.m.length);
  for (const k of blocks) k.b = k.m.map(i => B[i]).reduce((a, c) => ({ x0: Math.min(a.x0, c.x0), y0: Math.min(a.y0, c.y0), x1: Math.max(a.x1, c.x1), y1: Math.max(a.y1, c.y1) }));
  blocks.sort((a, c) => (Math.abs(a.b.y0 - c.b.y0) < 2 * H ? a.b.x0 - c.b.x0 : a.b.y0 - c.b.y0));
  return { H, blocks, rest: [...Array(n).keys()].filter(i => !taken.has(i)) };
}

// What was taken for what, over the original: the picture grey, each block in its own colour
// parts: [{ polys, split, r }], a panel each (r its box, outlined in blue; its border, dropped, not drawn)
function classes(out, img, parts) {
  const col = ['#e33', '#26f', '#e90', '#a3c', '#0a8', '#c50', '#08c', '#d4a'];
  const x0 = img.x0 || 0, y0 = img.y0 || 0;
  const pl = p => p.map(([x, y]) => `${(x - x0).toFixed(1)},${(y - y0).toFixed(1)}`).join(' ');
  let g = '', j = 0;
  for (const { polys, split, r } of parts) {
    if (r) g += `<rect x="${r.x0 - x0}" y="${r.y0 - y0}" width="${r.x1 - r.x0}" height="${r.y1 - r.y0}" stroke="#7ad" stroke-dasharray="2 6"/>`;
    for (const i of split.rest) g += `<polyline points="${pl(polys[i])}" stroke="#999"/>`;
    for (const k of split.blocks) {
      const c = col[j % col.length], b = k.b;
      g += `<rect x="${b.x0 - x0 - 3}" y="${b.y0 - y0 - 3}" width="${b.x1 - b.x0 + 6}" height="${b.y1 - b.y0 + 6}" stroke="${c}" stroke-dasharray="6 4" opacity="0.6"/>`;
      g += `<text x="${b.x0 - x0}" y="${b.y0 - y0 - 6}" fill="${c}" stroke="none" font-size="${Math.max(12, split.H)}" font-family="Helvetica">${++j}</text>`;
      for (const i of k.m) g += `<polyline points="${pl(polys[i])}" stroke="${c}"/>`;
    }
  }
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${img.w}" height="${img.h}"><rect width="100%" height="100%" fill="#fff"/><g fill="none" stroke-width="${Math.max(1.5, img.w / 500)}">${g}</g></svg>`;
  fs.writeFileSync(path.join(out, 'classes.svg'), svg);
  execFileSync('rsvg-convert', ['-w', '1000', path.join(out, 'classes.svg'), '-o', path.join(out, 'classes.png')]);
  fs.unlinkSync(path.join(out, 'classes.svg'));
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
    else if (s.t === 't') { const x1 = s.xl + s.w, y0 = s.yc - s.h / 2, y1 = s.yc + s.h / 2; pts.push([s.xl, y0], [x1, y0], [s.xl, y1], [x1, y1]); mids.push([s.xl, y0], [x1, y1]); }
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
function setText(W, str) {
  const b = Buffer.from(str + '\0', 'utf8');
  new Uint8Array(W.memory.buffer, W.text_buf(), b.length).set(b);
}
// The recognised lines in the clock's font: each speech one cap height (70 % of its lines' boxes, less
// where a line would get wider than its box) and one left edge; characters the font lacks as their
// letter without the accent (the recognition reads 17TH as 17ȚH), else left out
function fontText(mod, split) {
  const W = new WebAssembly.Instance(mod, {}).exports;
  // Cyrillic and Greek look-alikes as Latin capitals (xkcd writes in capitals; the recognition reads
  // a small raised TH as тн even in English only)
  const look = { а: 'A', в: 'B', е: 'E', к: 'K', м: 'M', н: 'H', о: 'O', р: 'P', с: 'C', т: 'T', у: 'Y', х: 'X', і: 'I',
    А: 'A', В: 'B', Е: 'E', К: 'K', М: 'M', Н: 'H', О: 'O', Р: 'P', С: 'C', Т: 'T', У: 'Y', Х: 'X', І: 'I', Α: 'A', Β: 'B', Ε: 'E', Η: 'H', Ι: 'I', Κ: 'K', Μ: 'M', Ν: 'N', Ο: 'O', Ρ: 'P', Τ: 'T', Χ: 'X', Υ: 'Y', Ζ: 'Z' };
  const clean = str => [...str].map(c => look[c] || c).map(c => {
    if (c === ' ' || W.font_has(c.codePointAt(0))) return c;
    const base = c.normalize('NFD').replace(/[\u0300-\u036f]/g, '');
    return base && [...base].every(b => W.font_has(b.codePointAt(0))) ? base : c === '…' ? '...' : '';
  }).join('');
  const width = str => { setText(W, str); return W.text_width(1); };
  return split.blocks.map(k => {
    const ls = k.lines.slice().sort((a, c) => a.y0 - c.y0).map(l => ({ ...l, s: clean(l.text) }));
    const left = Math.min(...ls.map(l => l.x0));
    const spread = v => Math.max(...v) - Math.min(...v);   // left-aligned if the left edges vary less than the centres
    const flush = ls.length < 2 || spread(ls.map(l => l.x0)) <= spread(ls.map(l => (l.x0 + l.x1) / 2));
    const h = Math.min(...ls.map(l => Math.min(0.7 * (l.y1 - l.y0), (flush ? l.x1 - left : l.x1 - l.x0) / width(l.s))));
    const y0 = (ls[0].y0 + ls[0].y1) / 2, y1 = (ls[ls.length - 1].y0 + ls[ls.length - 1].y1) / 2;   // lines evenly spaced
    return ls.map((l, q) => {
      const w = width(l.s) * h;
      return { t: 't', s: l.s, xl: flush ? left : (l.x0 + l.x1 - w) / 2, yc: ls.length > 1 ? y0 + q * (y1 - y0) / (ls.length - 1) : y0, h, w, line: l };
    });
  });
}
function toOrbits(mod, shapes, screen, f = fit(shapes, screen)) {
  const W = new WebAssembly.Instance(mod, {}).exports, X = f.X, Y = f.Y;
  W.dl_begin(0, 0, 1); W.dl_round(screen === 'tube' ? W.tube_r() : 0); W.dl_gain(1, 1);
  const pic = shapes.map(s => s.t === 'l' ? { t: 'l', x1: X(s.x1), y1: Y(s.y1), x2: X(s.x2), y2: Y(s.y2) }
    : s.t === 't' ? { t: 't', s: s.s, x: X(s.xl + s.w / 2), y: Y(s.yc), h: s.h * f.k }
    : { t: 'e', cx: X(s.cx), cy: Y(s.cy), rx: s.rx * f.k, ry: s.ry * f.k });
  for (const s of pic) {
    if (s.t === 'l') W.dl_line(s.x1, s.y1, s.x2, s.y2);
    else if (s.t === 'e') W.dl_ellipse(s.cx, s.cy, s.rx, s.ry, 0xFF);
    else { setText(W, s.s); W.dl_text(s.x, s.y, s.h); }
  }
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
function preview(file, out, img, res, credit, screen, eps, name = 'preview', note = '') {
  const S = 300, P = 2 * S * 1.4, ih = Math.round(P * img.h / img.w), H = Math.max(P, ih) + 70;
  const cx0 = P + P / 2, cy0 = H / 2 - 10, hz = ORBIT_HZ / Math.max(1, res.orbits);
  let g = '';
  for (const it of res.items) g += `<path d="${orbitPath(it, S, cx0, cy0)}"/>`;
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="${2 * P}" height="${H}" font-family="Helvetica">
<defs><filter id="glow" x="-5%" y="-5%" width="110%" height="110%"><feGaussianBlur stdDeviation="2.2" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>
<rect width="100%" height="100%" fill="#111"/>
<rect x="10" y="${(H - 60 - ih) / 2}" width="${P - 20}" height="${ih}" fill="#fff"/>
<svg x="10" y="${(H - 60 - ih) / 2}" width="${P - 20}" height="${ih}" viewBox="${img.x0 || 0} ${img.y0 || 0} ${img.w} ${img.h}"><image xlink:href="${file}" width="${img.fw}" height="${img.fh}"/></svg>
${screen === 'tube' ? `<circle cx="${cx0}" cy="${cy0}" r="${1.3 * S}" fill="#010401" stroke="#333" stroke-width="10"/>` : `<rect x="${cx0 - S * 1.25}" y="${cy0 - S}" width="${S * 2.5}" height="${S * 2}" fill="#010401" stroke="#333" stroke-width="6"/>`}
<g fill="none" stroke="#8f8" stroke-width="1.6" filter="url(#glow)">${g}</g>
<text x="${P + 20}" y="${H - 38}" fill="#ccc" font-size="20">${res.items.length} shapes, ${res.orbits} orbits: ${hz >= 50 ? '50' : hz.toFixed(1)} Hz${res.orbits > BUDGET_50HZ ? ' (over 625: the frame stretches)' : ''} · tolerance ${eps.toFixed(2)} px${note}</text>
<text x="20" y="${H - 14}" fill="#999" font-size="16">${credit.replace(/&/g, '&amp;').replace(/</g, '&lt;')}</text>
</svg>`;
  const svgFile = path.join(out, name + '.svg');
  fs.writeFileSync(svgFile, svg);
  execFileSync('rsvg-convert', ['-w', '1600', svgFile, '-o', path.join(out, name + '.png')], { cwd: out });
  fs.unlinkSync(svgFile);
}

// The picture on every page, the speeches in reading order, as many a page as fit the budget. Every
// page has the same scale (fitted to all of it), so the picture stays put while the text changes. A
// speech too big for a page goes in parts between its lines, after a sentence where it can.
// One panel (polys, split: its strokes and speeches); returns its picture and pages, fitted to the screen.
function panelPages(polys, mod, split, first, log) {
  const eps = opt.eps;
  const vec = idx => vectorize(idx.map(i => polys[i]), eps, opt.min);
  const font = opt.font ? fontText(mod, split) : null;
  // each speech as its lines: the line's strokes (or its text in the font) and the tails nearest it
  const blockLines = split.blocks.map((k, j) => {
    const ls = k.lines.slice().sort((a, c) => a.y0 - c.y0), per = ls.map(() => []);
    const tails = new Set(k.tails || []);
    for (const i of k.m) {
      if (font && !tails.has(i)) continue;
      const b = box(polys[i]), y = (b.y0 + b.y1) / 2;
      let best = 0; ls.forEach((l, q) => { if (Math.abs(y - (l.y0 + l.y1) / 2) < Math.abs(y - (ls[best].y0 + ls[best].y1) / 2)) best = q; });
      per[best].push(i);
    }
    return ls.map((l, q) => ({ sh: vec(per[q]).concat(font ? [font[j][q]] : []), end: /[.!?]["')]*$/.test(l.text.trim()) }));
  });
  const pic = vec(split.rest), all = pic.concat(blockLines.flat().flatMap(l => l.sh));
  const f = fit(all, opt.screen), cost = sh => toOrbits(mod, sh, opt.screen, f).orbits;
  const units = [];
  blockLines.forEach((ls, j) => {
    const whole = ls.flatMap(l => l.sh), id = first + j + 1;
    if (cost(pic.concat(whole)) <= opt.budget || ls.length < 2) { units.push({ sh: whole, id: `${id}` }); return; }
    let part = [], n = 0;
    const flush = upto => { units.push({ sh: part.slice(0, upto).flatMap(l => l.sh), id: `${id}${'abcdefgh'[n++]}` }); part = part.slice(upto); };
    for (const l of ls) {
      if (part.length && cost(pic.concat(part.concat([l]).flatMap(x => x.sh))) > opt.budget) {
        let at = part.length; for (let q = part.length - 1; q > 0; q--) if (part[q - 1].end) { at = q; break; }
        if (!part[part.length - 1].end && at < part.length) flush(at); else flush(part.length);
      }
      part.push(l);
    }
    flush(part.length);
  });
  const groups = [];
  for (const u of units) {
    const last = groups[groups.length - 1];
    if (last && cost(pic.concat(last.sh, u.sh)) <= opt.budget) { last.sh.push(...u.sh); last.ids.push(u.id); }
    else groups.push({ sh: u.sh.slice(), ids: [u.id] });
  }
  if (!groups.length) groups.push({ sh: [], ids: [] });   // a panel without speech: one page, the picture
  split.blocks.forEach((k, j) => log(`speech ${first + j + 1}: "${k.lines.map(l => l.text).join(' / ')}"${k.tail ? ` (${k.tail} tail)` : ''}, ${cost(blockLines[j].flatMap(l => l.sh))} orbits`));
  log(`picture alone: ${split.rest.length} strokes, ${cost(pic)} orbits`);
  return { pic, groups, f };
}

// The comic's pages, panel after panel (parts: see classes); writes page-N.png, pages.png and lines.json
function pages(im, out, img, parts, mod) {
  const local = path.join(out, path.basename(im.file));
  if (path.resolve(im.file) !== local) fs.copyFileSync(im.file, local);
  classes(out, img, parts);
  console.log(`${im.credit}\n  ${img.w} x ${img.h} px, ${parts.length} panel(s)${parts.length > 1 ? ', each on its own, its border dropped' : ''}; text lines ${Math.max(...parts.map(p => p.split.H)).toFixed(0)} px high${opt.font ? ', in the clock font' : ''}`);
  const files = [], panels = [];
  let first = 0, n = 0;
  const total = parts.length;
  const done = parts.map((p, q) => {
    const log = s => console.log(`  ${total > 1 ? `panel ${q + 1}: ` : ''}${s}`);
    const res = panelPages(p.polys, mod, p.split, first, log);
    first += p.split.blocks.length;
    return res;
  });
  const count = done.reduce((s, d) => s + d.groups.length, 0);
  done.forEach(({ pic, groups, f }, q) => {
    const r = parts[q].r, view = r ? { ...img, x0: r.x0, y0: r.y0, w: r.x1 - r.x0, h: r.y1 - r.y0 } : img;
    groups.forEach(g => {
      const res = toOrbits(mod, pic.concat(g.sh), opt.screen, f), name = `page-${++n}`;
      const what = g.ids.length ? `speech ${g.ids.join(', ')}` : 'no speech';
      preview(path.basename(local), out, view, res, im.credit, opt.screen, opt.eps, name, ` · page ${n}/${count}${total > 1 ? `, panel ${q + 1}` : ''}: ${what}`);
      files.push(path.join(out, name + '.png'));
      console.log(`  page ${n}${total > 1 ? ` (panel ${q + 1})` : ''}: ${what}, ${res.orbits} orbits${res.orbits > opt.budget ? ' (over the budget: one line too big)' : ''}`);
    });
    panels.push({ picture: toOrbits(mod, pic, opt.screen, f).pic, pages: groups.map(g => toOrbits(mod, g.sh, opt.screen, f).pic) });
  });
  const sheet = path.join(out, 'pages.png');
  execFileSync('magick', [...files.map(f => ['(', f, '-crop', '800x10000+800+0', '+repage', ')']).flat(), '-background', '#111', '-gravity', 'center', '+append', '-resize', `${1200 * files.length}x`, sheet], { cwd: out });
  fs.writeFileSync(path.join(out, 'lines.json'), JSON.stringify({ num: im.num, title: im.title, credit: im.credit, screen: opt.screen, eps: opt.eps, panels }));
  console.log(`  ${path.join(out, 'classes.png')}\n  ${sheet}`);
}

// A strip's panels for --pages: the boxes between the white gutters (found in the PNG: for a trace its
// comic.png, scaled to the trace), only if there are several and each has its own border; else none
function stripPanels(im, img, polys, svg) {
  if (opt.panels === 'whole') return [];
  let png = img, sx = 1, sy = 1;
  if (svg) {
    const f = path.join(im.dir, 'comic.png');
    if (!fs.existsSync(f)) return [];
    png = readGrey(f); sx = img.w / png.w; sy = img.h / png.h;
  }
  const rs = panels(png).map(r => ({ x0: r.x0 * sx, x1: r.x1 * sx, y0: r.y0 * sy, y1: r.y1 * sy }));
  if (rs.length < 2) return [];
  const pad = 3 * Math.max(sx, sy);
  const inR = (r, x, y) => x > r.x0 - pad && x < r.x1 + pad && y > r.y0 - pad && y < r.y1 + pad;
  const framed = r => polys.some(p => p.every(([x, y]) => inR(r, x, y)) && isFrame(p, r.x1 - r.x0, r.y1 - r.y0, r.x0, r.y0));
  if (!rs.every(framed)) { if (opt.panels === 'split') console.log(`  ${rs.length} panels, not all with a border: the comic as a whole`); return []; }
  return rs;
}

(async () => {
  const im = await getImage();
  const out = opt.out ? path.resolve(opt.out) : im.dir;
  fs.mkdirSync(out, { recursive: true });
  const svg = /\.svg$/i.test(im.file);
  let img = readGrey(im.file);
  const fw = img.w, fh = img.h;
  const all = svg ? [] : panels(img);
  if (opt.panel) {
    if (!all[opt.panel - 1]) throw new Error(`panel ${opt.panel}: the comic has ${all.length}`);
    img = crop(img, all[opt.panel - 1]);
  }
  img.fw = fw; img.fh = fh;
  let polys = svg ? svgStrokes(fs.readFileSync(im.file, 'utf8')) : trace(thin(img));
  const polys0 = polys, framed = polys.filter(p => isFrame(p, img.w, img.h)).length;
  if (opt.frame === 'drop') polys = polys.filter(p => !isFrame(p, img.w, img.h));
  const mod = loadScope();
  let split = null, text = [];
  if (opt.pages || opt.font) {
    let src = opt.ocr ? path.resolve(opt.ocr) : null;
    if (!src && svg) { const d = path.join(path.dirname(im.file), 'dl', 'comic.png'); if (fs.existsSync(d)) src = d; }
    const lines = ocr(img, out, src);
    if (opt.pages) {   // a strip panel by panel: its strokes and text lines, without its border
      const rs = opt.panel ? [] : stripPanels(im, img, polys0, svg);
      if (!rs.length) return pages(im, out, img, [{ polys, split: splitText(polys, lines), r: null }], mod);
      const mid = b => [(b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2];
      const near = (r, [x, y]) => Math.max(r.x0 - x, x - r.x1, 0) + Math.max(r.y0 - y, y - r.y1, 0);
      const home = b => { const c = mid(b); let best = 0; rs.forEach((r, q) => { if (near(r, c) < near(rs[best], c)) best = q; }); return best; };
      const owner = polys0.map(p => home(box(p))), lineOwner = lines.map(home);
      return pages(im, out, img, rs.map((r, q) => {
        const ps = polys0.filter((p, i) => owner[i] === q && !isFrame(p, r.x1 - r.x0, r.y1 - r.y0, r.x0, r.y0));
        return { polys: ps, split: splitText(ps, lines.filter((_, i) => lineOwner[i] === q)), r };
      }), mod);
    }
    split = splitText(polys, lines);
  }
  if (opt.font) {   // the speech strokes out (their tails stay), the recognised lines in their place
    const keep = new Set(split.rest.concat(split.blocks.flatMap(k => k.tails || [])));
    polys = polys.filter((_, i) => keep.has(i));
    text = fontText(mod, split).flat();
    console.log(`  text: ${text.map(t => t.s).join(' / ')}`);
  }
  let eps = opt.eps, res, shapes;
  for (;;) {
    shapes = vectorize(polys, eps, opt.min).concat(text);
    res = toOrbits(mod, shapes, opt.screen);
    if (res.orbits <= opt.budget || eps > 7 * opt.eps) break;
    eps *= 1.25;
  }
  const local = path.join(out, path.basename(im.file));
  if (path.resolve(im.file) !== local) fs.copyFileSync(im.file, local);
  preview(path.basename(local), out, img, res, im.credit, opt.screen, eps);
  fs.writeFileSync(path.join(out, 'lines.json'), JSON.stringify({ credit: im.credit, screen: opt.screen, eps, shapes: res.pic }, null, 0));
  const hz = ORBIT_HZ / Math.max(1, res.orbits);
  console.log(`${im.credit}\n  ${all.length} panel(s)${opt.panel ? `, panel ${opt.panel}` : ''}${framed && opt.frame === 'drop' ? ', border dropped' : ''}; ${img.w} x ${img.h} px, ${polys.length} strokes traced -> ${shapes.length} shapes (${shapes.filter(s => s.t === 'e').length} circles${text.length ? `, ${text.length} text lines` : ''}), tolerance ${eps.toFixed(2)} px`);
  console.log(`  ${res.orbits} orbits a frame: ${hz >= 50 ? '50 Hz' : hz.toFixed(1) + ' Hz (over the 625 of 50 Hz)'}${res.dropped ? `, ${res.dropped} shapes dropped (list full)` : ''}`);
  console.log(`  ${path.join(out, 'preview.png')}`);
})().catch(e => { console.error(e.message); process.exit(1); });
