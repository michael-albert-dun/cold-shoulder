# Does the first move matter?

Perfect play with the whole colour sequence known. 4x4 board, sequences of 16 colours from 6, at most 4 of each,
uniform over such sequences. Each is solved after a corner, an edge and an interior first move.

```sh
sh run.sh 6 200000
./bin/first report results/first-move.txt
```

The first argument is the number of workers. Results are appended per sequence, so a stopped run resumes.

## Results: whole sequence known (200,000 sequences)

The first move changes the outcome in 20.1% of sequences. Mean score for the first player: interior -0.082, corner
-0.104, edge -0.126. With the first two colours the same: -0.034, -0.130, -0.163; different: -0.090, -0.099, -0.120.
Of the sequences where it matters, interior is a best move in 54%, corner 48%, edge 39%.

## Blind play

`blind.cpp` forces each opening and lets the strong player (random games, exact endgame) play both sides without
seeing the whole sequence: draw one, and look one ahead with matching or differing first two colours.

```sh
caffeinate -i sh run_blind.sh 6 20000
./bin/blind report
```

Results, 20,000 deals per group (first player's mean score; standard error 0.007):

| Group | corner | edge | interior |
| --- | --- | --- | --- |
| draw one | 0.043 | 0.062 | 0.074 |
| look one ahead, same colours | 0.079 | 0.094 | 0.096 |
| look one ahead, different colours | 0.087 | 0.088 | 0.102 |

Interior is at least as good as the others, but by little (0.03 at most). The clear gap between edge and the other
openings under full knowledge does not appear, nor does the large effect of matching first colours.
