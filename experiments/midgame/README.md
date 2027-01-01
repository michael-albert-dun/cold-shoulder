# Does the early game matter? Positions after eight random pieces

A fixed sequence of eight colours is placed at random (legally), and the position is solved exactly with the later draws
unknown. `midgame.cpp` does draw one (`--preview 1`) and pick from three (`--preview 0`).

```sh
sh run.sh 6 1000 0
```

Arguments: workers, placements per sequence, preview, and optionally a comma-separated list of sequences.

Draw one, 1,000 placements each: mean P(win) for the player to move 49.5 to 51%, standard deviation 1.2 to 1.7 points;
P(win) - P(loss) mean 0.075, standard deviation about 0.035. No position was already decided.

## Pick from three (`results/midgame-q0.txt`, 1000 placements per sequence)

Score is P(win) - P(loss) for the player to move.

| first eight colours | mean win / tie | score mean, sd | middle 98% of scores |
|---|---|---|---|
| ABCDEFAB | 47% / 32% | +0.26, 0.06 | +0.15 to +0.55 |
| ABCADBEC | 46% / 34% | +0.25, 0.05 | +0.15 to +0.45 |
| AABBCCDD | 43% / 38% | +0.24, 0.04 | +0.12 to +0.33 |
| AAABBBCD | 42% / 42% | +0.25, 0.04 | +0.17 to +0.35 |

No placement favoured the other player or was already decided.
