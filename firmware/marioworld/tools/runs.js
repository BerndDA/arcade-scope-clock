// The Mac tool's scenes and all its levels, as common/snes/hot.js wants them (make hot); those from power on are the tests' run
const { SCENES, ALL } = require('../../../simulator/tools/mario-world/scenes.js');
module.exports.RUNS = Object.fromEntries(Object.entries({ ...SCENES, ...ALL }).filter(([n, s]) => n[0] !== '0' && s[2].length).map(([n, [frames, , keys]]) => [n, { frames: [frames], keys }]));
