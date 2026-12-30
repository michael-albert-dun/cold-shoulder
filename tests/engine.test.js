"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const CS = require("../src/engine.js");

// Root values (first player: P(win), P(tie), P(loss)) of the 3x3 game with optimal play, from the independent C++
// solver (anti-player/adversarial/adv.cpp in the digit-party project), which was itself checked against a brute force.
const ROOT_3X3 = [
  [[2, 2, 2, 1, 1, 1], 0.463492, 0.038095],
  [[2, 2, 2, 2, 1], 0.500529, 0.0],
  [[3, 2, 1, 1, 1, 1], 0.495238, 0.013492],
  [[3, 2, 2, 1, 1], 0.527249, 0.004233],
  [[3, 3, 1, 1, 1], 0.535714, 0.002381],
  [[3, 3, 2, 1], 0.555952, 0.001984],
  [[4, 1, 1, 1, 1, 1], 0.52381, 0.0],
  [[4, 2, 1, 1, 1], 0.549206, 0.006349],
  [[4, 2, 2, 1], 0.572487, 0.006349],
];

test("3x3 root values agree with the C++ solver", () => {
  for (const [counts, w, t] of ROOT_3X3) {
    const setup = CS.makeSetup(3, counts);
    const [rw, rt] = CS.createSolver(setup).value(CS.newState(setup));
    assert.ok(Math.abs(rw - w) < 2e-6, `${counts}: win ${rw} vs ${w}`);
    assert.ok(Math.abs(rt - t) < 2e-6, `${counts}: tie ${rt} vs ${t}`);
  }
});

// Naive expectimax with no memo and no symmetry, for checking the solver on small positions.
function naive(state) {
  const { K, counts } = state.setup;
  const e = CS.emptyCount(state.board);
  const total = CS.poolTotal(state);
  if (e === 0 || total === 0) return [0, 1];
  let W = 0;
  let T = 0;
  for (let k = 1; k <= K; k += 1) {
    const weight = counts ? state.rem[k] : 1;
    if (!weight) continue;
    let best = null;
    for (const c of CS.legalCells(state, k)) {
      const s2 = CS.copyState(state);
      CS.place(s2, c, k);
      const ch = naive(s2);
      const o = { w: 1 - ch[0] - ch[1], t: ch[1], l: ch[0] };
      if (!best || o.w - o.l > best.w - best.l + 1e-9 || (Math.abs(o.w - o.l - (best.w - best.l)) <= 1e-9 && o.w > best.w + 1e-9)) best = o;
    }
    if (best) {
      const p = weight / (counts ? total : K);
      W += p * best.w;
      T += p * best.t;
    }
  }
  return [W, T];
}

function randomPosition(setup, empties, rand) {
  for (;;) {
    const s = CS.newState(setup);
    let ok = true;
    while (CS.emptyCount(s.board) > empties) {
      const k = CS.drawColour(s, rand);
      const cells = CS.legalCells(s, k);
      if (cells.length === 0) {
        ok = false;
        break;
      }
      CS.place(s, cells[Math.floor(rand() * cells.length)], k);
    }
    if (ok) return s;
  }
}

function lcg(seed) {
  let x = seed >>> 0;
  return () => {
    x = (Math.imul(x, 1664525) + 1013904223) >>> 0;
    return x / 4294967296;
  };
}

test("solver agrees with naive expectimax on random positions", () => {
  const rand = lcg(12345);
  const cases = [
    [CS.makeSetup(4, [3, 3, 3, 3, 2, 2]), 6, 6],
    [CS.makeSetup(4, [4, 4, 4, 4]), 6, 4],
    [CS.makeSetup(3, [3, 3, 2, 1]), 7, 6],
    [CS.makeSetup(3, null, 5), 6, 6],
    [CS.makeSetup(4, null, 6), 5, 6],
  ];
  for (const [setup, empties, reps] of cases) {
    const solver = CS.createSolver(setup);
    for (let i = 0; i < reps; i += 1) {
      const s = randomPosition(setup, empties, rand);
      const [w, t] = solver.value(s);
      const [nw, nt] = naive(s);
      assert.ok(Math.abs(w - nw) < 1e-9 && Math.abs(t - nt) < 1e-9, `${JSON.stringify(setup)} ${empties}: ${w},${t} vs ${nw},${nt}`);
    }
  }
});

