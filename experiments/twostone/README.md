# Two stones a turn

Perfect information. The first player places one stone, then each turn is two stones of any colours; a colour may
never be next to itself. A player who cannot place a stone loses.

```sh
sh run.sh 4 6 1
```

Results on 4x4 with best play, the same after a corner, edge or interior first stone:

| Colours | full board is a tie | part turn loses |
| --- | --- | --- |
| 4 | first player wins | first player wins |
| 5 | second player wins | second player wins |
| 6 | tie | second player wins |

On 3x3: with 6 colours, a tie or a first player win; with 4, a second player win under either rule.
