# Which eight-piece positions give a big edge?

Draw one. Every legal eight-piece board, up to symmetry and renaming of colours, solved exactly.

```sh
caffeinate -i sh run.sh 6
./bin/extremes report
```

The second command gives the extremes found so far, and may be used while the run is going.

## Results (all 738,278 boards, 2027-01-01)

Score is P(win) - P(loss) for the player to move; the full output is in `results/report.txt`.

- Range -0.139 to +0.266, median +0.075. Only 2.7% of boards favour the other player; 2.7% are above +0.15.
- 84% of the best 1000 boards have all four of some colour placed (5% of all boards); none of the worst 1000 do.
- The mean rises with the number of centre squares filled, from +0.05 (none) to +0.13 (four).
