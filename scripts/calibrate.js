"use strict";
// Calibration of the computer opponent on the default 4x4 game: how long exact search takes at each depth, and how
// much the sampled (Monte Carlo) choice loses against the exact choice.   node scripts/calibrate.js [positions per depth]
const CS = require("../src/engine.js");
const N = Number(process.argv[2] || 12);
const counts = (process.argv[3] || "3,3,3,3,2,2").split(",").map(Number);
const size = Number(process.argv[4] || 4);
const setup = CS.makeSetup(size, counts);
function randomPosition(empties) {
  for (;;) {
    const s = CS.newState(setup);
    let ok = true;
    while (CS.emptyCount(s.board) > empties) {
      const k = CS.drawColour(s, Math.random);
      const cells = CS.legalCells(s, k);
      if (!cells.length) { ok = false; break; }
      CS.place(s, cells[Math.floor(Math.random() * cells.length)], k);
    }
    if (ok) return s;
  }
}
for (const e of [7, 8, 9, 10, 11, 12]) {
  let tExact = 0, worst = 0, regretS = 0, regretR = 0, n = 0, states = 0;
  for (let i = 0; i < N; i += 1) {
    const solver = CS.createSolver(setup);   // fresh memo each time: the worst case for a move
    const s = randomPosition(e);
    const k = CS.drawColour(s, Math.random);
    if (!CS.legalCells(s, k).length) continue;
    const t0 = process.hrtime.bigint();
    const ex = solver.chooseExact(s, k, Math.random);
    const dt = Number(process.hrtime.bigint() - t0) / 1e6;
    tExact += dt; worst = Math.max(worst, dt); states += solver.memoSize();
    const score = (o) => o.w - o.l;
    const bestScore = Math.max(...ex.options.map(score));
    const byCell = new Map(ex.options.map((o) => [o.cell, score(o)]));
    const sm = solver.chooseSample(s, k, Math.random, 24000);
    regretS += bestScore - byCell.get(sm.cell);
    const rnd = CS.chooseRandom(s, k, Math.random);
    regretR += bestScore - byCell.get(rnd.cell);   // expected regret of a random cell, estimated by one draw
    n += 1;
  }
  console.log(`empties ${e}: exact ${ (tExact / n).toFixed(0) } ms mean, ${worst.toFixed(0)} ms worst, ${(states / n / 1000).toFixed(0)}k states;  mean score lost by the sampled choice ${(regretS / n).toFixed(4)}, by a random cell ${(regretR / n).toFixed(4)}  (${n} positions)`);
}