test("the exact opponent never picks a move worse than the best", () => {
  const rand = lcg(777);
  const setup = CS.makeSetup(4, [3, 3, 3, 3, 2, 2]);
  const solver = CS.createSolver(setup);
  for (let i = 0; i < 5; i += 1) {
    const s = randomPosition(setup, 7, rand);
    const k = CS.drawColour(s, rand);
    if (CS.legalCells(s, k).length === 0) continue;
    const r = solver.chooseExact(s, k, rand);
    const best = Math.max(...r.options.map((o) => o.w - o.l));
    assert.ok(Math.abs(r.w - r.l - best) < 1e-9);
  }
});

test("canFill", () => {
  assert.equal(CS.canFill(3, [3, 2, 2, 2]), false);
  assert.equal(CS.canFill(3, [3, 3, 2, 1]), true);
  assert.equal(CS.canFill(3, [3, 3, 3]), false);
  assert.equal(CS.canFill(4, [3, 3, 3, 3, 2, 2]), true);
  assert.equal(CS.canFill(4, [5, 5, 5]), false);
});

test("rules: legal cells, draws and dead colours", () => {
  const setup = CS.makeSetup(3, [4, 2, 2, 1]);
  const s = CS.newState(setup);
  assert.equal(CS.legalCells(s, 1).length, 9);
  CS.place(s, 4, 1); // colour 1 in the centre
  assert.equal(CS.legalCells(s, 1).length, 0);
  assert.equal(CS.legalCells(s, 2).length, 8);
  assert.deepEqual(CS.deadColours(s), [1]);
  assert.equal(s.rem[1], 3);
  // draws follow the copies left
  const rand = lcg(5);
  const counts = [0, 0, 0, 0, 0];
  for (let i = 0; i < 40000; i += 1) counts[CS.drawColour(s, rand)] += 1;
  assert.ok(Math.abs(counts[1] / 40000 - 3 / 8) < 0.01);
  assert.ok(Math.abs(counts[4] / 40000 - 1 / 8) < 0.01);
  // the fully random version draws uniformly from K colours and never runs out
  const free = CS.newState(CS.makeSetup(3, null, 5));
  const c2 = [0, 0, 0, 0, 0, 0];
  for (let i = 0; i < 50000; i += 1) c2[CS.drawColour(free, rand)] += 1;
  for (let k = 1; k <= 5; k += 1) assert.ok(Math.abs(c2[k] / 50000 - 0.2) < 0.01);
  assert.equal(CS.isOver(free), false);
});

test("sampling takes visible digits into account", () => {
  // 2x2 cells all touch, so the colours must all differ. Two cells are filled with 1 and 2; we hold a 3, and the
  // opponent can be seen to hold a 1, which has nowhere to go: every placement wins.
  const setup = CS.makeSetup(2, [2, 2, 2]);
  const s = CS.newState(setup);
  CS.place(s, 0, 1);
  CS.place(s, 1, 2);
  const solver = CS.createSolver(setup);
  const r = solver.chooseSample(s, 3, lcg(9), 200, [1]);
  assert.equal(r.mean, 1);
});

// Expected scores for the first player under "choose from three" with best play on 3x3 (win less loss), from the
// independent C++ solver in experiments/hand3 (results/exact-3x3.txt).
test("choose-from-three values agree with the C++ solver", () => {
  for (const [counts, score] of [[[3, 3, 2, 1], 0.7302], [[2, 2, 2, 2, 1], -0.5206]]) {
    const state = CS.newState(CS.makeSetup(3, counts));
    const memo = new Map();
    const left = counts.slice();
    const row = [];
    let sum = 0;
    (function deal(p) {
      if (row.length === 3) {
        sum += p * CS.choiceValue(state, row, memo);
        return;
      }
      const total = left.reduce((a, b) => a + b);
      for (let k = 0; k < left.length; k += 1) {
        if (!left[k]) continue;
        const weight = left[k] / total;
        left[k] -= 1;
        row.push(k + 1);
        deal(p * weight);
        row.pop();
        left[k] += 1;
      }
    })(1);
    assert.ok(Math.abs(sum - score) < 2e-4, `${counts}: ${sum} vs ${score}`);
  }
});
