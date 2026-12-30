"use strict";

// DOM-free rules, exact solver and computer opponents for Cold Shoulder. Loaded by the page as a classic script
// and by Node (tests, experiments) through the module.exports guard at the bottom.
//
// The game: a pool of coloured digits is known to both players. On his turn the mover is dealt a digit drawn at
// random from what is left and must put it on an empty cell none of whose neighbours (king adjacency) has the
// same colour. A mover with no legal cell for the digit he was dealt loses. If the board fills, or the pool runs
// out, it is a tie. In the "fully random" version there is no pool: each digit is a uniform draw from K colours.
//
// Colours are numbered 1..K, 0 is an empty cell. A setup is { n, K, counts } where counts[k - 1] is the number of
// copies of colour k, or counts === null for the fully random version.

const ColdShoulder = (() => {
  const geometries = new Map();

  // Neighbour lists and the 8 board symmetries. syms[s][i] is the original cell that lands on cell i.
  function geometry(n) {
    if (geometries.has(n)) {
      return geometries.get(n);
    }
    const cells = n * n;
    const adj = [];
    for (let c = 0; c < cells; c += 1) {
      const r = Math.floor(c / n);
      const k = c % n;
      const list = [];
      for (let rr = Math.max(0, r - 1); rr <= Math.min(n - 1, r + 1); rr += 1) {
        for (let kk = Math.max(0, k - 1); kk <= Math.min(n - 1, k + 1); kk += 1) {
          if (rr !== r || kk !== k) {
            list.push(rr * n + kk);
          }
        }
      }
      adj.push(list);
    }
    const syms = [];
    for (let s = 0; s < 8; s += 1) {
      const perm = new Array(cells);
      for (let r = 0; r < n; r += 1) {
        for (let c = 0; c < n; c += 1) {
          let rr = r;
          let cc = c;
          if (s & 1) cc = n - 1 - cc;
          if (s & 2) rr = n - 1 - rr;
          if (s & 4) [rr, cc] = [cc, rr];
          perm[rr * n + cc] = r * n + c;
        }
      }
      syms.push(perm);
    }
    const g = { n, cells, adj, syms };
    geometries.set(n, g);
    return g;
  }

  function makeSetup(n, counts, colours) {
    if (counts) {
      return { n, K: counts.length, counts: counts.slice() };
    }
    return { n, K: colours, counts: null };
  }

  function newState(setup) {
    const g = geometry(setup.n);
    const rem = new Int16Array(setup.K + 1);
    if (setup.counts) {
      setup.counts.forEach((count, i) => {
        rem[i + 1] = count;
      });
    }
    return { setup, board: new Int8Array(g.cells), rem };
  }

  function copyState(state) {
    return { setup: state.setup, board: state.board.slice(), rem: state.rem.slice() };
  }

  function emptyCount(board) {
    let e = 0;
    for (let i = 0; i < board.length; i += 1) {
      if (board[i] === 0) e += 1;
    }
    return e;
  }

  function poolTotal(state) {
    if (!state.setup.counts) {
      return Infinity;
    }
    let total = 0;
    for (let k = 1; k <= state.setup.K; k += 1) {
      total += state.rem[k];
    }
    return total;
  }

  function isOver(state) {
    return emptyCount(state.board) === 0 || poolTotal(state) === 0;
  }

  function legalCells(state, colour) {
    const g = geometry(state.setup.n);
    const cells = [];
    for (let c = 0; c < g.cells; c += 1) {
      if (state.board[c] !== 0) {
        continue;
      }
      let ok = true;
      for (const a of g.adj[c]) {
        if (state.board[a] === colour) {
          ok = false;
          break;
        }
      }
      if (ok) {
        cells.push(c);
      }
    }
    return cells;
  }

  // Draw the next digit: weighted by the copies left, or uniform over the K colours in the fully random version.
  function drawColour(state, rand) {
    const { K, counts } = state.setup;
    if (!counts) {
      return Math.floor(rand() * K) + 1;
    }
    const total = poolTotal(state);
    if (total === 0) {
      return 0;
    }
    let r = rand() * total;
    for (let k = 1; k <= K; k += 1) {
      r -= state.rem[k];
      if (r < 0 && state.rem[k] > 0) {
        return k;
      }
    }
    for (let k = K; k >= 1; k -= 1) {
      if (state.rem[k] > 0) return k;
    }
    return 0;
  }

  function place(state, cell, colour) {
    state.board[cell] = colour;
    if (state.setup.counts) {
      state.rem[colour] -= 1;
    }
  }

  // Copies of a colour that can no longer be placed anywhere: whoever is dealt one of them loses on the spot.
  function deadColours(state) {
    const dead = [];
    for (let k = 1; k <= state.setup.K; k += 1) {
      if ((state.setup.counts ? state.rem[k] > 0 : true) && legalCells(state, k).length === 0) {
        dead.push(k);
      }
    }
    return dead;
  }

  // Can the board be filled completely from this pool (ignoring order)? Used to describe a profile.
  function canFill(n, counts) {
    const g = geometry(n);
    const total = counts.reduce((a, b) => a + b, 0);
    if (total < g.cells) {
      return false;
    }
    const board = new Int8Array(g.cells);
    const left = counts.slice();
    const K = counts.length;
    function rec(i) {
      if (i === g.cells) {
        return true;
      }
      let empties = g.cells - i;
      let spare = 0;
      for (let k = 0; k < K; k += 1) {
        spare += left[k];
      }
      if (spare < empties) {
        return false;
      }
      for (let k = 1; k <= K; k += 1) {
        if (left[k - 1] === 0) continue;
        let ok = true;
        for (const a of g.adj[i]) {
          if (a < i && board[a] === k) {
            ok = false;
            break;
          }
        }
        if (!ok) continue;
        board[i] = k;
        left[k - 1] -= 1;
        if (rec(i + 1)) {
          board[i] = 0;
          left[k - 1] += 1;
          return true;
        }
        board[i] = 0;
        left[k - 1] += 1;
      }
      return false;
    }
    return rec(0);
  }

  // ---- exact solver and opponents --------------------------------------------------------------------------
  // Values are (P(win), P(tie)) for the player about to be dealt a digit; both players maximise expected score
  // (+1 win, 0 tie, -1 loss) and, among equal choices, prefer the larger chance of winning.
  const EPS = 1e-7;
  const TIE = [0, 1];
  const CH = Array.from({ length: 128 }, (_, i) => String.fromCharCode(i));

  function better(mw, ml, bw, bl) {
    const s = mw - ml;
    const bs = bw - bl;
    if (s > bs + EPS) return true;
    return Math.abs(s - bs) <= EPS && mw > bw + EPS;
  }

  function createSolver(setup) {
    const g = geometry(setup.n);
    const { K, counts } = setup;
    const finite = !!counts;
    const cells = g.cells;
    const board = new Int8Array(cells);
    const rem = new Int16Array(K + 1);
    // Colours with the same number of copies in the pool are interchangeable, so the memo key relabels them in
    // order of appearance within their class (and takes the smallest of the 8 symmetric boards).
    const classValues = finite ? Array.from(new Set(counts)).sort((a, b) => a - b) : [0];
    const classId = new Int8Array(K + 1);
    for (let k = 1; k <= K; k += 1) {
      classId[k] = finite ? classValues.indexOf(counts[k - 1]) : 0;
    }
    const memo = new Map();
    let empties = 0;
    let remTotal = 0;
    const lab = new Int8Array(K + 1);
    const seen = new Int8Array(classValues.length);

    function key() {
      let best = null;
      for (let s = 0; s < 8; s += 1) {
        const perm = g.syms[s];
        lab.fill(0);
        seen.fill(0);
        let str = "";
        for (let i = 0; i < cells; i += 1) {
          const v = board[perm[i]];
          if (v === 0) {
            str += CH[0];
          } else {
            if (lab[v] === 0) {
              seen[classId[v]] += 1;
              lab[v] = seen[classId[v]];
            }
            str += CH[1 + classId[v] * 10 + lab[v]];
          }
        }
        if (best === null || str < best) best = str;
      }
      return best;
    }

    function blocked(c, k) {
      const list = g.adj[c];
      for (let j = 0; j < list.length; j += 1) {
        if (board[list[j]] === k) return true;
      }
      return false;
    }

    function load(state) {
      board.set(state.board);
      rem.set(state.rem);
      empties = emptyCount(board);
      remTotal = 0;
      if (finite) {
        for (let k = 1; k <= K; k += 1) remTotal += rem[k];
      }
    }

    function val() {
      if (empties === 0 || (finite && remTotal === 0)) {
        return TIE;
      }
      const id = key();
      const hit = memo.get(id);
      if (hit) {
        return hit;
      }
      let W = 0;
      let T = 0;
      const denom = finite ? remTotal : K;
      for (let k = 1; k <= K; k += 1) {
        const weight = finite ? rem[k] : 1;
        if (!weight) continue;
        let any = false;
        let bw = 0;
        let bt = 0;
        let bl = 1;
        for (let c = 0; c < cells; c += 1) {
          if (board[c] !== 0 || blocked(c, k)) continue;
          board[c] = k;
          empties -= 1;
          if (finite) {
            rem[k] -= 1;
            remTotal -= 1;
          }
          const ch = val();
          board[c] = 0;
          empties += 1;
          if (finite) {
            rem[k] += 1;
            remTotal += 1;
          }
          const mw = 1 - ch[0] - ch[1];
          const ml = ch[0];
          if (!any || better(mw, ml, bw, bl)) {
            any = true;
            bw = mw;
            bt = ch[1];
            bl = ml;
          }
        }
        if (any) {
          W += (weight * bw) / denom;
          T += (weight * bt) / denom;
        }
      }
      const result = [W, T];
      if (memo.size > 4000000) {
        memo.clear();
      }
      memo.set(id, result);
      return result;
    }

    // Value of the position for the player about to be dealt a digit: [P(win), P(tie)].
    function value(state) {
      load(state);
      return val();
    }

    // Exact best cell for the digit just dealt, ties broken at random.
    function chooseExact(state, k, rand) {
      load(state);
      const options = [];
      let bw = 0;
      let bl = 1;
      for (let c = 0; c < cells; c += 1) {
        if (board[c] !== 0 || blocked(c, k)) continue;
        board[c] = k;
        empties -= 1;
        if (finite) {
          rem[k] -= 1;
          remTotal -= 1;
        }
        const ch = val();
        board[c] = 0;
        empties += 1;
        if (finite) {
          rem[k] += 1;
          remTotal += 1;
        }
        options.push({ cell: c, w: 1 - ch[0] - ch[1], t: ch[1], l: ch[0] });
      }
      if (options.length === 0) {
        return null;
      }
      let best = options[0];
      for (const o of options) {
        if (better(o.w, o.l, best.w, best.l)) best = o;
      }
      const ties = options.filter((o) => !better(o.w, o.l, best.w, best.l) && !better(best.w, best.l, o.w, o.l));
      const pick = ties[Math.floor(rand() * ties.length)];
      bw = pick.w;
      bl = pick.l;
      return { cell: pick.cell, w: bw, t: pick.t, l: bl, options };
    }

    // One random playout (uniformly random legal cells for both players) after our move; the opponent moves next.
    // Returns the score from our point of view.
    const pb = new Int8Array(cells);
    const pr = new Int16Array(K + 1);
    const legal = new Int16Array(cells);
    // `known` lists the colours of the next turns, when they can be seen; after those the draws are random.
    function playout(rand, known) {
      let e = 0;
      for (let c = 0; c < cells; c += 1) if (pb[c] === 0) e += 1;
      let total = 0;
      if (finite) {
        for (let k = 1; k <= K; k += 1) total += pr[k];
      }
      let turn = 1;
      let seen = 0;
      for (;;) {
        if (e === 0 || (finite && total === 0)) return 0;
        let k;
        if (known && seen < known.length) {
          k = known[seen++];
        } else if (finite) {
          let r = rand() * total;
          k = K;
          for (let j = 1; j <= K; j += 1) {
            r -= pr[j];
            if (r < 0 && pr[j] > 0) {
              k = j;
              break;
            }
          }
          while (pr[k] === 0) k -= 1;
        } else {
          k = Math.floor(rand() * K) + 1;
        }
        let nl = 0;
        for (let c = 0; c < cells; c += 1) {
          if (pb[c] !== 0) continue;
          const list = g.adj[c];
          let ok = true;
          for (let j = 0; j < list.length; j += 1) {
            if (pb[list[j]] === k) {
              ok = false;
              break;
            }
          }
          if (ok) legal[nl++] = c;
        }
        if (nl === 0) return turn === 1 ? 1 : -1;
        pb[legal[Math.floor(rand() * nl)]] = k;
        e -= 1;
        if (finite) {
          pr[k] -= 1;
          total -= 1;
        }
        turn ^= 1;
      }
    }

    // Monte Carlo choice for positions too big to solve: the same number of random playouts after each legal cell.
    function chooseSample(state, k, rand, playouts, known) {
      const cand = legalCells(state, k);
      if (cand.length === 0) {
        return null;
      }
      const per = Math.max(20, Math.floor(playouts / cand.length));
      let bestCells = [];
      let bestMean = -Infinity;
      const means = [];
      for (const c of cand) {
        let sum = 0;
        for (let i = 0; i < per; i += 1) {
          pb.set(state.board);
          pr.set(state.rem);
          pb[c] = k;
          if (finite) pr[k] -= 1;
          sum += playout(rand, known);
        }
        const mean = sum / per;
        means.push({ cell: c, mean });
        if (mean > bestMean + 1e-12) {
          bestMean = mean;
          bestCells = [c];
        } else if (Math.abs(mean - bestMean) <= 1e-12) {
          bestCells.push(c);
        }
      }
      return { cell: bestCells[Math.floor(rand() * bestCells.length)], mean: bestMean, means };
    }

    function chooseMove(state, k, options) {
      const opts = options || {};
      const rand = opts.rand || Math.random;
      const exactLimit = opts.exactLimit === undefined ? 9 : opts.exactLimit;
      const playouts = opts.playouts || 24000;
      const e = emptyCount(state.board);
      // The exact solver treats every later digit as unseen, so it is not used when some are visible.
      const known = opts.upcoming && opts.upcoming.length ? opts.upcoming : null;
      if (e <= exactLimit && !known) {
        const r = chooseExact(state, k, rand);
        return r && { cell: r.cell, method: "exact", w: r.w, t: r.t, l: r.l };
      }
      const r = chooseSample(state, k, rand, playouts, known);
      return r && { cell: r.cell, method: "sampled", mean: r.mean };
    }

    return { value, chooseExact, chooseSample, chooseMove, memoSize: () => memo.size, clear: () => memo.clear() };
  }

  function chooseRandom(state, k, rand) {
    const cells = legalCells(state, k);
    if (cells.length === 0) {
      return null;
    }
    return { cell: cells[Math.floor((rand || Math.random)() * cells.length)], method: "random" };
  }

  // ---- choose from three -------------------------------------------------------------------------------------
  // Here the mover picks any colour showing in a shared row, and the row is then topped up by one draw.
  // state.rem counts every tile not yet on the board, so what can still be drawn is rem less what is showing.

  const playable = (state, row) => Array.from(new Set(row.filter(Boolean)));

  function choiceMoves(state, row) {
    const moves = [];
    for (const k of playable(state, row)) {
      for (const cell of legalCells(state, k)) moves.push({ colour: k, cell });
    }
    return moves;
  }

  function bagWithout(state, row) {
    const bag = copyState(state);
    if (bag.setup.counts) {
      for (const k of row) if (k) bag.rem[k] -= 1;
    }
    return bag;
  }

  // Exact value for the mover (+1 win, 0 tie, -1 loss, in expectation). Only for nearly full or 3x3 boards.
  function choiceValue(state, row, memo = new Map()) {
    const g = geometry(state.setup.n);
    const showing = row.filter(Boolean).sort();
    if (emptyCount(state.board) === 0 || showing.length === 0) return 0;
    let key = null;
    for (const perm of g.syms) {
      let s = "";
      for (let i = 0; i < g.cells; i += 1) s += state.board[perm[i]];
      if (key === null || s < key) key = s;
    }
    key += `|${state.rem.join()}|${showing.join()}`;
    const hit = memo.get(key);
    if (hit !== undefined) return hit;
    const moves = choiceMoves(state, showing);
    let best = -1;
    for (const m of moves) {
      const score = choiceAfter(state, showing, m, memo);
      if (score > best) best = score;
      if (best >= 1) break;
    }
    memo.set(key, best);
    return best;
  }

  // Value to the mover of making move m, averaged over the draw that tops the row up.
  function choiceAfter(state, row, m, memo) {
    const next = copyState(state);
    place(next, m.cell, m.colour);
    const left = row.slice();
    left.splice(left.indexOf(m.colour), 1);
    const bag = bagWithout(next, left);
    let total = 0;
    let sum = 0;
    for (let k = 1; k <= state.setup.K; k += 1) {
      const weight = state.setup.counts ? bag.rem[k] : 1;
      if (!weight) continue;
      total += weight;
      sum -= weight * choiceValue(next, left.concat(k), memo);
    }
    return total ? sum / total : -choiceValue(next, left, memo);
  }

  // One game of random moves from a position, scored for the side about to move.
  function choicePlayout(state, row, rand) {
    let turn = 1;
    for (;;) {
      if (emptyCount(state.board) === 0 || !row.some(Boolean)) return 0;
      const moves = choiceMoves(state, row);
      if (moves.length === 0) return -turn;
      const m = moves[Math.floor(rand() * moves.length)];
      place(state, m.cell, m.colour);
      const slot = row.indexOf(m.colour);
      row[slot] = 0;
      row[slot] = drawColour(bagWithout(state, row), rand);
      turn = -turn;
    }
  }

  // The computer's move: exact once few cells are empty, otherwise the best average over random playouts.
  function chooseChoice(state, row, options) {
    const opts = options || {};
    const rand = opts.rand || Math.random;
    const exactLimit = opts.exactLimit === undefined ? 4 : opts.exactLimit;
    const moves = choiceMoves(state, row);
    if (moves.length === 0) return null;
    const exact = emptyCount(state.board) <= exactLimit;
    const per = Math.max(20, Math.floor((opts.playouts || 6000) / moves.length));
    const memo = new Map();
    let best = [];
    let bestScore = -Infinity;
    for (const m of moves) {
      let score = 0;
      if (exact) {
        score = choiceAfter(state, row.filter(Boolean), m, memo);
      } else {
        for (let i = 0; i < per; i += 1) {
          const next = copyState(state);
          place(next, m.cell, m.colour);
          const left = row.slice();
          const slot = left.indexOf(m.colour);
          left[slot] = 0;
          left[slot] = drawColour(bagWithout(next, left), rand);
          score -= choicePlayout(next, left, rand);
        }
        score /= per;
      }
      if (score > bestScore + 1e-12) {
        bestScore = score;
        best = [m];
      } else if (score >= bestScore - 1e-12) {
        best.push(m);
      }
    }
    return { ...best[Math.floor(rand() * best.length)], score: bestScore, method: exact ? "exact" : "sampled" };
  }

  return {
    choiceMoves,
    choiceValue,
    chooseChoice,
    geometry,
    makeSetup,
    newState,
    copyState,
    emptyCount,
    poolTotal,
    isOver,
    legalCells,
    drawColour,
    place,
    deadColours,
    canFill,
    createSolver,
    chooseRandom,
  };
})();

if (typeof module !== "undefined" && module.exports) {
  module.exports = ColdShoulder;
}
