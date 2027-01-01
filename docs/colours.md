# Fighter colours: what we know

Found on 2026-12-27 by reading `default.xex` (SHA-256 `1eb11602...cfab6e`), for the game **without** the title update.

## The files

`assets/Colors/plNNpl.bin`, 3584 bytes: 28 rows of 64 colours. Gill's (`pl00pl.bin`) is twice as long: the same 28 rows, then again with the
fire (17 to 31) and the ice (1 to 15) on the other side, for when he turns around. He has two outfits, 0 for the punches and 1 for the kicks.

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

## Gill glows

Found on 2027-01-01, after a match where both Gills had colours of their own and both looked as always.

- As a round starts, `0x8232F130` makes an object of kind `0xC5` for each Gill (`0x8232EDC8` runs it). From the moment he first stands, every four frames it has
  `0x8232F0E0` (the object, the steps, a row of the table) copy **colours 0 to 47 of both his rows** (0 and 8 of his 16) from steps that are in the program:
  21 of them, for each outfit and each way he faces (`0x82E385E8` has the four lists: `0x820FB280`, `0x820FB328`, `0x820FB3D0`, `0x820FB478`; a step is
  frames, a mark for the last one, and 64 colours). Light runs down each side, the lower legs and the hair flare up, the cloth shimmers.
- So of what the file gives, only colours 48 to 63 were ever seen in a fight, and every part that Colour Edit has for him is below 48. The menus draw him
  themselves and showed the changes; the fight never did. Nobody else has such an object: in fights of all 20 fighters against themselves, run with the game's
  own code, nothing but this and the copying of files wrote a fighter's rows (Twelve's rows are kept and put back around his copy of the opponent, whose
  colours come from a file of their own, as the game means it).
- **Hooked** (`sub_8232F0E0` in `colour_hook.cpp`): after the game has painted a step, `GlowInHisColours` (`colour_set.cpp`) puts the player's colours into it.
  Nearly every colour of a step is one of the row's own from another place in the same part; it becomes his colour from that place. The few others are his
  colour from the nearest place, lighter or darker by as much. With nothing changed a step stays exactly the game's.
- The fight doesn't change: the step counter is the object's own and isn't touched, and the table of colours isn't among what's kept for winding back. Both PCs
  do the same with the colours that came for the other player, so `kOnlineVersion` stays.
- A fighter is drawn with row 0 or row 8 by the way he faces (`0x822EF440`: `+0xA` and `+0x233`), and `0x822EF340` copies that row for the graphics card each
  frame (`0x8230AFC8`). For the others row 8 is the outfit a second time; for Gill it's him turned around.
- Checked: the real steps of both outfits and both rows with each part changed, and each colour alone; whole emulated fights with the player's own file, on
  either side of the screen, and knocked out (the glow stops on its first step, in his colours); `first_match_test` and the two PCs in `tests/host`.
  **Not yet seen in the running game.** Resurrection itself wasn't run: by the code the glow waits through it and goes on.

## The player's own colours

`data/colours/NN.txt`, one for each fighter, by the game's number (02 is Ryu). The format is in `src/colours/colour_set.h`. Online, the
other player sees them too.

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

**Built, all fighters, used in the running game; the parts from 28 December (evening) not yet.** `src/colours/`:

| File | What |
|---|---|
| `menu_row.cpp` | Makes a copy of the player's `screens.zip` with a COLOUR & PROJECTILE row in `mainMenu.gfx`, each time the game starts |
| `colour_screen.cpp` | Shows the game that copy (`data/colour_edit`), opens on the row's message (`0x822734A8`), takes the controller, saves |
| `colour_editor.cpp` | What each press does |
| `part_names.h` | The parts of the fighters without a gi: which colours each one is |
| `colour_editor_draw.cpp` | The drawing, with the lobby menu's canvas, now in `src/lobby/canvas.h` |

If the row is missing, the log says why (`[colours] ...`).

**28 looks for each fighter** (Gill: 2 and the custom ones): the original ones, 7 from each colour pack that's installed, and 7 custom ones, which start from the original outfit in the same place. A look is
its number, `row * 7 + column`; in the text file all but the original ones are `outfit 100` to `120` (`RowOfLook`), and their projectiles are under `outfit 7` to `27`. **Brightness and saturation** (`Adjusted` in `tints.cpp`) are only in the colours: when a
part is picked again, `FindDye` finds the chart's colour and both sliders from them. They come after the chart's colour, and with ORIGINAL they change the original colours.

