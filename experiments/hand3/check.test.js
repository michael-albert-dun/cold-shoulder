"use strict";
// node --test experiments/hand3/check.test.js
// The solver (memo, symmetry, colour relabelling) against a plain expectimax written separately.
const test = require("node:test");
const assert = require("node:assert/strict");
const E = require("./engine3.js");

// Average over the draws that bring the row up to size: 3, or with the ramp one more than the discs on the board.
function drawn(setup, board, hand, side, policies) {
  const want = setup.ramp ? Math.min(3, board.filter((v) => v).length + 1) : 3;
  const size = hand.reduce((x, y) => x + y, 0);
  const w = E.bag(setup, board, hand);
  const total = w.reduce((x, y) => x + y, 0);
  if (size >= want || !total) return naive(setup, board, hand, side, policies);
  let v = [0, 0];
  for (let k = 1; k <= setup.K; k += 1) {
    if (!w[k]) continue;
    const h = hand.slice();
    h[k] += 1;
    const c = drawn(setup, board, h, side, policies);
    v = [v[0] + (w[k] / total) * c[0], v[1] + (w[k] / total) * c[1]];
  }
  return v;
}

function naive(setup, board, hand, side, policies) {
  if (E.isFull(board) || E.rowEmpty(hand)) return [0, 1];
  const all = E.moves(setup, { board, hand });
  if (!all.length) return [0, 0];
  const results = all.map((m) => {
    const b = board.slice();
    const h = hand.slice();
    b[m.cell] = m.colour;
    h[m.colour] -= 1;
    const v = E.isFull(b) ? [0, 1] : drawn(setup, b, h, side ^ 1, policies);
    return [1 - v[0] - v[1], v[1]];
  });
  if (policies[side] === "best") return results.reduce((a, b) => (E.better(b, a) ? b : a));
  const cellsFor = {};
  for (const m of all) cellsFor[m.colour] = (cellsFor[m.colour] || 0) + 1;
  const discs = Object.keys(cellsFor).reduce((s, k) => s + hand[k], 0);
  return all.reduce((acc, m, i) => {
    const p = hand[m.colour] / discs / cellsFor[m.colour];
    return [acc[0] + p * results[i][0], acc[1] + p * results[i][1]];
  }, [0, 0]);
}

test("solver agrees with naive expectimax", () => {
  const rand = E.seeded("check");
  const cases = [[3, "3,3,2,1", 5], [3, "random:4", 4], [4, "3,3,3,3,2,2", 4], [4, "random:6", 3]];
  // Late positions, with and without the ramp (by then the row is at three either way).
  for (const [n, spec, empties, ramp] of [...cases, ...cases.map((c) => [...c, true])]) {
    const setup = E.makeSetup(n, spec, ramp);
    for (const policies of [["best", "best"], ["best", "random"], ["random", "best"]]) {
      const solver = E.createSolver(setup, policies);
      let checked = 0;
      while (checked < 4) {
        const pos = E.newPosition(setup, rand);
        let m = true;
        while (m && pos.board.filter((v) => !v).length > empties) {
          m = E.chooseRandom(setup, pos, rand);
          if (m) E.apply(setup, pos, m, rand);
        }
        if (!m) continue;
        const a = solver.value(pos);
        const b = naive(setup, pos.board, pos.hand, 0, policies);
        assert.ok(Math.abs(a[0] - b[0]) < 1e-9 && Math.abs(a[1] - b[1]) < 1e-9, `${spec} ${policies}: ${a} vs ${b}`);
        checked += 1;
      }
    }
  }
});

// Whole games from the empty board, which covers the opening row and the ramp (small enough only for few colours).
test("root values agree from the empty board", () => {
  for (const ramp of [false, true]) {
    for (const [n, spec] of [[2, "2,2,1"], [2, "random:4"], [2, "random:5"]]) {
      const setup = E.makeSetup(n, spec, ramp);
      const a = E.createSolver(setup).root();
      const b = drawn(setup, new Int8Array(n * n), new Int8Array(setup.K + 1), 0, ["best", "best"]);
      assert.ok(Math.abs(a[0] - b[0]) < 1e-9 && Math.abs(a[1] - b[1]) < 1e-9, `${spec} ramp=${ramp}: ${a} vs ${b}`);
    }
  }
});
