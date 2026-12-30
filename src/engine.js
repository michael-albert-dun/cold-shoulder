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

  // Bit-mask form of a choose-from-three position, for speed: the empty cells and, per colour, the cells it may no
  // longer use, the copies showing in the row and the copies still to be drawn. Scores are +1 win, 0 tie, -1 loss
  // for the mover, in expectation.
  const bits = (m) => {
    let n = 0;
    for (; m; m &= m - 1) n += 1;
    return n;
  };

  const tables = new Map();
  function choiceTables(n) {
    if (tables.has(n)) return tables.get(n);
    const g = geometry(n);
    const nb = g.adj.map((list) => list.reduce((m, c) => m | (1 << c), 0));
    // The image of a mask under each board symmetry, low and high byte.
    const sym = g.syms.map((perm) =>
      [0, 8].map((offset) => {
        const table = new Int32Array(256);
        for (let b = 0; b < 256; b += 1) {
          for (let i = 0; i < g.cells; i += 1) {
            const from = perm[i] - offset;
            if (from >= 0 && from < 8 && b & (1 << from)) table[b] |= 1 << i;
          }
        }
        return table;
      })
    );
    const t = { cells: g.cells, nb, sym };
    tables.set(n, t);
    return t;
  }

  function choicePosition(state, row) {
    const { K, counts, n } = state.setup;
    const p = {
      ...choiceTables(n),
      K,
      finite: !!counts,
      empty: 0,
      blk: new Int32Array(K),
      hand: new Int32Array(K),
      left: new Int32Array(K),
      rowSize: 0,
      leftTotal: 0,
    };
    for (let c = 0; c < p.cells; c += 1) {
      const v = state.board[c];
      if (v === 0) p.empty |= 1 << c;
      else p.blk[v - 1] |= p.nb[c];
    }
    for (const k of row) {
      if (!k) continue;
      p.hand[k - 1] += 1;
      p.rowSize += 1;
    }
    for (let k = 0; k < K; k += 1) {
      p.left[k] = p.finite ? state.rem[k + 1] - p.hand[k] : 1;
      p.leftTotal += p.left[k];
    }
    return p;
  }

  // Exact search. memo may be shared between calls on the same setup.
  function choiceSearch(p, memo) {
    const { K, nb, sym, cells } = p;
    const sig = new Int32Array(K);
    const best = new Int32Array(K + 1);
    const cur = new Int32Array(K + 1);

    // Colours are interchangeable and the board has 8 symmetries: take the least description, then hash it.
    function key() {
      // Matching up mirror images only repays its cost higher up the tree.
      const symmetries = bits(p.empty) >= 7 ? 8 : 1;
      for (let s = 0; s < symmetries; s += 1) {
        const lo = sym[s][0];
        const hi = sym[s][1];
        for (let k = 0; k < K; k += 1) {
          const m = p.empty & p.blk[k];
          const v = ((p.finite ? p.left[k] : 0) << 21) | (p.hand[k] << 16) | lo[m & 255] | hi[m >> 8];
          let i = k;
          while (i > 0 && sig[i - 1] > v) {
            sig[i] = sig[i - 1];
            i -= 1;
          }
          sig[i] = v;
        }
        cur[0] = lo[p.empty & 255] | hi[p.empty >> 8];
        cur.set(sig, 1);
        let less = s === 0;
        for (let i = 0; !less && i <= K; i += 1) {
          if (cur[i] > best[i]) break;
          less = cur[i] < best[i];
        }
        if (less) best.set(cur);
      }
      let h1 = 0x811c9dc5;
      let h2 = 0x243f6a88;
      for (let i = 0; i <= K; i += 1) {
        h1 = Math.imul(h1 ^ best[i], 0x01000193);
        h2 = Math.imul(h2 ^ best[i], 0x5bd1e995);
        h2 ^= h2 >>> 15;
      }
      return (h1 >>> 0) * 2097152 + (h2 >>> 11);
    }

    function value() {
      const empty = p.empty;
      if (!empty || !p.rowSize) return 0;
      if (!(empty & (empty - 1))) {
        // One cell left: filling it ties.
        for (let k = 0; k < K; k += 1) if (p.hand[k] && empty & ~p.blk[k]) return 0;
        return -1;
      }
      const id = key();
      const hit = memo.get(id);
      if (hit !== undefined) return hit;
      let top = -1;
      for (let k = 0; k < K && top < 1; k += 1) {
        if (!p.hand[k]) continue;
        for (let m = empty & ~p.blk[k]; m && top < 1; m &= m - 1) {
          const score = after(k, 31 - Math.clz32(m & -m), top);
          if (score > top) top = score;
        }
      }
      if (memo.size > 3000000) memo.clear();
      memo.set(id, top);
      return top;
    }

    // Value of playing colour index k on cell c, averaged over the draw. May stop early, returning an upper bound,
    // once it is clear that the value is no more than alpha.
    function after(k, c, alpha) {
      const blocked = p.blk[k];
      p.empty ^= 1 << c;
      p.blk[k] |= nb[c];
      p.hand[k] -= 1;
      p.rowSize -= 1;
      let result = 0;
      if (p.empty) {
        const total = p.finite ? p.leftTotal : K;
        if (!total) {
          result = -value();
        } else {
          let sum = 0;
          let unseen = total;
          for (let j = 0; j < K; j += 1) {
            const weight = p.finite ? p.left[j] : 1;
            if (!weight) continue;
            p.hand[j] += 1;
            p.rowSize += 1;
            if (p.finite) {
              p.left[j] -= 1;
              p.leftTotal -= 1;
            }
            sum -= weight * value();
            p.hand[j] -= 1;
            p.rowSize -= 1;
            if (p.finite) {
              p.left[j] += 1;
              p.leftTotal += 1;
            }
            unseen -= weight;
            if ((sum + unseen) / total <= alpha) break;
          }
          result = (sum + unseen) / total;
        }
      }
      p.empty ^= 1 << c;
      p.blk[k] = blocked;
      p.hand[k] += 1;
      p.rowSize += 1;
      return result;
    }

    return { value, after, cells };
  }

  // Exact value for the mover. Practical for 3x3 boards, or 4x4 boards with eight or nine empty cells.
  function choiceValue(state, row, memo = new Map()) {
    return choiceSearch(choicePosition(state, row), memo).value();
  }

  // One game of random moves (each colour showing and legal cell equally likely), scored for the side about to move.
  function choicePlayout(p, rand) {
    const { K, nb, blk, hand, left } = p;
    let empty = p.empty;
    let rowSize = p.rowSize;
    let leftTotal = p.leftTotal;
    let turn = 1;
    for (;;) {
      if (!empty || !rowSize) return 0;
      let moves = 0;
      for (let k = 0; k < K; k += 1) if (hand[k]) moves += bits(empty & ~blk[k]);
      if (!moves) return -turn;
      let r = Math.floor(rand() * moves);
      let k = 0;
      let m = 0;
      for (; ; k += 1) {
        if (!hand[k]) continue;
        m = empty & ~blk[k];
        const here = bits(m);
        if (r < here) break;
        r -= here;
      }
      while (r > 0) {
        m &= m - 1;
        r -= 1;
      }
      const c = 31 - Math.clz32(m & -m);
      empty ^= 1 << c;
      blk[k] |= nb[c];
      hand[k] -= 1;
      rowSize -= 1;
      if (leftTotal) {
        let j = 0;
        if (p.finite) {
          let d = rand() * leftTotal;
          while (d >= left[j]) {
            d -= left[j];
            j += 1;
          }
          left[j] -= 1;
          leftTotal -= 1;
        } else {
          j = Math.floor(rand() * K);
        }
        hand[j] += 1;
        rowSize += 1;
      }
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
    const p = choicePosition(state, row);
    const search = exact ? choiceSearch(p, new Map()) : null;
    const trial = { ...p, blk: p.blk.slice(), hand: p.hand.slice(), left: p.left.slice() };
    let best = [];
    let bestScore = -Infinity;
    for (const m of moves) {
      const k = m.colour - 1;
      let score = 0;
      if (exact) {
        score = search.after(k, m.cell, bestScore - 1e-9);
      } else {
        for (let i = 0; i < per; i += 1) {
          trial.blk.set(p.blk);
          trial.hand.set(p.hand);
          trial.left.set(p.left);
          trial.empty = p.empty ^ (1 << m.cell);
          trial.blk[k] |= p.nb[m.cell];
          trial.hand[k] -= 1;
          trial.rowSize = p.rowSize - 1;
          trial.leftTotal = p.leftTotal;
          if (trial.leftTotal) {
            let j = 0;
            if (p.finite) {
              let d = rand() * trial.leftTotal;
              while (d >= trial.left[j]) {
                d -= trial.left[j];
                j += 1;
              }
              trial.left[j] -= 1;
              trial.leftTotal -= 1;
            } else {
              j = Math.floor(rand() * p.K);
            }
            trial.hand[j] += 1;
            trial.rowSize += 1;
          }
          score -= choicePlayout(trial, rand);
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
