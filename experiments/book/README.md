# A proxy opening book

Base game (4x4, draw one, four each of six colours), the first two moves of each player: every board with 0 to 3
pieces and every drawn colour, up to symmetry and renaming of colours (846 states).

For each state the rest of the bag is shuffled many times, and each shuffle is solved exactly after every distinct
placement, as though both players could see it. The book move is the one with the best P(win) - P(loss), or
alternatively the best P(win). This is a proxy: real players cannot see the shuffle.

```sh
caffeinate -i sh run.sh 6 60
./bin/book report
```

`report` rewrites `results/book.txt` (readable, one entry per state) and prints how many choices are settled, meaning
the best move leads the next by more than two standard errors. It is safe to run while the simulation is going.
`results/samples.txt` holds the raw totals and is not committed.

## Testing the book in blind play

`booktest.cpp` pits a player who takes its first two moves from the book against the strong player (random games, exact
endgame), in draw one, over the same deals with seats swapped. Both books are tried.

```sh
caffeinate -i sh run_test.sh 6 20000
```

Results, 20,000 deals (book player's score against the strong player):

| Book | Score | Standard error |
| --- | --- | --- |
| best P(win) - P(loss) | +0.0067 | 0.0041 |
| best P(win) | +0.0028 | 0.0043 |

Neither is clearly better than no book, or than the other (difference +0.0040 +- 0.0051).
