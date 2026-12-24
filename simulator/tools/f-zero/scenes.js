// The ways through F-Zero's menus, keys from switching it on (fz_host.c's: FRAME:BUTTONS)
const tap = (k, at) => [`${at}:${k}`, `${at + 8}:-`];
// Grand Prix, Blue Falcon, the Knight League, beginner: Mute City I, throttle held
const GP = [...tap('S', 600), ...tap('B', 720), ...tap('B', 820), ...tap('B', 920), ...tap('B', 1020), '1100:B'];
// PRACTICE without a rival on course 1 to 7, throttle from frame 1850 on, off at about 2050
const practice = n => ['560:d', '566:-', ...tap('S', 600), ...tap('B', 720), ...tap('B', 820), '900:d', '905:-', '940:d', '945:-', ...tap('B', 1000),
  ...Array.from({ length: n - 1 }, (_, i) => [`${1160 + 90 * i}:s`, `${1166 + 90 * i}:-`]).flat(), ...tap('B', 1800), '1850:B'];
// The rest, for `make menus`: a way and the frames to look at, by name. A lap: the car put before the finish line ($0B70, $0B90)
const lap = at => [`${at}=B70,E0`, `${at}=B71,07`, `${at}=B90,58`, `${at}=B91,01`], laps = (from, n) => Array.from({ length: n }, (_, i) => lap(from + 50 * i)).flat();
const put = (at, x, y) => [[0xB70, x], [0xB90, y]].flatMap(([a, v]) => [`${at}=${a.toString(16)},${(v & 255).toString(16)}`, `${at}=${(a + 1).toString(16)},${(v >> 8).toString(16)}`]);
const down = at => [`${at}:d`, `${at + 6}:-`];
const SCENES = {
  menus: [[...GP.slice(0, 2), ...down(780), ...tap('B', 860), ...tap('B', 960), ...down(1060), ...tap('B', 1120), ...down(1200), ...tap('B', 1260)], [400, 760, 940, 1040, 1100, 1180, 1240, 1340, 1420, 1500]],
  race: [[...GP, ...laps(1705, 5)], [1420, 1500, 1735, 1910, 1940, 1960, 2000, 2060, 2140, 2400, 2500]],
  crash: [[...GP, '2950:-', ...tap('S', 3000), ...tap('S', 3500)], [2450, 2560, 2585, 2900, 3300, 3620]],
  giveup: [[...GP.slice(0, -1), ...tap('S', 1700)], [1740]],
  practice: [[...practice(3).slice(0, 10), ...tap('B', 1000), ...tap('s', 1160)], [860, 930, 1250]],
  results: [['560:d', '566:-', ...GP.slice(0, 6), '900:d', '905:-', '940:d', '945:-', ...tap('B', 1000), ...tap('B', 1180), '1230:B', ...laps(1500, 7)], [1600, 1750, 2200]],
  // The charging strip, the car put there; gravel at the first corner's outer wall, driven there (put far away, the game's own picture needs a while)
  ground: [[...GP, ...put(1650, 3000, 260)], [1660]],
  gravel: [[...GP], [2060, 2100]],
  attract: [[], [1800]],
  boost: [[...GP, ...lap(1705), '1800:BA', '1806:B'], [1812, 1850]],
  rub: [[...GP, '1710:Bl'], [1758, 1759, 1760, 1761]],
};
// The other cars, driving, steering, with a boost
['fox', 'goose', 'stingray'].forEach((name, i) => SCENES[name] = [[...GP.slice(0, 2), ...[680, 692, 704].slice(0, i + 1).flatMap(down), ...GP.slice(2), ...lap(1705), '1800:BA', '1806:B', '1830:Bl', '1845:Br'], [1700, 1840, 1856]]);
// The leagues' fifteen courses, c0 to c14: the first race with another's number ($53) while it is loaded
for (let n = 0; n < 15; n++) SCENES['c' + n] = [[...GP, ...Array.from({ length: 87 }, (_, i) => `${1024 + i}=53,${n.toString(16)}`)], [1700]];
for (const [n, x, y] of [[8, 5150, 776], [14, 3300, 1200], [2, 4700, 750]]) SCENES['rough' + n] = [[...SCENES['c' + n][0], ...put(1700, x, y)], [1706, 1720]];
module.exports = { GP, practice, SCENES };