## The colour packs, and the menu after picking a fighter

- `0x821E66B0` has a table of 20 fighters by 10 sets. 0 is the original, 1 a second set of the game's own with 6 outfits (its icons are called ColorpakWinning; file rows 7 to 12), and each colour pack
  goes in the first free place, **in the order they were opened**. So a pack is found by its name at `+0xA04`: `DLC_CP1`, `DLC_CP2` (`pack_looks.cpp`). The table hangs on who's signed in, at `+0x2E6B10`.
- In a pack's text file `Default` is the heavy kick (`0x82A8C478` has the names in order).
- Picking goes in steps for each player, `0x83436520 + 4 * player`: 2 a fighter, 3 waiting, 4 a Super Art, 5 ready; `0x822DC5C0` runs one frame of them. `pick_look_hook.cpp` doesn't let step 4 run while
  the menu is there. That alone doesn't make the game wait when no Super Art is picked: see "When the screen goes on" below. The choice is in the row of the Super Art (`0x834357FC`), as the versions of Move Edit are afterwards, with other marks (`pick_look.h`).
- Taking a look sets the outfit, lends the game the pack's place in the player's setting (`+0x294` + fighter), and has the full set filled in again, online sent again (`0x82219EF8`).
- A custom look isn't in the game's table: while the set is filled in, the player's setting is `0xC0` + column, which only our hook of `0x821E66B0` sees. The row is always there, empty ones too, because the
  other PC can't know which are; an empty one is the original outfit.
- Online both PCs go through the menu with the same buttons, so each must know which packs the other has: a byte in the greeting (`Greeting::packs`, `kOnlineVersion` 19). The other player's box only says that he's choosing.
- **Checked** with this code itself on the game's own steps in an emulator: both players, packs in any order, the same fighter twice, time running out; the colours in the fight; and as two PCs of which one has no
  packs. **Not yet seen in the running game.**

### When the screen goes on, and whose controller it is (2 January 2027)

Read from the game and run with its own select code in an emulator (`0x822DA7E8` and what it calls), with our hooks in it; the player's video and log of 1 January agree to the frame.

- **The steps don't decide when the screen goes on.** `0x822DE2A8` (phase 0 of `0x83435DA0`, each frame from `0x822DAA30`) lets it go on when every person's "done" word, `0x834361C0 + 2 * player`,
  is negative. The phases after it are the VS part, still the same screen: `0x822DC5C0` keeps running for both players, and an attack button skips its wait (`0x822D4CD0`).
- With a Super Art to pick, step 4 sets done to 1 (`0x822DDF18`) and the picked plate makes it negative when it has turned (`0x822D90B0`). Holding step 4 back for the menu is enough then.
- **With none to pick** (switch 63 "All Super Arts available", switch 35 "Super Arts" off, or Gill) the plates' own steps (`0x822DC0F0`, each player's at `0x83436521 + 4 * player`; `0x822DC2A8`)
  go by the fighter's pick alone: a count of 40 frames (`0x83436204`), then done is `0xFFFF`, whatever step 4 does. Until 2 January the screen therefore went on 40 frames after the pick with the menu
  open, in every mode; the menu stayed over the VS part, and the button for the look skipped that and was taken after the match had been set up.
