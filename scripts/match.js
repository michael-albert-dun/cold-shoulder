"use strict";
// Plays whole games between opponents on the same random deals: node scripts/match.js GAMES [counts] [size|"random:K"] [exactLimit] [playouts]
// Prints the first player's win/tie/loss for clever-vs-clever, clever-vs-random, random-vs-clever and random-vs-random.
const CS = require("../src/engine.js");
const games = Number(process.argv[2] || 50);
const arg = process.argv[3] || "3,3,3,3,2,2";
const size = Number(process.argv[4] || 4);
const free = /^random:/.test(arg);
const setup = free ? CS.makeSetup(size, null, Number(arg.split(":")[1])) : CS.makeSetup(size, arg.split(",").map(Number));
const exactLimit = process.argv[5] === undefined ? 8 : Number(process.argv[5]);
const playouts = Number(process.argv[6] || 24000);
const solver = CS.createSolver(setup);
function play(kind1, kind2) {   // returns +1 first player wins, 0 tie, -1 loss
  const s = CS.newState(setup);
  let mover = 0;
  const kinds = [kind1, kind2];
  for (;;) {
    if (CS.isOver(s)) return 0;
    const k = CS.drawColour(s, Math.random);
    const move = kinds[mover] === "clever" ? solver.chooseMove(s, k, { exactLimit, playouts }) : CS.chooseRandom(s, k, Math.random);
    if (!move) return mover === 0 ? -1 : 1;
    CS.place(s, move.cell, k);
    mover ^= 1;
  }
}
const t0 = Date.now();
for (const [a, b] of [["clever", "clever"], ["clever", "random"], ["random", "clever"], ["random", "random"]]) {
  let w = 0, t = 0, l = 0;
  for (let i = 0; i < games; i += 1) {
    const r = play(a, b);
    if (r > 0) w += 1; else if (r < 0) l += 1; else t += 1;
  }
  const se = Math.sqrt(((w + l) / games - ((w - l) / games) ** 2) / games);
  console.log(`${a.padEnd(7)} (1st) vs ${b.padEnd(7)} (2nd): first player win ${(w / games).toFixed(3)} tie ${(t / games).toFixed(3)} loss ${(l / games).toFixed(3)}   score ${((w - l) / games).toFixed(3)} ± ${se.toFixed(3)}   (${games} games, ${((Date.now() - t0) / 1000).toFixed(0)} s)`);
}
