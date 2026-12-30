# Tree search player

**Question.** Does Monte Carlo tree search (UCT with a chance step for the draw) beat the current "clever" player,
which averages random games after each move? And are enough games affordable to tell?

**Method.** `mcts.cpp` takes the rules, deals, flat player and exact endgame (8 or fewer empty cells) from
`../hand3/hand3.cpp`. Each deal is played twice with seats swapped. The score is tree wins less losses, averaged over
both seats, with its standard error over deals. It works for pick from three (`--preview 0`) and the queue rules.

**Run.** `caffeinate -i bash run.sh 6` (6 is the number of workers). Results: `results/`, one file per setting.
Table at any time: `bin/mcts report --budget 100000 --c 0.3 --games 500`.

**Found** (30 Dec 2026; pick from three, 4,4,4,4,4,4; tree and flat player given the same budget).

| Iterations a move | c | Deals | Tree score | ms per move, tree / flat |
|---|---|---|---|---|
| 100,000 | 0.3 | 500 | +0.000 +- 0.022 | 86 / 57 |
| 100,000 | 1.0 | 500 | -0.006 +- 0.023 | 88 / 59 |
| 500,000 | 0.3 | 250 | -0.002 +- 0.031 | 494 / 294 |

No gain from tree search. Not yet known whether that is because the flat player is already near best play, or because
both lean on the same random games. Both also solve exactly from 8 empty cells, so they differ only in the first half.

**What is effort worth?** `caffeinate -i bash run_effort.sh 6` plays the flat player with 1,000, 6,000 and 20,000
playouts (A) against itself with 100,000 (B), 1,000 deals each. `--search flat` selects this.

**Runouts or endgame?** `caffeinate -i bash run_endgame.sh 6` plays "random until the exact solver takes over" (A)
against the flat player with 100,000 playouts (B): pick from three, draw one and look ahead, 1,000 deals each.

**Found: effort** (30 Dec 2026; pick from three, 1,000 deals each, against 100,000 playouts).

| A's playouts | 1,000 | 6,000 | 20,000 |
|---|---|---|---|
| A's score | -0.058 +- 0.017 | -0.036 +- 0.016 | -0.008 +- 0.016 |

Effort is worth little, and by 20,000 playouts there is no measurable difference.

**Found: runouts or endgame** (30 Dec 2026; "random until 8 empty, then exact" against 100,000 playouts, 1,000 deals).

| Rules | Pick from three | Draw one | Look ahead |
|---|---|---|---|
| A's score | -0.056 +- 0.017 | -0.070 +- 0.019 | -0.058 +- 0.019 |

Nearly all the flat player's strength is the exact endgame. Its random games earn a small, real edge in the first half.
