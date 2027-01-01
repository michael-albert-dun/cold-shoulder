# Perfect-information variants on 4x4

Best play, no chance elements. Build with `sh run.sh`. Each program runs on one core.

## One or two stones a turn

One stone opens. "First different": the first n stones (n = number of colours) must all differ.

| colours | one stone a turn | two stones a turn |
|---|---|---|
| 4 | tie, but an edge opening loses | first player wins |
| 5 | tie | second player wins |
| 6 | tie | tie (second player wins if a part turn loses) |

The first-different rule changes none of these. `./bin/solve 6 2 1 6` is six colours, two stones, full board a tie,
first six different.

## Taking the centre, six colours

Only the four centre squares can become dead.

One stone a turn (`./bin/centre`), with or without first six different:

- First player: open in the centre and keep taking centre squares. Any choice holds the tie.
- Second player: taking centre squares holds the tie, but not with every choice. With free colours it is enough to
  leave the remaining centre squares touching as few colours as possible (worst one first). No rule found with first
  six different.

Two stones a turn (`./bin/twostone-centre`), first six different:

- Second player: filling empty centre squares on the first two turns holds, whatever the choices.
- First player: open in the centre, then usually two more centre squares. Sometimes only one is safe.

One such trap: A at (2,2), opponent's B at (1,2) and C at (4,2) (row, column). Putting D and E both in the centre
leaves a centre square touching four colours. Instead, D at (3,3) and E at (4,4):

```
. B . .      . B . .
. A . .      . A . .
. . . .      . . D .
. C . .      . C . E
```

## Cyclic pool

The pool is topped up from ABC..ABC.., four of each colour, and is full from the first turn (`./bin/cyclic 5 3`).

| colours | pick one | pick one of two | pick one of three |
|---|---|---|---|
| 4 | second player wins | tie: only B in a corner | second player wins |
| 5 | second player wins | tie: only A in a corner | first player wins: B in a corner or C in the centre |
| 6 | tie, but a centre opening loses | tie | tie |

## Four colours, two stones a turn

Strategy notes are in `../twostone/STRATEGY.md`; `./bin/four` checks them.
