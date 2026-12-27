# Fighter colours: what we know

Found on 2026-12-27 by reading `default.xex` (SHA-256 `1eb11602...cfab6e`), for the game **without** the title update.

## The files

`assets/Colors/plNNpl.bin`, 3584 bytes: 28 rows of 64 colours. Gill's (`pl00pl.bin`) is twice as long and laid out differently.

| Rows | What |
|---|---|
| 0 to 6 | The fighter in the normal colours. By the order of the game's icon list: X, Y, RB, A, B, RT, X+B+RB. **Check in the game** |
| 7 to 12 | The colour packs' colours, X, Y, RB, A, B, RT by the same list |
| 13 to 15 | Empty |
| 16 to 21 | Effects, the same for every outfit |
| 22 to 25 | More for the same fighter, copied to another place |

A colour is two bytes, low byte first: `1 rrrrr ggggg bbbbb`. Colour 0 is see-through.

Ryu's row: 2 to 15 the gi, 18 to 31 the same shades again, 34 to 47 skin, 54 to 63 the headband. Seen from the shades, not yet in
the game. `plNNplm.bin` (16 rows) hasn't been looked at; it may be the pictures of the fighters.

## Addresses

| Address | What it is |
|---|---|
| `0x82309C60` | Loads a colour file; `0x820FF2C8` lists them (8 bytes each: place, kind, file number) |
| `0x8230A300` | Copies the picked outfit out of the loaded file. **Hooked** in `src/colours/colour_hook.cpp` |
| `0x8222D8E8` | (list, 64 colours out, player) Gives a player's full set, four bytes a colour, from the player's data at `+0x2AC`; `+0x2A8` says there is one. **Hooked** in the same file |
| `0x8230B690` | Turns a row into the strip a fighter is painted with. For rows 0 and 8 (players 1 and 2) it uses the full set when there is one |
| `0x82210600` | The same full set in two-byte colours, for effects |
| `0x83430FBC`, `0x8343630C` | Which fighter, and which outfit. One byte for each player |
| `0x833771A0` | The two-byte colours in use: 0x800 bytes for each player, and the outfit a second time 0x400 further on |
| `0x8230B5A0` | (first row, count) Sends rows from there to the graphics card. Player 2 starts at row 16 |

## The player's own colours

`data/colours/NN.txt`, one for each fighter, by the game's number (02 is Ryu). The format is in `src/colours/colour_set.h`. They
only change what this PC shows. The other player online sees the normal colours.
