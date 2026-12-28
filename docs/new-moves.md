# New moves

Asked for by the user (Track B), on its own branch `new-moves` until he has tried it.

| Who | Move | How |
|---|---|---|
| Sean | Hadoken, with an EX one | down, down-forward, forward + punch (two punches: EX) |
| Ryu, Ken | Hadoken in the air, one at a time, and an EX one with two hits | the same, in a jump |
| Ken | his Hadokens burn the other fighter: only the look, but the EX one is Akuma's strongest fire Hadoken, three hits | as before |
| Ryu | lightning instead of fire in his EX Hadoken, and in the Shinku Hadoken | as before |

Switch **New Moves** in the match rules (on unless it's turned off). Arcade, versus, training and online; never in the trials.
`kOnlineVersion` is 13 because of it: both PCs need the same moves.

Sean's is Ken's in every frame, hit and bit of gauge: the same animation with Sean's drawings, voice and boxes, and the same projectile
(records 40 to 43). The air one is Akuma's: his timing, path, projectile (114 to 116) and landing, with Ryu's and Ken's own drawings.
Its fireball is Akuma's in blue.

## How

Nothing in the game's code changes. `src/moves/new_moves.cpp` makes longer copies of three of a fighter's lists in memory that the game
never uses (0x8350EC40 to 0x83510000, the same address on every PC) and points the game at them, or back at its own when it's off:

- commands (`0x82E3E598`): 56 for each fighter. Sean's places from 33 and Ryu's and Ken's 47 are free. The game only makes ready as many as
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

## Sean's Shoryuken

Ken's in every frame, height, box and hit, without the fire, on the motion of the Dragon Smash, which is off while it's chosen (`ReplacedCommand`). Sean's file has every drawing of it at the same numbers as Ken's.

- Command place 33 is Ken's (28); his Hadoken is at 34, as the lower place wins. Move number 17, line 5 of his list.
- The animation is copied to our room with Sean's pictures and voice. The third half of a step counts through the flames that Ken's heavy and EX ones have, so it's 0.
- Paths, boxes and hits are lists of the fighter's own, so for each frame of the move (`sub_82463350`) he borrows Ken's (`UppercutTables`), and `sub_82469AD8` runs it. His hits don't burn (`sub_822FBF78`).
- The room is for the two fighters who are there: Sean's part is twice as big, and Ryu's goes where the other one isn't.
- Checked in the emulator against Ken's: the same but for one dot of rounding.

## Move Edit (`src/moves/move_list.*`, `move_editor*`, `move_screen.*`)

A row on the main menu, under COLOUR & PROJECTILE. For each fighter but Gill the player makes up to five versions: any special move or Super Art taken off, any of the new moves added, and a name.

- `move_table.inc` has every fighter's moves: which of his 56 commands each one is, its motion, and the pictures and times of its animation for the preview. All of it was read from the game. The names of the Super Arts are the game's; which command belongs to which Super Art comes from `sub_822C22F8`.
- Taking a move off: its command gets the game's own mark for one that the fighter doesn't have (0xFFFF), each time before `sub_8233AA40` reads his inputs. Tried in the emulator for nearly every move of all 19: the move is gone, and what else its motion can be (a Shoryuken in a double quarter circle) comes out as before.
- Sean's Shoryuken and his Dragon Smash have the same motion, so only one of them can be on.
- Kept in `data/custom-moves.txt`. The first time Ryu, Ken and Sean have one called NEW MOVES, with all of theirs.
- **Online** both PCs need the same versions, or the fight would come apart. So each side's come with the Hello and the Welcome (`Greeting::moves`): nobody is connected without them. Both use what was sent then until the next connection. The names aren't sent.

## Choosing one (`src/moves/plates.*`, `plates_hook.cpp`)

After a fighter is picked who has versions, the plates of the Super Arts show ORIGINAL and their names. Up and down go round them, any punch or kick (or Start) takes the one in front.

- With "All Super Arts" the game leaves the plates out (`sub_822DC0F0` asks `sub_822D3CF8` and `sub_822D3D40`). While it asks for a fighter who has versions, both say no. When a Super Art has to be picked too, that comes first and then the same plates again.
- `sub_822DDF18(player, buttons just pressed)` is one frame of picking there. `0x834357FC` (two bytes for each player) is the row and `0x834350C2` which way the plates turn. Our choice is in the same two bytes (`Keep`), and once it's made in `0x8343544C`, the last Super Art (`KeepChoice`). The game saves both with its state, so online it's wound back with everything else.
- Objects of type 0x4F are the plates, 0x50 (`sub_8236C040`) the names on them, 0x32 the arrows. Sharp pictures are drawn by `sub_821FDC60(object, entry)`: a list at `0x82EFC698` of at most 256, 0x38 bytes each. The names are the entries at `0x82E59D40`, 0x8C bytes each, by `3 * (20 * player + fighter) + Super Art`. Our words are pieces of those same sheets. They have no numbers and no Q, so those are put together from parts of letters.
- `HasNewMoves(player, choice)`: the lists are shared by both fighters, so what differs between them is asked for each player. It's decided again each time that a fighter is set up (`sub_8232F210`).
- The computer's fighter is always the original. Online the other player's plates only say CHOOSING.

## Ryu's two Super Arts

Each comes out with whatever Super Art was picked: `sub_82358658` (may a Super Art come out now) is asked by the game first, and only after a no with ours, for which the command's place is lent to his gauge for that call.

- **In the air** (place 38): Akuma's command, path, times and fireball (record 118), with the poses of Ryu's own air Hadoken. With Electricity on it's drawn as his electric Hadoken, turned and bigger, else as Akuma's in blue.
- **On the ground** (place 23, down, down-back, back, twice, and a kick): his EX Tatsumaki after the flash of a Super Art, four times round. `HoldSpin` keeps him at the height of the EX one (13 dots) until the last hit. The pose of the flash has to last longer than the flash (about 50 frames): while everything stands still his attack's own code isn't run, he'd miss the start of his jump and never land.
- Checked in the emulator: both come out, end and use the stock like his own; his three own Super Arts are the same to the frame. **Not checked: hitting somebody.**

Ken's air Hadokens, EX too, have the shape of Akuma's. With Fire on they're in the shades of his fire (`InShades`), else in blue. There's no electricity in Ryu's hands any more while he charges the Shinku Hadoken: the user didn't like it.
