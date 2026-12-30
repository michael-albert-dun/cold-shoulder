"use strict";
// Independent check of the queue (preview) rules: a plain expectimax compared with `hand3 value`.
//   g++ -O3 -std=c++17 -pthread hand3.cpp -o bin/queue && node check_queue.js
const assert = require("node:assert/strict");
const { execFileSync } = require("node:child_process");
const path = require("node:path");
const bin = process.argv[2] || path.join(__dirname, "bin", "queue");

function fits(n, board, c, k) {
  if (board[c]) return false;
  for (let d = 0; d < n * n; d += 1) {
    if (d !== c && Math.abs(Math.floor(c / n) - Math.floor(d / n)) <= 1 && Math.abs((c % n) - (d % n)) <= 1 && board[d] === k) return false;
  }
  return true;
}

// [P(win), P(tie)] for the mover; queue is the visible tiles, front first; counts === null means fully random.
function value(g, board, queue) {
  if (!board.includes(0) || !queue.length) return [0, 1];
  let best = null;
  for (let c = 0; c < board.length; c += 1) {
    if (!fits(g.n, board, c, queue[0])) continue;
    const b = board.slice();
    b[c] = queue[0];
    const v = b.includes(0) ? drawn(g, b, queue.slice(1)) : [0, 1];
    const o = [1 - v[0] - v[1], v[1]];
    const score = (x) => 2 * x[0] + x[1];
    if (!best || score(o) > score(best) + 1e-9 || (Math.abs(score(o) - score(best)) <= 1e-9 && o[0] > best[0])) best = o;
  }
  return best || [0, 0];
}

function drawn(g, board, queue) {
  const weights = Array.from({ length: g.K }, (_, i) =>
    (g.counts ? g.counts[i] - board.filter((v) => v === i + 1).length - queue.filter((v) => v === i + 1).length : 1));
  const total = weights.reduce((a, b) => a + b, 0);
  if (queue.length >= g.preview || !total) return value(g, board, queue);
  const out = [0, 0];
  weights.forEach((w, i) => {
    if (!w) return;
    const v = drawn(g, board, [...queue, i + 1]);
    out[0] += (w / total) * v[0];
    out[1] += (w / total) * v[1];
  });
  return out;
}

let seed = 1;
const rand = (m) => { seed = (seed * 48271) % 2147483647; return seed % m; };
let checked = 0;
let worst = 0;
for (const [n, spec, empties] of [[4, "3,3,3,3,2,2", 5], [4, "random:6", 4], [3, "3,3,2,1", 6], [2, "2,2,1", 4], [2, "random:5", 4]]) {
  for (const preview of [1, 2, 3]) {
    const counts = spec.startsWith("random:") ? null : spec.split(",").map(Number);
    const g = { n, preview, counts, K: counts ? counts.length : Number(spec.slice(7)) };
    for (let done = 0; done < 8;) {
      const board = new Array(n * n).fill(0);
      let ok = true;
      while (ok && board.filter((v) => !v).length > empties) {
        const k = rand(g.K) + 1;
        const cells = board.map((_, c) => c).filter((c) => fits(n, board, c, k));
        if (counts && board.filter((v) => v === k).length >= counts[k - 1]) continue;
        if (!cells.length) ok = false;
        else board[cells[rand(cells.length)]] = k;
      }
      if (!ok) continue;
      const queue = [];
      while (queue.length < preview) {
        const k = rand(g.K) + 1;
        if (!counts || [...board, ...queue].filter((v) => v === k).length < counts[k - 1]) queue.push(k);
        else if (counts.reduce((a, b) => a + b, 0) <= board.filter((v) => v).length + queue.length) break;
      }
      const out = execFileSync(bin, ["value", "--n", n, "--pools", spec, "--preview", preview, "--board", board.join(""), "--queue", queue.join(",")].map(String))
        .toString().split(" ").map(Number);
      const v = value(g, board, queue);
      worst = Math.max(worst, Math.abs(out[0] - v[0]), Math.abs(out[1] - v[1]));
      done += 1;
      checked += 1;
    }
  }
}
assert.ok(worst < 1e-8, `largest difference ${worst}`);
console.log(`${checked} positions agree, largest difference ${worst}`);
