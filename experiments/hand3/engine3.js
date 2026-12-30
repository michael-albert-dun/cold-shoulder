"use strict";
// The "choose from three" variant of Cold Shoulder: rules, exact solver and computer players.
//
// A shared row of three discs is visible to both players. The mover picks one of them and a legal cell (no equal
// colour among the king neighbours), then the row is topped up with one draw: from what is left of the pool, or a
// uniform draw from K colours in the fully random version. A mover who can place none of the row's colours loses.
// A full board is a tie, and so is an empty row (possible only once the pool has run out).
//
// With setup.ramp (the "opening ramp") the row starts with one disc and grows: after their move the first player
// draws two, so does the second, and from then on it is one for one.
//
// (Whether the draw is made by the player who moved or by the next player before choosing makes no difference.)
//
// A setup is { n, K, counts }, counts === null for fully random. A position is { board, hand } where hand[k] is the
// number of discs of colour k in the row (colours are 1..K, index 0 unused).

const CS = require("../../src/engine.js");

const HAND = 3;
const EPS = 1e-9;

function makeSetup(n, spec, ramp = false) {
  if (spec.startsWith("random:")) return { n, K: Number(spec.slice(7)), counts: null, ramp };
  const counts = spec.split(",").map(Number);
  return { n, K: counts.length, counts, ramp };
}

// Discs of each colour still undrawn (weights for the next draw); all ones in the fully random version.
function bag(setup, board, hand) {
  const b = [0];
  for (let k = 1; k <= setup.K; k += 1) b.push(setup.counts ? setup.counts[k - 1] - hand[k] : 1);
  if (setup.counts) {
    for (const v of board) if (v) b[v] -= 1;
  }
  return b;
}

function draw(weights, rand) {
  let total = 0;
  for (let k = 1; k < weights.length; k += 1) total += weights[k];
  if (total === 0) return 0;
  let r = rand() * total;
  for (let k = 1; k < weights.length; k += 1) {
    r -= weights[k];
    if (r < 0) return k;
  }
  return weights.length - 1;
}

// How many discs the row is topped up to, given the board: always three, or 1, 2, 3, 3, ... with the opening ramp.
function rowTarget(setup, board) {
  if (!setup.ramp) return HAND;
  let filled = 0;
  for (const v of board) if (v) filled += 1;
  return Math.min(HAND, filled + 1);
}

// Draw until the row is at its target or the pool is used up (changes pos.hand).
function refill(setup, pos, rand) {
  let size = 0;
  for (const h of pos.hand) size += h;
  for (const target = rowTarget(setup, pos.board); size < target; size += 1) {
    const d = draw(bag(setup, pos.board, pos.hand), rand);
    if (!d) return;
    pos.hand[d] += 1;
  }
}

function newPosition(setup, rand) {
  const pos = { board: new Int8Array(setup.n * setup.n), hand: new Int8Array(setup.K + 1) };
  refill(setup, pos, rand);
  return pos;
}

function fits(adj, board, cell, k) {
  if (board[cell]) return false;
  for (const a of adj[cell]) if (board[a] === k) return false;
  return true;
}

function moves(setup, pos) {
  const { adj, cells } = CS.geometry(setup.n);
  const list = [];
  for (let k = 1; k <= setup.K; k += 1) {
    if (!pos.hand[k]) continue;
    for (let c = 0; c < cells; c += 1) if (fits(adj, pos.board, c, k)) list.push({ colour: k, cell: c });
  }
  return list;
}

const isFull = (board) => board.indexOf(0) === -1;
const rowEmpty = (hand) => hand.every((h) => h === 0);

// Play move m and top up the row (changes pos).
function apply(setup, pos, m, rand) {
  pos.board[m.cell] = m.colour;
  pos.hand[m.colour] -= 1;
  refill(setup, pos, rand);
}

// Is outcome a = [win, tie] better than b for the player choosing? Expected score first, then P(win).
function better(a, b) {
  const sa = 2 * a[0] + a[1];
  const sb = 2 * b[0] + b[1];
  return sa > sb + EPS || (Math.abs(sa - sb) <= EPS && a[0] > b[0] + EPS);
}

// Random player: a uniformly random playable disc from the row, then a uniformly random legal cell for it.
function chooseRandom(setup, pos, rand) {
  const all = moves(setup, pos);
  if (!all.length) return null;
  const weight = new Array(setup.K + 1).fill(0);
  for (const m of all) weight[m.colour] = pos.hand[m.colour];
  const k = draw(weight, rand);
  const own = all.filter((m) => m.colour === k);
  return own[Math.floor(rand() * own.length)];
}

