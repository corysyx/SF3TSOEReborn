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

Ryu, Ken, Sean and Akuma: 2 to 15 the top, 18 to 31 the trousers (the same shades in most outfits, but not all), 34 to 47 skin, 54 to 63 the headband. Seen from the shades, not yet in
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

## The fighters' pictures: `assets/Player/plNN.bin`

All numbers low byte first. Read by `src/colours/fighter_picture.cpp`, and checked by drawing all 19 fighters.

- A list of offsets, one for each picture; the first offset divided by 4 is how many there are.
- A picture: a count (2 bytes), then 8 bytes for each square: a step from the square before (left, up), flags (`0x8000` turned left to
  right, `0x4000` top to bottom), and the square's number.
- After the last picture, on a multiple of 4: a list of offsets of the squares, counted from that list.
- A square: one byte, whose low two bits give the side (8, 16, 32), then the dots, packed as the game's `0x82302258` unpacks them:
  `00` one dot; `01` 2 to 5 again from up to 16 back; `10` with the next byte, 2 to 65 again from up to 256 back; `11` pairs of dots
  that share their upper two bits. The bits of a dot's place are y, x, y, x and so on, lowest first.

File numbers skip 15: Chun-Li is fighter 15 in the game, and `pl16`. Picture 1 is the standing pose, but 17 for Oro.

## Colour Edit

**Built, all fighters but Gill, not yet seen in the running game.** `src/colours/`:

| File | What |
|---|---|
| `menu_row.cpp` | Makes a copy of the player's `screens.zip` with a COLOUR EDIT row in `mainMenu.gfx`, each time the game starts |
| `colour_screen.cpp` | Shows the game that copy (`data/colour_edit`), opens on the row's message (`0x822734A8`), takes the controller, saves |
| `colour_editor.cpp` | What each press does |
| `colour_editor_draw.cpp` | The drawing, with the lobby menu's canvas, now in `src/lobby/canvas.h` |

If the row is missing, the log says why (`[colours] ...`).

## The colour editor: the plan it was made from

The user wants it like the Color Edit in djultra64's UMVC2 (a Marvel vs. Capcom 2 port), in the look of Third Strike. The points below come
from its player guide. **Ideas only: its code is AGPL-3.0, so none of it may be copied or adapted here**, the same as 3SX.

| What | How it will be here |
|---|---|
| Where | "Colour Edit" on the main menu itself. An overlay in the game's look and font, like the lobby menu (`src/lobby`), not Flash |
| First screen | Pick a fighter, then go through the outfits. Each shows the button that picks it, and Original or Yours |
| Editing | The fighter twice in the same pose, original and yours. A box, then red, green and blue, or the whole shade lighter or darker |
| Boxes | Grouped, because there are about 60: for Ryu, gi, skin and headband. The guide's game has 15 to a set |
| Tools | Copy, Paste, Undo, Restore, Compare (held) and Save |
| Leaving | With unsaved changes: Save, Discard or Keep Editing |
| Kept | One design for each fighter and button, in `data/colours/`. Only what's shown changes, never the game's files or the fight |
| Same colours | Two players must be told apart: when both would look the same, one gets the original |
| To check | Colours come back after flashing, going dark and changing shape (Twelve). The pictures of the fighters are separate |
| Online | The other game keeps to the original colours. Here `SF3NetMessage_PlayerColors` may be able to show them to the friend |

Order: 1. a changed colour seen in a fight; 2. Ryu's standing picture drawn twice; 3. the editor for Ryu; 4. the other fighters.
