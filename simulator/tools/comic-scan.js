#!/usr/bin/env node
// Which xkcd comics work on the clock: converts many with comic.js (--trace --pages --font, as make
// comics does) and sorts them. A comic is good when its text is large enough to read on the tube
// (a cap height of 0.045 or more: about 1.2 mm on the DG7-32's 7 cm screen), every page fits 625
// orbits, it has at most 4 pages and is no wide strip (at most 1.8 times as wide as high).
//
//   node simulator/tools/comic-scan.js 1-500          the comics 1 to 500
//   node simulator/tools/comic-scan.js --random 200   200 at random (of all there are)
//     --jobs 3   conversions at once (each downloads the comic once; they stay in build/comics)
//
// Writes build/comics/scan.json (all results, kept between runs: a comic done once isn't redone),
// prints the good ones as lines for firmware/controller/tools/comics.txt and makes
// build/comics/good.png, a sheet with the first page of each good one.
'use strict';
const fs = require('fs'), path = require('path'), { execFile, execFileSync } = require('child_process');

const ROOT = path.join(__dirname, '..', '..'), DIR = path.join(ROOT, 'build', 'comics');
const COMIC = path.join(__dirname, 'comic.js'), SCAN = path.join(DIR, 'scan.json');
const CAP_MIN = 0.045, PAGES_MAX = 4, ASPECT_MAX = 1.8;

const args = process.argv.slice(2);
let jobs = 3, nums = [];
for (let i = 0; i < args.length; i++) {
  if (args[i] === '--jobs') jobs = +args[++i];
  else if (args[i] === '--random') nums = { random: +args[++i] };
  else { const [a, b] = args[i].split('-').map(Number); for (let n = a; n <= (b || a); n++) nums.push(n); }
}
if (!nums.length && !nums.random) { console.error('usage: node simulator/tools/comic-scan.js <from-to> | --random N [--jobs 3]'); process.exit(1); }

const results = fs.existsSync(SCAN) ? JSON.parse(fs.readFileSync(SCAN, 'utf8')) : {};
const run = (n) => new Promise(done => {
  execFile('node', [COMIC, String(n), '--trace', '--pages', '--font'], { maxBuffer: 1 << 24, timeout: 300000 }, (err, out) => {
    const r = { num: n };
    try {
      if (err) throw new Error((err.message || '').split('\n').slice(-2).join(' ').trim() || 'failed');
      const j = JSON.parse(fs.readFileSync(path.join(DIR, 'xkcd-' + n, 'lines.json'), 'utf8'));
      const m = out.match(/(\d+) x (\d+) px/), w = +m[1], h = +m[2];
      const caps = j.pages.flat().filter(s => s.t === 't').map(s => s.h);
      Object.assign(r, { title: j.title, pages: j.pages.length, aspect: +(w / h).toFixed(2),
        cap: caps.length ? +Math.min(...caps).toFixed(3) : null,
        picture: +(out.match(/picture alone: \d+ strokes, (\d+) orbits/) || [0, 0])[1],
        orbits: [...out.matchAll(/page \d+: .*?, (\d+) orbits/g)].map(x => +x[1]) });
      const why = [];
      if (r.cap !== null && r.cap < CAP_MIN) why.push(`text ${r.cap}`);
      if (r.orbits.some(o => o > 625)) why.push('over 625');
      if (r.pages > PAGES_MAX) why.push(`${r.pages} pages`);
      if (r.aspect > ASPECT_MAX) why.push(`strip ${r.aspect}`);
      r.good = !why.length; r.why = why.join(', ');
    } catch (e) { r.good = false; r.why = 'error: ' + e.message.slice(0, 120); }
    results[n] = r;
    done(r);
  });
});

(async () => {
  if (nums.random) {   // all there are, without 404 (there is none: a joke) and the ones done
    const latest = JSON.parse(execFileSync('curl', ['-fsS', '-A', 'scope-clock-comic-tool', 'https://xkcd.com/info.0.json'], { encoding: 'utf8' })).num;
    const pool = [];
    for (let n = 1; n <= latest; n++) if (n !== 404 && !results[n]) pool.push(n);
    const k = nums.random; nums = [];
    while (nums.length < k && pool.length) nums.push(pool.splice(Math.floor(Math.random() * pool.length), 1)[0]);
  }
  const todo = nums.filter(n => n !== 404 && !results[n]);
  let next = 0, doneN = 0;
  const worker = async () => {
    while (next < todo.length) {
      const n = todo[next++], r = await run(n);
      doneN++;
      process.stdout.write(`\r${doneN}/${todo.length}: xkcd ${n} ${r.good ? 'good' : 'no (' + r.why + ')'}`.padEnd(90));
      fs.writeFileSync(SCAN, JSON.stringify(results));
    }
  };
  await Promise.all(Array.from({ length: jobs }, worker));
  console.log();
  const asked = nums.map(n => results[n]).filter(Boolean), good = asked.filter(r => r.good);
  const reasons = {};
  for (const r of asked.filter(r => !r.good)) for (const w of r.why.split(', ')) { const k = w.replace(/[\d.]+/g, '').trim() || w; reasons[k] = (reasons[k] || 0) + 1; }
  console.log(`${good.length} of ${asked.length} good; the others: ${Object.entries(reasons).map(([k, v]) => `${k} ${v}`).join(', ')}`);
  for (const r of good.sort((a, b) => a.num - b.num))
    console.log(`${String(r.num).padEnd(7)} # ${r.title} (${r.pages} page${r.pages > 1 ? 's' : ''}, ${r.orbits.join(' + ')} orbits)`);
  // a sheet of the first pages, for a look before they go into the list
  const files = good.map(r => path.join(DIR, 'xkcd-' + r.num, 'page-1.png')).filter(f => fs.existsSync(f));
  if (files.length) {
    const sheet = path.join(DIR, 'good.png');
    execFileSync('magick', ['montage', ...files.flatMap(f => ['(', f, '-crop', '800x10000+800+0', '+repage', '-trim', ')']),
      '-tile', '8x', '-geometry', '300x300+4+4', '-background', '#111', sheet]);
    console.log(sheet);
  }
})();
