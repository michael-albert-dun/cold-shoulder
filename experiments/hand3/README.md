# Choose-from-three variant (experiments)

A shared row of three discs is visible to both players. On your turn you choose one and place it on an empty cell that
does not touch (corners included) its own colour; the row is then topped up with one draw, from the pool or, in the
fully random version, uniformly from K colours. You lose if none of the three can be placed. A full board, or an empty
row once the pool is used up, is a tie. The playable game is not changed by anything here.

## Running

```sh
caffeinate -i bash experiments/hand3/run.sh      # 4x4 games, standard then ramp; resumable
```

From `experiments/hand3`, after the first run has compiled it:

```sh
bin/hand3 report            # table from the saved games (add --ramp for the ramp)
bin/hand3 solve             # exact 3x3 values, a few seconds (add --ramp)
```

**Opening ramp** (`--ramp`): the row starts with one disc; each of the first two players draws two
after moving, giving a row of 2 and then 3. Results are kept in separate files.

Players: "random" takes a random playable disc from the row, then a random legal cell. "clever" averages 100,000
random playouts over its candidate moves and solves exactly once 8 or fewer cells are empty. It is not proven optimal
on 4x4. In the exact 3x3 table, "best" against a random player means the best response, which exploits the random play.

Saved games are in `results/cpp-sim-*.txt`; each line is pool, matchup (0 clever v clever, 1 clever v random,
2 random v clever, 3 random v random), game number, result for the first player, turns, turns with a choice of colour.

## Checks

The C++ solver (`hand3.cpp`) reproduces all the exact 3x3 values, standard and ramp, of the separate JavaScript solver
(`engine3.js`), and agrees with it to within 1e-10 on 128 late positions, mostly 4x4. The JavaScript files are kept only
as that cross-check: use `run.sh`, not `sim.js`, for runs. `node --test check.test.js` checks the JavaScript solver
against a plain expectimax.

## Preview (queue) variant

No choice of colour: you must play the front tile, but the next L are visible (`--preview L`, L = 1 to 3; 1 is the
original game). `caffeinate -i bash experiments/hand3/run_queue.sh 6` plays 4x4 (6 = workers). Exact 3x3 values are in
`results/exact-3x3-preview*.txt`. Checks: preview 1 reproduces the earlier exact values of the original game
(3,3,2,1: first player 0.5560 / 0.0020 / 0.4421), and `node check_queue.js` compares 120 positions with an independent
expectimax.
