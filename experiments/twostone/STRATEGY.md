# Forcing a tie: 4x4, six colours, full board is a tie

A corner square touches 3 squares and an edge square 5, so with six colours they can always be filled. Only the four
centre squares can ever become dead. Fill all four and the game is a tie.

## Second player

Put your stones in empty centre squares on your first two turns, until all four are filled.

## First player

1. Put your stone in a centre square.
2. On your second turn, fill two more centre squares so that any centre square still empty touches at most three
   colours. (Matching a colour already next to it helps.)
3. Exception: the second player's two stones share a new colour and between them touch every empty centre square.
   Then put one stone in a centre square in a third colour, and the other so that the two empty centre squares touch
   only three colours.
4. On your third turn, fill what is left of the centre.

Example of the exception (A yours, B theirs), then a reply:

```
. B . .      . B . .
. A . .      . A C .
. . . .      . . . .
. B . .      . B A .
```

Checked by computer against every reply.

# Five colours: the second player wins, with no simple method found

Winning first replies, up to symmetry and renaming of colours (first player's stone is the A named; rows top to bottom):

| First stone | Winning replies |
| --- | --- |
| corner a1 | A c2 with B d2 |
| edge b1 | B b2 with A a3; or B b2 with B a4 |
| centre b2 | B b1 with B a3; or B b1 with A a4 |

Columns are a to d, rows 1 to 4. Over 40 lines with random first-player turns, the share of the second player's turns
that keep the win averaged 1% on the first turn, 13% on the second, 23% on the third and 100% on the fourth.

Each of these rules, imposed on every second-player turn, loses the win after at least one opening: fill the centre
first, corners first, outer squares first, never use the fifth colour.
