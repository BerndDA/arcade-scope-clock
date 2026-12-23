#!/usr/bin/env node
// make comics: the xkcd comics in a list, converted (simulator/tools/comic.js: the text apart from the
// picture with macOS's text recognition, in the clock's font, as pages of at most 625 orbits) and
// packed into one file, in the format firmware/common/scope/comic.c reads (make serve takes it apart again).
//
//   node tools/pack_comics.js <list> <out.bin> [<max bytes>]
//
// The list: one comic a line, its number and options for comic.js (--panels whole, --budget 600, ...);
// a strip of framed panels comes panel by panel, each without its border;
// # starts a comment. With autotrace installed the comics are traced with it (--trace); the
// conversions are kept in build/comics/xkcd-N/ (preview pictures there), delete one to redo it.
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');

const [listFile, outFile, maxArg] = process.argv.slice(2);
if (!listFile || !outFile) { console.error('usage: node tools/pack_comics.js <list> <out.bin> <max bytes>'); process.exit(1); }
const ROOT = path.join(__dirname, '..', '..', '..'), max = Number(maxArg || 0x40000);
const COMIC = path.join(ROOT, 'simulator', 'tools', 'comic.js');
let autotrace = true;
try { execFileSync('which', ['autotrace'], { stdio: 'ignore' }); } catch { autotrace = false; }

// The font, to keep a title to the characters it has
const ctx = {}; vm.createContext(ctx);
vm.runInContext(fs.readFileSync(path.join(ROOT, 'simulator', 'js', 'scope-wasm.js'), 'utf8').replace(/^const /m, 'var '), ctx);
const W = new WebAssembly.Instance(new WebAssembly.Module(Buffer.from(ctx.SCOPE_WASM, 'base64')), {}).exports;
const clean = str => [...str].map(c => {
  if (c === ' ' || W.font_has(c.codePointAt(0))) return c;
  const base = c.normalize('NFD').replace(/[̀-ͯ]/g, '');
  return base && [...base].every(b => W.font_has(b.codePointAt(0))) ? base : '';
}).join('').trim();

// The pack: see comic.c
const parts = [];
const u8 = v => parts.push(Buffer.from([v & 255]));
const u16 = v => { const b = Buffer.alloc(2); b.writeUInt16LE(v); parts.push(b); };
const co = v => { const b = Buffer.alloc(2); b.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(v * 16384)))); parts.push(b); };
const str = s => { let b = Buffer.from(s, 'utf8'); if (b.length > 255) b = b.subarray(0, 255); u8(b.length); parts.push(b); };
function list(shapes) {
  u16(shapes.length);
  for (const s of shapes) {
    if (s.t === 'l') { u8(0); co(s.x1); co(s.y1); co(s.x2); co(s.y2); }
    else if (s.t === 'e') { u8(1); co(s.cx); co(s.cy); co(s.rx); co(s.ry); }
    else { u8(2); co(s.x); co(s.y); co(s.h); str(s.s); }
  }
}

const entries = fs.readFileSync(listFile, 'utf8').split('\n').map(l => l.replace(/#.*/, '').trim()).filter(Boolean);
const comics = [];
for (const line of entries) {
  const [num, ...extra] = line.split(/\s+/);
  const args = [COMIC, num, '--pages', '--font', ...(autotrace ? ['--trace'] : []), ...extra];
  let log;
  try { log = execFileSync('node', args, { encoding: 'utf8', stdio: ['ignore', 'pipe', 'inherit'] }); }
  catch { console.error(`xkcd ${num}: conversion failed, left out`); continue; }
  const j = JSON.parse(fs.readFileSync(path.join(ROOT, 'build', 'comics', 'xkcd-' + num, 'lines.json'), 'utf8'));
  const orbits = [...log.matchAll(/page \d+(?: \(panel \d+\))?: .*?, (\d+) orbits/g)].map(m => +m[1]);
  comics.push({ j, orbits });
}

const start = 8 + 4 * comics.length, offsets = [];
const head = parts.length;
for (const { j } of comics) {
  offsets.push(start + parts.slice(head).reduce((s, b) => s + b.length, 0));
  u16(j.num); str(clean(j.title || '')); u8(j.panels.length);
  for (const pn of j.panels) { list(pn.picture); u8(pn.pages.length); for (const p of pn.pages) list(p); }
}
const hdr = Buffer.alloc(start);
hdr.write('CMX2', 0, 'latin1'); hdr.writeUInt16LE(comics.length, 4);
offsets.forEach((o, i) => hdr.writeUInt32LE(o, 8 + 4 * i));
const bin = Buffer.concat([hdr, ...parts.slice(head)]);
for (const [i, { j, orbits }] of comics.entries()) {
  const size = (i + 1 < offsets.length ? offsets[i + 1] : bin.length) - offsets[i];
  const pages = j.panels.reduce((n, pn) => n + pn.pages.length, 0), panels = j.panels.length > 1 ? ` in ${j.panels.length} panels` : '';
  console.log(`xkcd ${String(j.num).padStart(4)} ${clean(j.title).padEnd(28)} ${pages} page(s)${panels}, ${orbits.join(' + ')} orbits, ${size} bytes${orbits.some(o => o > 625) ? '  (a page over 625 orbits: it flickers)' : ''}`);
}
if (bin.length > max) { console.error(`${bin.length} bytes: more than the ${max} the flash has for comics`); process.exit(1); }
fs.mkdirSync(path.dirname(outFile), { recursive: true });
fs.writeFileSync(outFile, bin);
console.log(`${comics.length} comics, ${bin.length} bytes of ${max} -> ${outFile}`);