- **Training and parry training** (modes 3 and 4) have one controller for both sides. `0x822DA8E8` goes by `0x8343647B`: 0 the other side's controller is emptied, 1 it's handed over now (with "last
  frame" set to the same, so that a button that's down doesn't count again), 2 it's copied every frame. It becomes 1 when the first side's Super Art is picked (`0x822DCF18`) or, with none to pick, at
  once with the count above (`0x822DC488`). So one stick moved player 1's menu and player 2's cursor, and the button that took player 1's look picked player 2's fighter in the same frame.
- **The fix** is one place: our hook of `0x822DC0F0` (`plates_hook.cpp`) doesn't run the plates' step of a player for whom there is no Super Art to pick while `LookIsToCome()` says that his look isn't
  taken yet (`pick_look_hook.cpp`: a person, fighter picked, step 2 or the menu's mark in the row; all of it is among what the game saves, so both PCs of a match say the same). The count of 40 frames and
  the controller's handing over start when the look is taken. Somebody with versions of Move Edit gets the plates anyway (`PlatesAsk`), which wait as a Super Art does.
  And should the screen ever be on its way out with a menu open (`0x83435DA0` not 0), the menu closes at once with the look under its cursor, as when the time runs out.
- It changes when an online match's select screen goes on (with "All Super Arts", "Super Arts" off or Gill), so both PCs need it: `kOnlineVersion` 36.
- **Left as it is:** two quick presses on a look also take the first plate (the version ORIGINAL or the Super Art under the cursor): each press is one step, but a double tap goes through both.

### A side that nobody is signed in for (player 2 in training)

- The list of players has only who's signed in. For the other side `0x8222D838` gives -1 and the game takes one of the seven original outfits by the button (`0x82327D78`); `0x8222D8E8` has no full
  set for it, so `0x8230B690` paints the fighter from his file. A pack or a custom look can't be kept in a player's setting there: there is no player. Until 2 January the menu offered them and only the
  button's column came out (Pack 1 Medium Kick as the original Medium Kick).
- Now `pick_look_hook.cpp` keeps that side's look itself (`LookOfSideWithoutPlayer`): as it's taken, the full set is made by the game's own `0x821E66B0` from the table, the fighter, the pack's place (or
  `0xC0` + column for a custom look) and the outfit, exactly as `0x82221AB0` makes a player's, and kept on our side. Our hook of `0x8222D8E8` gives it when the game has none, and the game goes on as
  for anybody with a set; `LookWorn` and `ReadFullSet` in `colour_hook.cpp` answer from it too, so the file's rows, Ryu's belt, effects and projectiles follow that look, and the fight is painted again
  for it as for player 1 (`LoadAgain`).
- Nothing of it is written into the signed-in player's record, settings or save. It's his only while it fits: the same mode, fighter and outfit, a person on that side, nobody signed in for it, not
  online. Picking a fighter anew forgets it. A rematch keeps it.
- **Checked:** `tests/host/two_pcs` ("nobody signed in": packs, custom looks, the same fighter twice, Gill, rematches; fails on the code before) and `tests/host/select_waits_test.cpp` (the order in
  training, versus and arcade with and without a Super Art to pick, versions, the timer; fails before). **Not yet seen in the running game**; `0x8230B690` with a set from us was read, not run.

### Online the menu's frames are played again

Online the game plays each frame at once with a guess of the friend's buttons, and when they arrive it winds back and plays the frames again (`0x821FBE58`, up to about a dozen, many times a
second). The log of 1 January 2027 has one pick of a look two to four times within 150 ms. What comes back by itself is what the game saves (420 places, `0x821F8128`): the step, the row
with our choice, fighter, outfit, the controllers, the timer. The players themselves (`*0x83358608`: outfit `+0x3AC`, pack, full set) aren't saved, and nothing of ours is. Two things went wrong
with that until 1 January, both found by `tests/host/two_pcs` (scene "wound back"):

- **The menu on the screen went back in time.** The overlay is drawn by another thread. Each frame that was played again wrote its own, older, picture of the menu: the cursor jumped back to
  where it was some frames ago, a menu whose look was already taken came back for an instant, and each time the frame with the fighter's pick came back the menu's colours and picture were read
  from disk again. Now only a frame that's played for the first time shows or hides the menu (`menu::FramePlayedAgain`, from the hook of `0x821FBE58` in `music_rewind_hook.cpp`), and the
  looks are read when a menu comes, not when picking starts.
- **The same fighter for both, the second picked just before the first takes a look.** The game gives the second player another outfit if the first has that one already (`0x822217C8`), and reads
  the first player's outfit from the player himself, where taking a look writes. Played again, the frame of the second pick found the look's outfit there that was only taken some frames later,
  so the two PCs could give the second player different outfits, and his menu started in different places on them. Before the game's own picking step runs, the other player now gets the outfit
  of that frame back (`OutfitOfThisFrame`). It changes nothing without winding back.

The scene plays the real hooks on two PCs, with random buttons (fast presses, held arrows, arrows together with attacks, the same fighter twice, Gill, the time running out), the friend's
buttons up to 12 frames late, and the same buttons again without any delay: both PCs must end in the same place as without delay, show the looks that the buttons lead to (our own and the
friend's), never let the screen see an older menu, and bring each menu once. The game around the hooks is a model written from the disassembly (`pc.cpp`), not the game itself. **Not yet
seen between two PCs.** Not changed: a frame that's played again plays its sounds again, as the game's own do, and sends the full set again (the same one).

One thing stays, and belongs to this kind of online play: with the same fighter for both, a player can take a look that the friend took a frame earlier, before the friend's buttons are here.
His menu closes, and some frames later it's back with that look greyed out, as it is on the friend's PC all along. He picks another one. Both PCs end the same.

## Online: both players see each other's colours

The game does it by itself. When a fighter is picked, `0x8222D838` fills in that player's full set, online only for our own player
(`0x82219EF8`), and sends it: `SF3NetMessage_PlayerColors`, 64 colours of four bytes and the player's place (`0x8220A000`; it arrives
in `0x822041D8`). Both take the set from `0x821E66B0` (all sets, fighter, colour pack, outfit, out). **Hooked**: our own colours go in
there, so they're on this screen and in the message. No packet of ours, so `kOnlineVersion` doesn't change.

- As a fight loads, `OwnSide` tells which fighter is ours. Our files never colour the other player's fighter.
- The file's 15-bit colours of the other fighter are changed to match the set that came, for the effects that use them.
- "Their colours and projectiles online: hidden" puts the original ones in the set, and leaves out their effects and projectiles too, on this PC only. It's switched with BACK
  on the first page of the colour menu (pressed and let go alone, as Start and Back together open the Esc menu) or in the Esc menu under Online, and kept as
  `data/colours/hide-other-player.txt`. While it hides something, the screen says so for ten seconds.
- Checked with the game's own functions above, run as two PCs that exchange the message: the painted strips and the 15-bit colours
  are the same on both, for both fighters. Not yet seen between two real PCs.

The list of players: `*0x83358608`, eight places from `+0x18`. A player: `+4` side in the fight, `+0x2A8` has a set, `+0x2AC` the set,
`+0x3AC` outfit, `+0x294` + fighter: colour pack.

### Two steps

Since 30 December: first a part (`kPieces`), then its colour (`kColour`). LB is brightness and RB saturation, and the same button again goes back to the chart; RT is two tone.
A or Start keeps the colour, B takes back this part only, X is the original for it. Start on the first step saves and leaves, X there puts all parts back and asks first (`kReset`).
On the list before that, A is always the colours; Y swaps a projectile for another one.

## Projectiles, effects, hit sparks, life bars

**Built, and used in the running game by both players.** The full set of effects (28 December) is tested with the game's own functions run as two PCs.

**Projectiles and effects** go with the fighter: rows 16 to 25 of the fighter's colour file. `src/colours/effects.h` has the names, the
rows and the pictures.

- **Which picture a projectile has comes from the game's own list**, at `0x82C19D60`: 226 offsets, counted from there. An animation is steps of 16
  bytes; the two bytes at `+6` are the picture. `0x820D7950` has a byte for each picture number that says which file it's in. By fighter: Gill `0x0001`,
  Alex `0x0620`, Ryu `0x0A20`, Yun `0x0DE0`, Dudley `0x1380`, Necro `0x1800`, Hugo `0x1CE0`, Ibuki `0x20C0`, Elena `0x27E0`, Oro `0x2E00`, Yang `0x33E0`,
  Ken `0x3940`, Sean `0x3D60`, Urien `0x41A0`, Akuma `0x4760`, Chun-Li `0x4C00`, Makoto `0x5280`, Q `0x59E0`, Twelve `0x6080`, Remy `0x6500`; `ef06` `0x72A0`,
  `ef07` `0x77B0`. The ten `ef07_*.bin` files are the same.
- In `ef07`: 8 to 28 the Hadoken of Ryu, Ken and Akuma, 29 to 49 the fire one, 56 to 63 Ryu's super, 64 to 71 his electric one, 79 to 90 Sean's super.
  The others have theirs in their own file: Akuma 848 to 861 in the air and 862 to 890 the supers, Chun-Li 1581 to 1607, Remy 928 to 935, Urien 1344 to 1431, Oro 1232 to 1487,
  Ibuki 1636 to 1684 (painted with the hit sparks' colours), Necro 912 to 927.
- Which move uses which animation isn't read yet; the fighters follow from the files and the order. Colours of pictures that aren't projectiles were matched by eye.
- Rows +1 to +6 of each player in the table `0x833771A0` (and again at +9 to +14) are file rows 16 to 21, from `0x8230A300`; 22 to 25 go to table rows 502 to 509.
- A picture's square says in its flags (`& 0x3FFF`) how many rows further on its colours are. From 32 on that's a row of `default.bin`, shared by
  both players: `effect 32` to `effect 63` in the text files, `PaintShared` in the hook. Player 1's changes go first when both want the same row.
- Gill's effects aren't in the menu: they're twice in his file, too.
- Rows 16, 18 and 22 to 25 are the whole fighter in one colour, 17 is grey smoke.
- Kept in the fighter's text file as `effect 16` and so on. Older builds don't know all of these and then use none of the file. Files of every build since 28 December
  are read whole by this one (checked with those builds' own code). One that can't be read is copied to `NN.unread-1.txt` before the menu saves over it (`keep_file.h`).
- They're the same rows for both players. When both pick the same fighter, one player's mustn't get to the other, so the hook puts
  the loaded file back as it was after the copy (unless the game has just given that memory back: byte 11 of the block).
- Online: packet type `kColours` of our link (`PackLook`: the effects, and what the projectiles look like with their colours and sizes; in as many packets as it
  needs, `SplitColours`, four times a second), sent from when a fighter is picked. "The other player's colours: off" covers it. **Seen between the two homes on 2026-12-28.**

**One projectile that looks like another** (`projectiles.h`, `projectile_hook.cpp`): in the menu, Y on a projectile. Kept in `data/colours/projectiles/NN.txt`,
with its own colours for each pair. **Tested with a stand-in for the game; not yet seen in the game.**

- A projectile is an object of type 13 (`0x823AFD00`). `+0x330` is its record, one of 243 at `0x820CCCF0` with 28 bytes each: `+8` is the animation while it flies,
  `+9` to `+12` how it ends, `+13` and `+14` its colour row for each player (by `0x820CE798`).
- `0x822EF440` draws an object. Only for as long as that takes, the hook gives it another picture (`+0x21A`) and colour row (`+0x23E`), and puts back all that drawing
  leaves behind. The animation has the hits in it and never changes, so neither does the fight.
- **Running out** (`EndShown`): `+20` of the record is how many frames a projectile flies: 6 to 35 for the Kikoken, 60 to 240 for Oro's disks, 999 for nearly all others,
  which leave the screen first. Then the animation at `+9` shows, also when it's off the screen. For those others it's pictures 1 to 6 of `ef06`, dust from the floor that was never meant
  to be seen. Until 31 December a Kikoken or a disk in such a look ended in it: solid black with Sean's super, mostly black with Remy's, one flat colour with the rest. Now it bursts as when it
  hits (`+10`). Checked with the game's own code: every projectile of every fighter as every look, its hits, blocks, clashes and running out, on both sides and as the other player's.
- The game has the pictures of the two fighters only. `0x83376200` says which files are there (12 bytes each: there, the squares, the pictures; the
  files are listed at `0x820D7038`, 20 bytes each). A file that isn't there is read by us and lent for the same moment.
- The colours go in rows 462 to 490 of the table, which `default.bin` leaves black.
- Online both players see it, each player's own on his fighter (`LookOf` in the hook). Life bars stay on the player's own screen. **Not yet seen between two homes.**
- **By button**: `outfit N` in the file starts what belongs to that button. Lines before the first one, from older builds, are for all of them.
- **Size**: `+0x24E` = 1 and `+0x250`, `+0x252` (63 is the size of the picture) make the game draw an object smaller, around its own point. `FittingSize`
  has the size that fits the projectile it stands in for, from how tall the pictures are and how many dots they have.
- **Turned** (`TurnFor`, `Turned`, `MakePictures`): Akuma's from the air (848 to 855) is drawn flying down by about 36 degrees and goes down by 42 (measured with the
  game's own code). On other projectiles it's turned level, and others are turned down on his. The turned pictures are ours, in the game's format, and lent as file 1 (Gill's),
  numbers 1380 and on, squares from 0x7000: the game keeps what it has drawn by file and number, so these mustn't be any that a fight uses.
- **Two drawings in turn**: most fly as two kinds of picture, one frame each, in colours of their own in the same row (`second` in `ProjectileLooks`); some have more colours as they
  end (`ends`). `ReadLikeChoice` gives the menu all of them, and TOP PICTURE and BOTTOM PICTURE as parts. Until 30 December only those of one picture could be changed.
- The menus' drawing has 16-bit numbers for its corners and no way around it, so no page may have more than 65,535 of them. The page of all projectiles has up to 56,000.
- **Throw it** (`throws.h`): the poses are from the game's own moves.

**Ryu's belt** has the same black (colour 1) as his hair and outlines. `WithOwnBelt` makes his pictures again with colour 42, which they don't use, for the belt: the
black dots nearer to the belt's lighter ones than to the hair's, and black patches in the middle of the suit. The hook puts that copy where the game looks for his
pictures (file 3) as long as a Ryu in the fight has a colour for it. Checked on all 939 pictures: nothing else in them changes.

**The chart** (`tints.*`) has 288 colours: 24 hues by 9 tones, 24 steps from white to black, 24 creams to browns, and whites and blacks with a hint of colour. Files keep the
colours themselves, not their place in the chart, so the chart can change.

**Two tones**: a colour for the light shades and one for the shadows. **Ready-made suits** (`gis.h`) and copying between Ryu, Ken, Sean and Akuma change colours
2 to 15 and 18 to 31 only, the same clothes on all four; 34 to 47 are the skin.

- Akuma's pillars of flame (1112 to 1155) are drawn with file row 19 (record 222), not 20.
- The first byte of a square says how much of it is used: bits 5 to 7 the width and 2 to 4 the height, in eights. Turned pieces are turned within that.

**Hit sparks** have their colours in the program, at `0x820FF1C8` (player 1, orange) and `0x820FF248` (player 2, green), 64 each, big
end first. `0x8230A170` puts them in rows 7 and 15 of the table for player 1, 23 and 31 for player 2. **Hooked.** Colours 1 to 8 are a hit, 16 to 23 a
flash, 48 to 55 a ring. Found from a screenshot, whose colours fit exactly. `data/colours/hit-sparks.txt`, `outfit 0` and `outfit 1` are the players.

Which row a spark is drawn with is in the list of kinds at `0x820F2D00` (12 bytes each: the animation at +2, at +9 an index into `0x820F29EC`; 0 is the player who
hits). The hits and the flash are the player's; the blocks and the rings that show (pictures 1265 to 1274) are in shared row 32, so they have entries of their own. RINGS of
player 1 and 2 are ROUND FLASH since 30 December. Landing dust (row 32, 56 to 62) has no entry yet.

**A look is picked after the fighter's file has loaded** (`0x8230A300`), so what is got ready there is for the wrong look. Projectiles are got ready again as a fight starts
(`PrepareForFight`, at the end of `0x8230A170`, which each fight and each rematch calls).

**The first match and the rematch.** Only a rematch loads the file with the look that was picked. So until 31 December the first match had, for the look under the cursor as the file
loaded: Gill whole, the two-byte colours of everybody (60 of 63 were another look's), Ryu's belt, effects of the other player that came after his file, and whether he's hidden.
That's why an opponent who was hidden showed his colours in the first match, if he had moved to another outfit, and lost them at the rematch. `LoadAgain` in the hook keeps the
file, and as a fight starts has the game copy it once more when anything that it goes by is different (`PaintedFrom`). It writes only the table of colours in use, which isn't among
what's saved for winding back. `tests/host/first_match_test.cpp` runs the hook for both.

**Rows that both share, from 32 on.** With one Urien, or two with the same changes, his sphere is painted in the shared row. When two of the same fighter have different ones the
shared row stays as the game has it, and each player's own things are drawn with a row of his own (`PrepareOwnRows`, `DrawnInOwnRow` in `projectile_hook.cpp`): the object says whose it
is (`+0x396`), and its picture which row it wants. Checked with the real drawing hook on all pictures of Oro, Sean and Urien, and in emulated mirror fights for who owns the sphere, the thunder
and the junk. The blocks, rings and the big burst (row 32) are one set on each PC: the player's own.

**Hit sparks online**: both sets are sent with the rest (`SentLook::sparks`, records `0x70` and `0x71`). Each side has the sparks of whoever plays it: his PLAYER 1 set on the left, his
PLAYER 2 set on the right. Where he made none, or he's hidden, this player's own for that side stay.

What the other player made is sent four times a second from his pick on. If it still comes after the fight began, the log says so and it shows from the next match on (`SeeLateColours`).

**Life bars** are `hirez/hud/main.dds` in `assets/zip/hirez.wad.zip`, 1232 by 1280, DXT5. `life_bars.cpp` has the places. Each of 7 parts has 8 shades from light to dark;
a changed shade moves the dots near it, by changing only the two colours of each square of 4 by 4. A changed copy of the zip is made as the
game starts and goes with the changed main menu in `data/colour_edit`, so changes show after a restart. Only on the player's own screen: `data/colours/life-bars.txt`.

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
