# Combo Edit: what we know

The player puts moves in a row for a fighter (four combos each, up to eight moves), and a click of the right stick plays it in training and
Versus. **Test version, branch `combo-edit`. Not yet seen in the running game.** It isn't in online matches: there both PCs would have to
play the same buttons, so they'd have to go in where the controller is read and not where the fight takes them.

- `src/combos/combo_set.*`: each fighter's list of moves, and the text of `data/combos/NN.txt` (`2MK`, `236HP`, `236PP +3`: three frames later).
- `src/combos/combo_player.*`: looks at the fighter each frame and gives the buttons. It never writes to the game's memory.
- `src/combos/combo_editor*`: the menu. `combo_screen.*`: the main menu row, the controller, the files, and the hook.

## Addresses

For the game **without** the title update. A fighter's record and its fields are in [dip-switches.md](online/dip-switches.md).

| Address | What it is |
|---|---|
| `0x82340E78` | (fighter, buttons) Where a frame of a fighter starts. **Hooked**: here the combo's buttons go in |
| buttons | 1 up, 2 down, 4 left, 8 right, `0x10` LP, `0x20` MP, `0x40` HP, `0x100` LK, `0x200` MK, `0x400` HK. Directions as on screen |
| `0x82E3E598` | One list of 56 commands for each fighter. 20 to 27 and 38 to 45 are Super Arts, 28 to 37 specials, 46 to 55 in the air |
| a command | 12 half words (the ninth: 0 = punches, 4 = kicks), then steps of four: kind, frames, frames, direction (`0x8004` forward, `0x8008` back). 1 = a direction, 2 = a charge (42 frames), 5 = mashing, 7 = a spin, `0x1C` = the end |
| `0x8233AA40` | Reads the commands; a command that's done has its place set at input `+0x16 + 2 * number` |
| `0x8239C5E0` | Whether a move may be cancelled now: `+0x221` says into what, `+0x2E3` that it touched. Both are cleared as the next one starts |

A fighter: `+0x0B` looks right, `+0x44` frames of stop after a hit, `+0x39C` which fighter.

Checked: every special and super of all 19 fighters, from both sides, with the game's own command reader (153 moves, all taken).
