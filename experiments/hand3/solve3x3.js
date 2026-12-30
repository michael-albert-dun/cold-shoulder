"use strict";
// Exact values of the choose-from-three game on 3x3.   node experiments/hand3/solve3x3.js [--ramp] [pool ...]
// --ramp is the opening ramp (row of 1, then 2, then 3); its results go to results/exact-3x3-ramp.txt.
// A pool is copies per colour (3,3,2,1) or random:K. Results are appended to results/exact-3x3.txt.
const fs = require("node:fs");
const path = require("node:path");
const E = require("./engine3.js");

const ramp = process.argv.includes("--ramp");
const named = process.argv.slice(2).filter((a) => a !== "--ramp");
const pools = named.length ? named : ["3,3,2,1", "2,2,2,1,1,1", "2,2,2,2,1", "3,2,1,1,1,1", "3,2,2,1,1", "3,3,1,1,1", "4,1,1,1,1,1", "4,2,1,1,1", "4,2,2,1", "random:4", "random:5", "random:6"];
const out = path.join(__dirname, "results", ramp ? "exact-3x3-ramp.txt" : "exact-3x3.txt");
fs.mkdirSync(path.dirname(out), { recursive: true });
const say = (line) => {
  console.log(line);
  fs.appendFileSync(out, `${line}\n`);
};
for (const spec of pools) {
  say(`pool ${spec}`);
  for (const [name, a, b] of [["best vs best", "best", "best"], ["best (1st) vs random", "best", "random"], ["random (1st) vs best", "random", "best"], ["random vs random", "random", "random"]]) {
    const t0 = Date.now();
    const [w, t] = E.createSolver(E.makeSetup(3, spec, ramp), [a, b], 8000000).root();
    say(`  ${name.padEnd(22)} first player: win ${w.toFixed(4)}  tie ${t.toFixed(4)}  loss ${(1 - w - t).toFixed(4)}   (${((Date.now() - t0) / 1000).toFixed(1)} s)`);
  }
}