// ---- exact solver ------------------------------------------------------------------------------------------
// Values are [P(win), P(tie)] for the player about to choose. `policy` says how each of the two sides plays:
// "best" (optimal against the other side's policy) or "random". With both "best" this is the equilibrium value.
function createSolver(setup, policies = ["best", "best"], maxMemo = 3000000) {
  const g = CS.geometry(setup.n);
  const { K, counts } = setup;
  const symmetric = policies[0] === policies[1];
  const memo = new Map();
  const sig = new Array(K);
  const masks = new Int32Array(K + 1);

  // Canonical key: each colour is described by (copies in pool, cells it occupies, discs in the row); sorting the
  // descriptions makes interchangeable colours identical, and we take the least over the 8 board symmetries.
  function key(board, hand, side) {
    let best = null;
    for (let s = 0; s < 8; s += 1) {
      const perm = g.syms[s];
      masks.fill(0);
      let filled = 0;
      for (let i = 0; i < g.cells; i += 1) {
        const v = board[perm[i]];
        if (v) masks[v] |= 1 << i;
        if (v) filled |= 1 << i;
      }
      for (let k = 1; k <= K; k += 1) {
        sig[k - 1] = ((counts ? counts[k - 1] : 0) * 4 + hand[k]) * 65536 + masks[k];
      }
      sig.sort((a, b) => a - b);
      const id = `${filled}|${sig.join(",")}`;
      if (best === null || id < best) best = id;
    }
    return symmetric ? best : `${side}${best}`;
  }

  // [P(win), P(tie)] for the player about to choose, averaged over the `missing` draws still to be made into the row.
  function afterDraws(board, hand, side, missing) {
    if (missing <= 0) return value(board, hand, side);
    const weights = bag(setup, board, hand);
    let total = 0;
    for (let k = 1; k <= K; k += 1) total += weights[k];
    if (total === 0) return value(board, hand, side);
    let w = 0;
    let t = 0;
    for (let k = 1; k <= K; k += 1) {
      if (!weights[k]) continue;
      hand[k] += 1;
      const v = afterDraws(board, hand, side, missing - 1);
      hand[k] -= 1;
      w += (weights[k] / total) * v[0];
      t += (weights[k] / total) * v[1];
    }
    return [w, t];
  }

  function afterMove(board, hand, side) {
    if (isFull(board)) return [0, 1];
    let size = 0;
    for (const h of hand) size += h;
    return afterDraws(board, hand, side, rowTarget(setup, board) - size);
  }

  function outcome(board, hand, side, m) {
    board[m.cell] = m.colour;
    hand[m.colour] -= 1;
    const v = afterMove(board, hand, side ^ 1);
    board[m.cell] = 0;
    hand[m.colour] += 1;
    return [1 - v[0] - v[1], v[1]];
  }

  function value(board, hand, side) {
    if (isFull(board) || rowEmpty(hand)) return [0, 1];
    const id = key(board, hand, side);
    const hit = memo.get(id);
    if (hit) return hit;
    const all = moves(setup, { board, hand });
    let result = [0, 0];
    if (all.length && policies[side] === "best") {
      let best = null;
      for (const m of all) {
        const o = outcome(board, hand, side, m);
        if (!best || better(o, best)) best = o;
      }
      result = best;
    } else if (all.length) {
      // Weight each move as chooseRandom does: disc first (by copies in the row), then cell.
      const cellsFor = new Array(K + 1).fill(0);
      for (const m of all) cellsFor[m.colour] += 1;
      let discs = 0;
      for (let k = 1; k <= K; k += 1) if (cellsFor[k]) discs += hand[k];
      let w = 0;
      let t = 0;
      for (const m of all) {
        const p = hand[m.colour] / discs / cellsFor[m.colour];
        const o = outcome(board, hand, side, m);
        w += p * o[0];
        t += p * o[1];
      }
      result = [w, t];
    }
    if (memo.size >= maxMemo) memo.clear();
    memo.set(id, result);
    return result;
  }

  // Value of the whole game for the first player, averaged over the opening row.
  function root() {
    const board = new Int8Array(g.cells);
    return afterDraws(board, new Int8Array(K + 1), 0, rowTarget(setup, board));
  }

  // Best move in a position for the side to move (ties broken at random).
  function choose(pos, rand, side = 0) {
    const board = Int8Array.from(pos.board);
    const hand = Int8Array.from(pos.hand);
    let best = [];
    let bestValue = null;
    for (const m of moves(setup, pos)) {
      const o = outcome(board, hand, side, m);
      if (!bestValue || better(o, bestValue)) {
        bestValue = o;
        best = [m];
      } else if (!better(bestValue, o)) {
        best.push(m);
      }
    }
    return best.length ? { ...best[Math.floor(rand() * best.length)], value: bestValue } : null;
  }

  return { root, choose, value: (pos) => value(Int8Array.from(pos.board), Int8Array.from(pos.hand), 0), size: () => memo.size };
}

// ---- sampling player ---------------------------------------------------------------------------------------
// Plays random games out after each candidate move and keeps the best average score; exact once few cells remain.
function createClever(setup, { exactEmpties = 6, playouts = 24000 } = {}) {
  const solver = createSolver(setup);
  return function choose(pos, rand) {
    const all = moves(setup, pos);
    if (all.length <= 1) return all[0] || null;
    let empties = 0;
    for (const v of pos.board) if (!v) empties += 1;
    if (empties <= exactEmpties) return solver.choose(pos, rand);
    const per = Math.max(20, Math.floor(playouts / all.length));
    let best = [];
    let bestScore = -Infinity;
    for (const m of all) {
      let score = 0;
      for (let i = 0; i < per; i += 1) {
        const p = { board: pos.board.slice(), hand: pos.hand.slice() };
        apply(setup, p, m, rand);
        score += playout(setup, p, rand);
      }
      if (score > bestScore) {
        bestScore = score;
        best = [m];
      } else if (score === bestScore) {
        best.push(m);
      }
    }
    return best[Math.floor(rand() * best.length)];
  };
}

// Random play to the end, the opponent to move first; the result is from our point of view.
function playout(setup, pos, rand) {
  let turn = 1;
  for (;;) {
    if (isFull(pos.board) || rowEmpty(pos.hand)) return 0;
    const m = chooseRandom(setup, pos, rand);
    if (!m) return turn === 1 ? 1 : -1;
    apply(setup, pos, m, rand);
    turn ^= 1;
  }
}

// Small seeded generator so that any game can be replayed.
function seeded(text) {
  let a = 2166136261;
  for (let i = 0; i < text.length; i += 1) a = Math.imul(a ^ text.charCodeAt(i), 16777619);
  return () => {
    a = (a + 0x6d2b79f5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

module.exports = { HAND, makeSetup, bag, newPosition, moves, apply, isFull, rowEmpty, better, chooseRandom, createSolver, createClever, seeded };
