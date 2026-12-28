# New moves

Asked for by the user (Track B), on its own branch `new-moves` until he has tried it.

| Who | Move | How |
|---|---|---|
| Sean | Hadoken, with an EX one | down, down-forward, forward + punch (two punches: EX) |
| Ryu, Ken | Hadoken in the air, one at a time, no EX | the same, in a jump |

Switch **New Moves** in the match rules (on unless it's turned off). Versus, training and online; never in arcade and the trials.
`kOnlineVersion` is 11 because of it: both PCs need the same moves.

Sean's is Ken's in every frame, hit and bit of gauge: the same animation with Sean's drawings, voice and boxes, and the same projectile
(records 40 to 43). The air one is Akuma's: his timing, path, projectile (114 to 116) and landing, with Ryu's and Ken's own drawings.
Its fireball is Akuma's in blue.

## How

Nothing in the game's code changes. `src/moves/new_moves.cpp` makes longer copies of three of a fighter's lists in memory that the game
never uses (0x8350EC40 to 0x83510000, the same address on every PC) and points the game at them, or back at its own when it's off:

- commands (`0x82E3E598`): 56 for each fighter. Sean's place 33 and Ryu's and Ken's 47 are free. The game only makes ready as many as
  it thinks a fighter has (`sub_8233E450`), so before `sub_8233AA40` reads a fighter's inputs, `sub_8233A768` is run for the new one if
  it's found turned off;
- Sean's tackle (place 28) is back, down, forward, with or without the diagonals, and came out for any Hadoken within a sixth of a second of
  a step back. With the new moves on, its half circle has to go through down-back;
- lines from a command and strength to an animation (`0x82DF4984`);
- attacks (`0x820F92B0`, copied to `0x83372D20` and from there to the fighter by `sub_8232F210`).

The air move runs Akuma's function (`sub_82465A78`, number 25) with Akuma's paths, set for just that call. Ryu's and Ken's own tables have
an unused number there.

The colours are in `src/colours/projectile_hook.cpp` (`PrepareNewThrown`): Sean's file has black where the others have the blue of the
Hadoken, and nobody else has Akuma's pictures, so both get rows of their own, for each player two of the free ones.

The pictures for the air throw are those of the heavy punch in a jump, but with Akuma's open hand for the fist (`WithOpenHand` in
`src/colours/fighter_picture.cpp`). They're made from the player's own files as a fight loads and lent to the game only while it draws the
move, so the punch keeps its fist. Skin and gloves have the same colour numbers in all three files, so the hand follows every outfit.

## Checked

The game's own code in an emulator, frame by frame: Sean's four against Ken's, the air ones of Ryu and Ken against Akuma's (states, timing,
path, projectile, gauge, landing), and their old moves with and without the new ones. Not checked there: hits, which are the game's own
from the projectile on, and the computer as an opponent, which never uses the new moves.
