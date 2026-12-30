# Cold Shoulder

A two-player colouring game with chance. Both players know the pool of coloured digits. On your turn you draw
one at random from what is left and must put it on an empty cell that does not touch (corners included) a cell of
the same colour.

- If the digit you draw has nowhere to go, you lose.
- If the board fills, it is a tie.
- A colour with copies left but no legal cell anywhere is dead: whoever draws one loses.

The default is the 4x4 board with a bag of four each of six colours (pool 4,4,4,4,4,4), in colours chosen to stay
apart for colour-blind players. "See ahead" (none by default, one or two) shows both players the tiles that come next. 3x3 is available, as are other pools, a custom pool, and a fully random
version where every digit is a fresh uniform draw from a fixed number of colours. Opponents: clever, random, or a
second person at the same screen.

## Run Locally

```sh
python3 -m http.server 4177 --bind 127.0.0.1
```

Then open <http://127.0.0.1:4177/>.

## Settings and URL parameters

Settings are kept in `localStorage` (`coldshoulder.settings.v2`). URL parameters override them:
`size=3|4`, `pool=3,3,3,3,2,2`, `mode=pool|random`, `colours=6` (fully random), `opponent=clever|random|human`,
`first=me|opp|alternate`, `deal=one|three`, `ahead=0|1|2`, `numbers=1`, `hints=0`, `prompts=1`.

## The clever opponent

`src/engine.js` is DOM-free. The clever opponent maximises expected score (win +1, tie 0, loss -1) with ties between
equal cells broken at random. With 8 or fewer empty cells it solves the position exactly (expectimax over the random
draw, memoised up to the 8 board symmetries and relabelling of interchangeable colours). Above that it picks the cell
with the best average over 24,000 random playouts, which loses well under 0.01 of score per move against exact play in
the calibration runs. When tiles can be seen ahead it uses playouts throughout, starting each with the
visible tiles; its strength in that case (and with the default bag) has not been measured. Constants are at the end of `src/config.js`.

With pick-from-three (`deal=three`) it solves exactly from 8 empty cells, on a bit-mask version of the position
(typically under half a second, occasionally a second or two on a 4x4 board). Above that it takes the move with the
best average over 20,000 random games. In `experiments/mcts`, most of the measured strength of the computer player came
from the exact endgame.

## Tests and experiments

```sh
node --test tests/engine.test.js
node scripts/calibrate.js
node scripts/match.js 130 3,3,3,3,2,2 4
```

The tests check the solver against exact values from the C++ solver in the `dp` project (3x3 pools) and against a naive
expectimax on random positions.

## Licence

MIT.
