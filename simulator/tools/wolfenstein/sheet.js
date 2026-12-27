// Each of the game's wall pictures and sprites with the lines drawn for it beside it, for still.js --sheet
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const { png } = require('../orbit-game/orbits');
const { WOLF, DATA } = require('./build');
module.exports = (host, OUT, RUN) => {
  const file = path.join(OUT, `sheet-${process.pid}.txt`);
  execFileSync(host, [file, 'sheet', '--', '--configdir', RUN, '--nowait', '--tedlevel', '0'], { cwd: DATA, stdio: 'ignore', timeout: 20000 });
  const all = fs.readFileSync(file, 'utf8').trim().split('\n').map(l => { const [kind, page, ...v] = l.split(' '); return { kind, page: +page, v: v.map(Number) }; }); fs.unlinkSync(file);
  const vs = fs.readFileSync(path.join(DATA, 'VSWAP.WL1')), at = i => vs.readUInt32LE(6 + 4 * i);
  const pal = [...fs.readFileSync(path.join(WOLF, 'intenseflow', 'src', 'wolfpal.inc'), 'utf8').matchAll(/RGB\(\s*(\d+),\s*(\d+),\s*(\d+)\)/g)].map(m => [1, 2, 3].map(i => m[i] * 255 / 63 | 0));
  for (const [kind, K, cols] of [['wall', 3, 4], ['sprite', 2, 8], ['weapon', 3, 5]]) {
    const seen = new Set(), list = all.filter(a => a.kind === kind && !(kind === 'wall' && a.page < 98 && a.page & 1 && a.page !== 41 && a.page !== 43) && !seen.has(a.page) && seen.add(a.page) && at(a.page));
    const C = 64 * K, G = 6, W = cols * (2 * C + 3 * G), H = Math.ceil(list.length / cols) * (C + 2 * G), b = Buffer.alloc(W * H * 3, 44);
    list.forEach((a, n) => {
      const X = (n % cols) * (2 * C + 3 * G) + G, Y = (n / cols | 0) * (C + 2 * G) + G, o = at(a.page);
      const put = (x, y, c) => { const q = 3 * ((Y + y) * W + X + x); b[q] = c[0]; b[q + 1] = c[1]; b[q + 2] = c[2]; };
      const dot = (x, y, c) => { for (let j = 0; j < K; j++) for (let i = 0; i < K; i++) put(x * K + i, y * K + j, c); };
      if (kind === 'wall') for (let x = 0; x < 64; x++) for (let y = 0; y < 64; y++) dot(x, y, pal[vs[o + 64 * x + y]]);
      else for (let l = vs.readUInt16LE(o), x = l; x <= vs.readUInt16LE(o + 2); x++) for (let p = o + vs.readUInt16LE(o + 4 + 2 * (x - l)); vs.readUInt16LE(p); p += 6) for (let y = vs.readUInt16LE(p + 4) / 2; y < vs.readUInt16LE(p) / 2; y++) dot(x, y, pal[vs[o + ((vs.readUInt16LE(p + 2) + y) & 0xffff)]]);
      const lit = new Float32Array(C * C);
      for (let i = 0; i < a.v.length; i += 4) {
        const [x1, y1, x2, y2] = a.v.slice(i, i + 4).map(z => z * K), dx = x2 - x1, dy = y2 - y1, len = dx * dx + dy * dy || 1;
        for (let y = Math.max(0, Math.min(y1, y2) - 2 | 0); y < Math.min(C, Math.max(y1, y2) + 3); y++) for (let x = Math.max(0, Math.min(x1, x2) - 2 | 0); x < Math.min(C, Math.max(x1, x2) + 3); x++) {
          const t = Math.max(0, Math.min(1, ((x + .5 - x1) * dx + (y + .5 - y1) * dy) / len)), d = Math.hypot(x + .5 - x1 - t * dx, y + .5 - y1 - t * dy);
          lit[y * C + x] = Math.max(lit[y * C + x], Math.min(1, Math.max(0, 1.6 - d)));
        }
      }
      for (let y = 0; y < C; y++) for (let x = 0; x < C; x++) { const l = lit[y * C + x]; put(x + C + G, y, [8 + 130 * l, 10 + 245 * l, 8 + 150 * l]); }
    });
    png(b, W, H, path.join(OUT, `sheet-${kind}s.png`));
    console.log(`${path.join(OUT, `sheet-${kind}s.png`)}: ${list.length}`);
  }
};
