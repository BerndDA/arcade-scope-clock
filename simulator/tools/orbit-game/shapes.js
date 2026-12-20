// Sprite-to-orbit: the original game's picture as a list of shapes for the circle generator.
//   node shapes.js poses          every pose of Giana and the enemies as strokes: poses.png
//   node shapes.js stills         the captured scenes: still-<name>.png, with the orbit counts
//   node shapes.js film           the whole recorded run beside the original: film.mp4
//   node shapes.js poses 66 c0    the other sprites by number
//   node shapes.js sheet          every sprite VICE showed (sprites.py) beside its orbits: sheet-giana.png, sheet-others.png
//   node shapes.js sheet bubble   Bubble Bobble's (bubble_sprites), through the firmware's sprite tracer: sheet-bubble.png
//   ... --scope                   for a scope's +-1 (gain 0.74) instead of the DG7-74A
// The shapes come from VICE's video/scopegame.c (the submodule), run through the firmware's picture code.
// Reads what capture.py put into build/orbit-game (game data: not in the repo).
const fs = require('fs'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');
const ROOT = path.join(__dirname, '..', '..', '..'), DIR = path.join(ROOT, 'build', 'orbit-game');
const mem = fs.readFileSync(path.join(DIR, 'g.mem')), cap = JSON.parse(fs.readFileSync(path.join(DIR, 'cap.json')));

// ---------------------------------------------------------------- the game's state to shapes
// VICE's own code (vice/vice/src/video/scopegame.c), built for here: what the clock gets is what is drawn
const VICE = path.join(ROOT, 'vice', 'vice', 'src'), HOST = path.join(DIR, 'shapes_host');
execFileSync('cc', ['-std=c99', '-O2', '-Wall', '-Wextra', '-I' + VICE, path.join(__dirname, 'shapes_host.c'), path.join(VICE, 'video', 'scopegame.c'), '-o', HOST]);
function pack(st) {   // struct scopegame_state: the VIC-II's registers, $DD00, $C000 - $FFFF
  const b = Buffer.alloc(0x30 + 0x4000 + 1), scr = 0x30 + 0x800;
  mem.copy(b, 0x30, 0xC000, 0x10000);
  if (st.punk) mem.copy(b, 0x30 + 0xC00, 0xA080, 0xAA80);   // after the first item: what the game swaps in at $14A3
  for (const q of st.put || []) Buffer.from(q.data).copy(b, 0x30 + q.ptr * 64);   // sprites of another stage
  Buffer.from(st.screen).copy(b, scr);
  b[0x18] = 0x20; b[0x16] = st.xs;   // (the sky's own scroll isn't in the recording)
  for (const q of st.sprites) { b[0x15] |= 1 << q.n; b[2 * q.n] = q.x & 255; b[0x10] |= (q.x >> 8) << q.n; b[2 * q.n + 1] = q.y; b[0x1c] |= q.mc << q.n; b[0x27 + q.n] = q.col; b[scr + 0x3f8 + q.n] = q.ptr; }
  return b;
}
function shapes(states) {   // each: [{t: 'l' | 'e', mask, part, v}], in picture units, or null
  const o = execFileSync(HOST, { input: Buffer.concat(states.map(pack)), maxBuffer: 1 << 30 }); let p = 0;
  return states.map(() => {
    const n = o.readInt32LE(p); p += 4; if (n < 0) return null;
    return Array.from({ length: n }, () => { const s = { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(i => o.readFloatLE(p + 4 + 4 * i)) }; p += 20; return s; });
  });
}

// ---------------------------------------------------------------- to orbits, by the firmware's picture code
const ctx = {}; vm.createContext(ctx);
vm.runInContext(fs.readFileSync(path.join(ROOT, 'simulator', 'js', 'scope-wasm.js'), 'utf8').replace(/^const /m, 'var '), ctx);
const W = new WebAssembly.Instance(new WebAssembly.Module(Buffer.from(ctx.SCOPE_WASM, 'base64')), {}).exports;
// The output's gain: the DG7-74A's (the controller's default). A centre lies within +-1 of the outputs, so at
// gain 1 (DG7-32, a scope) nothing can be centred beyond +-1: there the picture has to be smaller (--scope)
const SCOPE = process.argv.includes('--scope');
const GX = SCOPE ? .74 : W.tube_gain(1, 0), GY = SCOPE ? .74 : W.tube_gain(1, 1);
const TUBE = 1.3, SETTLE = 4, SLEW = 450, BRIGHT = 3;
function orbits(shapes, round = TUBE) {   // counts: Giana, enemies, playfield, background (dim)
  W.dl_begin(0, 0, 1); W.dl_round(round); W.dl_gain(GX, GY);
  const part = [], counts = [0, 0, 0, 0];
  const read = () => {
    const n = W.dl_count(), sz = W.dl_item_size(), v = new DataView(W.memory.buffer, W.dl_items(), n * sz), it = [];
    for (let i = 0; i < n; i++) { const o = i * sz; it.push({ mux: v.getUint8(o + 8), mask: v.getUint8(o + 9), rep: v.getUint8(o + 10), len: v.getFloat32(o + 12, true), ax: v.getUint16(o, true) / 65535 * .96 / GX, ay: v.getUint16(o + 2, true) / 65535 * .96 / GY, px: v.getUint16(o + 4, true), py: v.getUint16(o + 6, true) }); }
    return it;
  };
  for (const s of shapes) {
    if (s.t === 'e') W.dl_ellipse(...s.v, s.mask); else W.dl_line(...s.v);
    while (part.length < W.dl_count()) part.push(s.part);
  }
  const items = read(); items.forEach((i, n) => { i.rep = Math.max(1, Math.min(16, Math.round(i.len / .45 * (part[n] !== 3 ? BRIGHT : i.mux ? 1 : 2)))); counts[part[n]] += i.rep; });   // scope_dl.bright
  let dark = 0, last = items[items.length - 1];
  for (const i of items) { if (last && Math.max(Math.abs(i.px - last.px), Math.abs(i.py - last.py)) > (SETTLE + 1) * SLEW) dark++; last = i; }   // stream.c, long_jump
  return { items, counts, dark, lit: items.reduce((s, i) => s + i.rep, 0) };
}
// The phosphor: every orbit leaves the same light, spread over its path in time (bright where the beam is slow)
function phosphor(r, N, tube = true, half = 1.36) {
  const A = new Float32Array(N * N), S = N / 2 / half, sig = 0.0065 * S, R = Math.ceil(3 * sig);
  for (const it of r.items) {
    const cx = (it.px / 4095 * 2 - 1) / GX, cy = (it.py / 4095 * 2 - 1) / GY, steps = Math.max(64, Math.ceil(Math.max(it.ax, it.ay) * S * 4) & ~7);
    for (let j = 0; j < steps; j++) {
      if (!(it.mask >> (j * 8 / steps | 0) & 1)) continue;
      const p = (j + .5) / steps * 2 * Math.PI, x = -Math.cos(p) * it.ax, y = it.mux === 0 ? Math.sin(p) * it.ay : it.mux === 1 ? -Math.cos(p) * it.ay : it.mux === 2 ? Math.cos(p) * it.ay : 0;
      const u = N / 2 + (cx + x) * S, v = N / 2 - (cy + y) * S, e = it.rep / steps;
      for (let b = Math.max(0, Math.floor(v) - R); b <= Math.min(N - 1, v + R); b++) for (let a = Math.max(0, Math.floor(u) - R); a <= Math.min(N - 1, u + R); a++)
        A[b * N + a] += e * Math.exp(-((a + .5 - u) ** 2 + (b + .5 - v) ** 2) / (2 * sig * sig));
    }
  }
  const out = Buffer.alloc(N * N * 3);
  const ref = 0.09;   // a stroke at the list's usual brightness comes out at a third, at 3 times it at two thirds
  for (let i = 0; i < N * N; i++) {
    const x = (i % N + .5 - N / 2) / S, y = (N / 2 - (i / N | 0) - .5) / S, rr = Math.hypot(x, y), l = 1 - Math.exp(-A[i] / ref);
    const bg = tube ? (rr > 1.3 && rr < 1.325 ? 60 : rr > 1.3 ? 18 : 6) : 6;
    out[3 * i] = Math.min(255, bg + 150 * l * l); out[3 * i + 1] = Math.min(255, bg + 250 * l); out[3 * i + 2] = Math.min(255, bg + 165 * l * l);
  }
  return out;
}
const png = (rgb, w, h, f) => execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${w}x${h}`, '-i', '-', f], { input: rgb });

const cmd = process.argv[2];
if (cmd === 'poses') {
  // each alone on an empty screen with a status line, enlarged
  const screen = Array(1000).fill(0); [61, 62, 69, 70, 75, 76].forEach(i => { screen[i] = 0x30; });
  const at = (n, ptr, mc, col) => ({ n, ptr, mc, col, x: 24 + 100, y: 50 + 100 }), K = .0135, names = [], sts = [];
  for (let p = 0x30; p <= 0x5A; p += 3) { names.push(p.toString(16)); sts.push([0, 1, 2].map(i => at(i, p + i, i < 2, [7, 6, 1][i]))); }
  const hero = [0, 1, 2].map(i => ({ ...at(i, 0x30 + i, i < 2, [7, 6, 1][i]), y: 240 }));   // (below the screen: not drawn, but the view follows her)
  const list = process.argv.slice(3).filter(a => a[0] !== '-').map(a => parseInt(a, 16));
  for (const p of list.length ? list : [0x66, 0x6A, 0x6E, 0x71, 0x77, 0x78, 0x85, 0x8A, 0x92, 0x94, 0x95, 0x96, 0x9A, 0xA4, 0xB0, 0xB5, 0xB9, 0xC0, 0xC1, 0xC2, 0xC3, 0xC6]) { names.push(p.toString(16)); sts.push([...hero, at(3, p, 1, 1)]); }
  for (let p = 0x30; p < 0x5A; p += 3) { names.push(p.toString(16) + ' punk'); sts.push([0, 1, 2].map(i => ({ ...at(i, p + i, i < 2, [7, 6, 1][i]), punk: true }))); }
  const N = 300, C = 8, all = shapes(sts.map(sprites => ({ screen, xs: 0, sprites, punk: sprites[0].punk }))), Rr = Math.ceil(all.length / C), out = Buffer.alloc(C * N * Rr * N * 3), t = [];
  all.forEach((s, i) => {
    const Z = .07 / K, cx = -22 * K, cy = -.8 + 64 * K;   // the sprite's middle
    const big = s.map(o => ({ ...o, v: o.t === 'l' ? o.v.map((v, j) => (v - (j & 1 ? cy : cx)) * Z) : [(o.v[0] - cx) * Z, (o.v[1] - cy) * Z, o.v[2] * Z, o.v[3] * Z] }));
    const a = phosphor(orbits(big, 0), N, false, 1); t.push(`${names[i]}: ${orbits(s).lit}`);
    for (let y = 0; y < N; y++) a.copy(out, ((i / C | 0) * N + y) * C * N * 3 + (i % C) * N * 3, y * N * 3, (y + 1) * N * 3);
  });
  png(out, C * N, Rr * N, path.join(DIR, 'poses.png')); console.log('orbits at game size:', t.join(', '));
} else if (cmd === 'sheet') {
  // Each sprite three times at the same size: the C64's pixels, the orbits, and the orbits over the pixels.
  // sheet: Giana's (sprites.py, through scopegame.c); sheet bubble: Bubble Bobble's (bubble_sprites, through the
  // firmware's sprite tracer, firmware/common/scope/sprite.c)
  const bubble = process.argv[3] === 'bubble';
  const PAL = [[0, 0, 0], [255, 255, 255], [150, 40, 40], [90, 210, 200], [160, 60, 165], [75, 170, 70], [50, 45, 160], [215, 220, 105], [160, 95, 40], [105, 70, 0], [200, 110, 105], [95, 95, 95], [140, 140, 140], [155, 230, 150], [120, 115, 220], [180, 180, 180]];
  // the C64's picture of a sprite: 24 x 24, colour index or -1 (as put_sprite in scopegame.c, with the real colours)
  const pixels = (layers) => {
    const px = Array.from({ length: 24 }, () => Array(24).fill(-1));
    for (const { data, mc, col, dy, mc1, mc2 } of layers) for (let y = 0; y < 21 && y + dy < 24; y++) {
      const v = data[3 * y] << 16 | data[3 * y + 1] << 8 | data[3 * y + 2];
      for (let x = 0; x < 24; x++) {
        const b = mc ? v >> (22 - (x & ~1)) & 3 : (v >> (23 - x) & 1) * 2;
        if (b) px[y + dy][x] = b === 1 ? mc1 : b === 3 ? mc2 : col;
      }
    }
    return px;
  };
  const hex = p => '$' + p.toString(16).toUpperCase().padStart(2, '0');
  const P = 220, Q = 8, U = Q / (P / 2), GAP = 14, LAB = 26, CELL = 3 * P + 2 * 4, C = 3;   // Q screen pixels per C64 pixel, U picture units
  const sheets = {};
  if (!bubble) {
    const sp = JSON.parse(fs.readFileSync(path.join(DIR, 'sprites.json'))), [mc1, mc2] = sp.mc, K = .0135, Z = U / K;
    const screen = Array(1000).fill(0); [61, 62, 69, 70, 75, 76].forEach(i => { screen[i] = 0x30; });
    const at = (n, ptr, mc, col) => ({ n, ptr, mc, col, x: 24 + 100, y: 50 + 100 });
    const hero = [0, 1, 2].map(i => ({ ...at(i, 0x30 + i, i < 2, [7, 6, 1][i]), y: 240 }));   // (below the screen, as in poses)
    const lists = {
      giana: sp.giana.filter(g => !g.magic && !(g.punk && g.ptr >= 0x5A)).map(g => ({   // (the cloud: the clock draws a star; $5A has no second set)
        label: `${hex(g.ptr)}${g.punk ? ' punk' : ''}`, part: 0, rows: 23,
        px: pixels([2, 1, 0].map(i => ({ data: g.data[i], mc: i < 2, col: [7, 6, 1][i], dy: i, mc1, mc2 }))),   // sprite 0 on top
        st: { screen, xs: 0, sprites: [0, 1, 2].map(i => at(i, g.ptr + i, i < 2, [7, 6, 1][i])), put: g.data.map((data, i) => ({ ptr: g.ptr + i, data })) },
      })),
      others: [...sp.others].sort((a, b) => a.ptr - b.ptr || a.stage - b.stage).map(q => ({
        label: `${hex(q.ptr)} stage ${q.stage}${q.mc ? ' mc' : ''}${q.xx || q.yx ? ' expanded' : ''}${q.ptr === 0x92 || q.ptr === 0x93 ? ' (owl: by hand)' : q.ptr >= 0xB5 && q.ptr <= 0xB8 ? ' (piranha: by hand)' : ''}`,
        px: pixels([{ data: q.data, mc: q.mc, col: q.col, dy: 0, mc1: q.mc1, mc2: q.mc2 }]), part: 1, rows: 21,
        st: { screen, xs: 0, sprites: [...hero, at(3, q.ptr, q.mc, q.col)], put: [{ ptr: q.ptr, data: q.data }] },
      })),
    };
    for (const [name, list] of Object.entries(lists)) {
      const all = shapes(list.map(e => e.st));
      sheets[name] = list.map((e, i) => {
        const s = (all[i] || []).filter(o => o.part === e.part);   // the sprite's own shapes
        // the panel's middle is the point (12, 12) of the sprite: cx, cy of poses
        const cx = -22 * K, cy = -.8 + 64 * K, big = s.map(o => ({ ...o, v: o.t === 'l' ? o.v.map((v, j) => (v - (j & 1 ? cy : cx)) * Z) : [(o.v[0] - cx) * Z, (o.v[1] - cy) * Z, o.v[2] * Z, o.v[3] * Z] }));
        return { ...e, big, game: s };
      });
    }
  } else {
    const sp = JSON.parse(fs.readFileSync(path.join(DIR, 'bubble-sprites.json'))).filter(q => q.ptr).sort((a, b) => (a.fig > 1) - (b.fig > 1) || a.what - b.what || a.ptr - b.ptr);
    const SC = path.join(ROOT, 'firmware', 'common', 'scope'), TR = path.join(DIR, 'sprite_host');
    execFileSync('cc', ['-std=c11', '-O2', '-Wall', '-Wextra', '-I' + SC, path.join(__dirname, 'sprite_host.c'), path.join(SC, 'sprite.c'), path.join(SC, 'dlist.c'), '-lm', '-o', TR]);
    const o = execFileSync(TR, { input: Buffer.concat(sp.map(q => Buffer.from([...q.data, q.mc, q.col, q.mc1, q.mc2]))) });
    const WHAT = { 0: 'off', 1: 'player', 2: 'monster', 10: 'angry', 11: 'knocked out', 14: 'hit', 16: 'safe', 18: 'item' };
    let p = 0;
    sheets.bubble = sp.map(q => {
      const n = o.readInt32LE(p), s = []; p += 4;
      for (let i = 0; i < n; i++, p += 20) s.push([0, 1, 2, 3, 4].map(j => o.readFloatLE(p + 4 * j)));
      // pixels from the top left to picture units around (12, 12), at the panel's size u: inner borders dim (part 3)
      const to = u => s.map(([k, a, b, c, d]) => k === 2 ? { t: 'e', mask: 255, part: 1, v: [(a - 12) * u, (12 - b) * u, c * u, d * u] }
        : { t: 'l', part: k ? 3 : 1, v: [(a - 12) * u, (12 - b) * u, (c - 12) * u, (12 - d) * u] });
      return {
        label: `${hex(q.ptr)} ${q.fig < 2 ? 'player' : 'figure ' + q.fig} ${WHAT[q.what] || 'state ' + q.what} pose ${q.pose}`,
        px: pixels([{ data: q.data, mc: q.mc, col: q.col, dy: 0, mc1: q.mc1, mc2: q.mc2 }]), rows: 21, big: to(U), game: to(.0085),
      };
    });
  }
  for (const [name, list] of Object.entries(sheets)) {
    const R = Math.ceil(list.length / C), w = C * CELL + (C + 1) * GAP, h = R * (P + LAB + GAP) + GAP;
    const out = Buffer.alloc(w * h * 3, 24), labels = [];
    const put = (x0, y0, rgb) => { for (let y = 0; y < P; y++) rgb.copy(out, ((y0 + y) * w + x0) * 3, y * P * 3, (y + 1) * P * 3); };
    list.forEach((e, i) => {
      const x0 = GAP + (i % C) * (CELL + GAP), y0 = GAP + (i / C | 0) * (P + LAB + GAP) + LAB;
      const orb = phosphor(orbits(e.big, 0), P, false, 1), c64 = Buffer.alloc(P * P * 3, 6), both = Buffer.from(orb);
      for (let y = 0; y < P; y++) for (let x = 0; x < P; x++) {
        const sx = Math.floor((x - P / 2) / Q) + 12, sy = Math.floor((y - P / 2) / Q) + 12, c = sx >= 0 && sx < 24 && sy >= 0 && sy < 24 ? e.px[sy][sx] : -1, o = (y * P + x) * 3;
        const grid = (x - P / 2) % Q === 0 || (y - P / 2) % Q === 0;
        if (c >= 0) for (let k = 0; k < 3; k++) { c64[o + k] = grid ? PAL[c][k] * .8 : PAL[c][k]; both[o + k] = Math.max(orb[o + k], PAL[c][k] * .35); }
        else if (grid && sx >= 0 && sx < 24 && sy >= 0 && sy < e.rows) for (let k = 0; k < 3; k++) c64[o + k] = 22;
      }
      put(x0, y0, c64); put(x0 + P + 4, y0, orb); put(x0 + 2 * P + 8, y0, both);
      labels.push(`<text x="${x0 + 2}" y="${y0 - 8}">${e.label} · ${e.game.length} shapes, ${orbits(e.game).lit} orbits</text>`);
    });
    const raw = path.join(DIR, `sheet-${name}-raw.png`), f = path.join(DIR, `sheet-${name}.png`);
    png(out, w, h, raw);
    const svg = `<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="${w}" height="${h}">` +
      `<image width="${w}" height="${h}" xlink:href="data:image/png;base64,${fs.readFileSync(raw).toString('base64')}"/>` +
      `<g font-family="Helvetica" font-size="15" fill="#cfe">${labels.join('')}</g></svg>`;
    execFileSync('rsvg-convert', ['-o', f], { input: svg, maxBuffer: 1 << 30 }); fs.unlinkSync(raw);
    console.log(`${f}: ${list.length} sprites`);
  }
} else if (cmd === 'stills') {
  const names = process.argv.slice(3).filter(a => a[0] !== '-'), list = names.length ? names : ['gap', 'jump', 'hit', 'owl'];
  shapes(list.map(n => cap.stills[n])).forEach((s, i) => {
    const r = orbits(s), tot = r.lit + r.dark;
    png(phosphor(r, 900), 900, 900, path.join(DIR, `still-${list[i]}.png`));
    console.log(`${list[i]}: ${tot} orbits (Giana ${r.counts[0]}, enemies ${r.counts[1]}, playfield ${r.counts[2]}, background ${r.counts[3]}, blank moves ${r.dark}), ${r.items.length} shapes, ${tot <= 625 ? '50 Hz with ' + (625 - tot) + ' to spare' : (31250 / tot).toFixed(1) + ' Hz'}`);
  });
}
else if (cmd === 'film') {   // the recorded run beside the original: film.mp4
  const film = JSON.parse(fs.readFileSync(path.join(DIR, 'film.json'))), raw = fs.readFileSync(path.join(DIR, 'film.raw')), N = 600, w = 900;
  const PAL = [[0, 0, 0], [255, 255, 255], [150, 40, 40], [90, 210, 200], [160, 60, 165], [75, 170, 70], [50, 45, 160], [215, 220, 105], [160, 95, 40], [105, 70, 0], [200, 110, 105], [95, 95, 95], [140, 140, 140], [155, 230, 150], [120, 115, 220], [180, 180, 180]];
  const ff = require('child_process').spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${w + N}x${N}`, '-r', '50', '-i', '-', '-pix_fmt', 'yuv420p', '-crf', '20', path.join(DIR, 'film.mp4')], { stdio: ['pipe', 'inherit', 'inherit'] });
  (async () => {
    const tot = [], all = shapes(film);
    for (let i = 0; i < film.length; i++) {
      const r = orbits(all[i]), a = phosphor(r, N), out = Buffer.alloc((w + N) * N * 3, 16);
      tot.push(r.lit + r.dark);
      const S = w / 320;
      for (let y = 0; y < N; y++) {
        const sy = Math.floor((y - (N - 200 * S) / 2) / S);
        if (sy >= 0 && sy < 200) for (let x = 0; x < w; x++) { const p = PAL[raw[i * 64000 + sy * 320 + (x / S | 0)] & 15], o = (y * (w + N) + x) * 3; out[o] = p[0]; out[o + 1] = p[1]; out[o + 2] = p[2]; }
        a.copy(out, (y * (w + N) + w) * 3, y * N * 3, (y + 1) * N * 3);
      }
      if (!ff.stdin.write(out)) await new Promise(k => ff.stdin.once('drain', k));
    }
    ff.stdin.end(); const q = [...tot].sort((a, b) => a - b);
    console.log(`film: ${film.length} frames; orbits median ${q[q.length >> 1]}, most ${q[q.length - 1]} (frame ${tot.indexOf(q[q.length - 1])})`);
  })();
}
