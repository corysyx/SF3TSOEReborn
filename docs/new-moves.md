# New moves

Asked for by the user (Track B), on its own branch `new-moves` until he has tried it.

| Who | Move | How |
|---|---|---|
| Sean | Hadoken, with an EX one | down, down-forward, forward + punch (two punches: EX) |
| Ryu, Ken | Hadoken in the air, one at a time, and an EX one with two hits | the same, in a jump |
| Ken | his Hadokens burn the other fighter: only the look, but the EX one is Akuma's strongest fire Hadoken, three hits | as before |
| Ryu | lightning instead of fire in his EX Hadoken, and in the Shinku Hadoken | as before |

Switch **New Moves** in the match rules (on unless it's turned off). Arcade, versus, training and online; never in the trials.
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

What a hit is (fire, electricity) and how hard it is come from the game's list of hits (`0x82C56B80`, 16 bytes each; bits 4 and 5 of the second
byte: 1 fire, 2 electricity). Two fighters share some of them, so they stay as they are, and `sub_822FBF78`, which gives a fireball its hit,
is followed by a change to that one fireball (`FireballOf`). The number of hits is set as it appears (`sub_823AFD00`). What's drawn for them is in
`AllLivened`, in the fighter's own colours.

## Checked

The game's own code in an emulator, frame by frame: Sean's four against Ken's, the air ones of Ryu and Ken against Akuma's (states, timing,
path, projectile, gauge, landing), and their old moves with and without the new ones. Not checked there: hits, which are the game's own
from the projectile on, and the computer as an opponent, which never uses the new moves.

## Choosing them (`src/moves/pick_moves.*`, `pick_overlay.*`)

- `sub_822DCF90` is one frame of picking a fighter, for each player. While the cursor is on Ryu, Ken or Sean, a box on that player's side says whether the new moves are on, and Back (Select) changes it. The game doesn't see that button there. The choice is kept in `new-moves-off.txt` and fixed for the fight as the fighter is picked.
- `HasNewMoves(player)`: the lists are shared by both fighters, so what differs between them is asked for each player: whether the new command is made ready, and the fireballs. It's decided when the fight's settings are made and again each time that a fighter is set up (`sub_8232F210`).
- Online the box is only for one's own player. The choice travels in the first colour of the full set, which is never drawn: "NM" and 0 or 1. Both PCs read it from there for both players. `kOnlineVersion` is 12 because of it.
- To do: put the choice where the Super Arts are picked, on the same plates. With "All Super Arts" that step is skipped (`sub_822DC0F0`, by `sub_822D3CF8` and `sub_822D3D40`). `sub_822DDF18` reads the buttons there; the row is at `0x834357FC`, the plates are objects of type 0x4F, and sharp pictures are drawn by `sub_821FDC60(object, entry)`, where the entries at `0x82E59D38` (0x8C bytes each) are the names.

While Ryu charges the Shinku Hadoken there's electricity in his hands (`ChargingPictures` in `src/colours/projectile_hook.cpp`).
