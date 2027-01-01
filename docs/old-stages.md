# Stages of New Generation and 2nd Impact

**Every player makes these from their own disc.** The stages, their colours and songs are never in this repository, in a built game, or sent from one player to
another, online play included. Arcade files are only for looking things up while working on this; nobody needs them to play.

Made on each PC from the player's own **Street Fighter III: Double Impact** disc (Dreamcast). Nothing made from it is shared or committed.

## On the disc

`SFNG/B*.PK` (New Generation) and `SFNG2/B*.PK` (2nd Impact), on track 3. Squares of 16 by 16, one after another: a 16-bit number, little end first.
With the top bit: the same as square number n. Otherwise that many colours (0: empty), 1555 with the top bit for "there", then 128 bytes with 4 bits a dot
(up to 16 colours) or 256 bytes, in the Dreamcast's order (bits of y and x in turns), stored back to front in each group of 4 or 2. The squares are in the same
order in pages of 512 by 512. Pages 0 and 2 are the far picture, 1 and 3 the near one.

## In the game

`Stage/stageNN.ppg`: for each tile of 128 by 128 `pTEX`, the size (big end first, then up to a multiple of 4), `08 08 02 81`, how many boxes, the boxes, and a zlib stream
with a byte a dot. A box is a row of colours, its first square (0 to 63), and (how wide - 1) << 4 | (how high - 1). `Colors/bgNN0.bin` has the rows: 64 colours each, 1555, little end
first; the first is "nothing there". `sub_822CD028` loads them: `0x821021D0` + 12 * stage has a mask for each of up to three layers, the top bit for the first of 8 by 4 tiles,
and the file has only those that are set. **The file has to end with `pEND`**: the game goes from tile
to tile until it finds that, and never looks at the file's size. Stage 13 has `FFFFFF38` and `3FFFFFFF`, 64 rows, and little else, so it's the one that the pier stands in for.

**How fast the far picture moves** goes right behind the `pEND` of an old stage's `stage13.ppg`, 16 bytes: `oSTG`, the speed across and the speed up (65536 for as fast
as the near one, big end first), how deep the picture in front of the fighters is (a byte; 0: the stage has none, see "In front of the fighters"), three zeros. `FarMark` in `src/menu/old_stage_file.h` makes them. The game never sees them; `src/menu/old_stages_hook.cpp` takes them out of the
loaded file and moves the far picture only while it's drawn (`sub_822D6090`), to 512 + (near - 512) * speed, and up * speed. The game's own table of speeds (`0x82100A18`) is
copied into the state that's kept for a match online, so it isn't touched. The same function
draws the screens after a fight, with the stage's number still there and things of theirs on the far picture's layer; there the near one's beginning (`0x83388F70`) is 0 and in a fight 512, so with 0
nothing is moved. (Before that, the winner and what he says stood 512 * (0.75 - speed) too far to the right after a fight on an old stage.) All 62 tiles must be there, or the stage moves like the jungle.

**The picked stage's files** go in as the game loads stage 13, by `OldStageOfMatch()` (`src/menu/old_stages_here.*`): nothing for the jungle. `sub_8230DC30` (group 33) asks for all of a stage's
files, for every match; both of ours are read there. `sub_82383420` would start to read one in the background and gets the bytes instead. The place for the pictures is
300,116 bytes (a list of sizes in the game, `0x82E35F70`, not the file's), so a stage can't be bigger, with the 16 bytes. The colours are 8192. No folder is put on top of
the game's files: the list of those, with their sizes, is made once as the program starts.

**In front of the fighters** (a railing, a post, rain): a third picture, on 30 tiles more right behind the near one's in `stage13.ppg`. Below, under
"In front of the fighters".

**What moves** is in `moving.bin` beside the two files (format in `src/menu/old_stage_moving_file.h`). Without it, or when it's broken or from another making than
`stage13.ppg`, the stage stands still and the log says why. The game's own stages are never touched.

- **Where the dots are.** Each tile is a texture of its own (`0x82370F40`): 128 by 128, a byte a dot, plain lines of 256 bytes (32,768 in all, a new page), nothing swapped. The picture at
  `0x83376C00` (near: `+8`) points to a table at `+8`, whose first number is at `+0xC`: tile t of picture p is number `0x84 + 64 * p + t`, 4 bytes each, a texture's number first.
  `0x83310C00 + 0xB8 * number + 0x90` is what the game made, its first word the texture, and there `+0x1C` has how the graphics card is told, `+0x20` the dots' address with the format in the low 12 bits.
- **When they're written**: by the thread that draws, just after it has shown a picture (`RegisterTick`, from the swap in its list of commands), all at once. Nothing of the next picture
  is drawn yet, so none has half of a change. It's also the thread that takes the dots to the graphics card. From another one, a write at just that moment would be missed for good.
  `TriggerPhysicalMemoryCallbacks` tells the engine which pages change; textures, their number and their size stay, so nothing is added to the engine's memory of pictures.
- **Putting together** happens in a thread of its own, for the next picture: only the squares of 16 by 16 where a thing went away or came, and only those that look different are written.
- **Time** is real time, 60 ticks a second, from the match's start. It stops when the fight does (`0x834363D0`, top bit), and frames that are played again online don't count.
- **Rounds**: `0x83436208` counts from 0. It goes up before the screen is dark, so the change waits for `0x8232CFB0`, which puts the pictures back: the screen has been dark for about
  five frames then and stays so for five. A double K.O. counts for two, as both win a round: after one in round 1 comes the third.
- **The end of a round**: `0x83436004` is 2 while they fight, 3 for one frame as it's decided, 4 to a draw as time is over, 5 when both are down, 6 when one has won (`0x83435DB2`: who).
  It's believed after 8 shown pictures, since online a K.O. can be taken back. Where the loser stands (`+0x64` of the fighter) and what the camera shows (`0x834402A4` + 192)
  is taken in the frame that decides it.
- **The end**: before the game lets go of a tile (`0x823712E8`) or makes new ones, writing stops, under a lock. Before each write the tiles are looked up again, and before the first one
  their dots have to be those of `stage13.ppg`.
- **Not with `texture_dump_enabled`**: the engine would save each new picture of a tile.
- `moving.bin` needs the rows of colours that `stage13.ppg` has, and in `still` also what was put onto the far picture for the near one's two missing tiles (`SaveCorner`), or it goes where something passes.

**Another place from round 2 on** (`AllRoundPlaces()` in `src/menu/old_stages_list.h`; `src/menu/old_stage_moving_here.cpp`): each place is a whole folder like a stage's. The others are read
and put together while the match goes on, by threads of their own. As `0x8232CFB0` runs, in the dark, everything is put in place that loading that folder would have made. If the folder
isn't there, is broken or isn't read yet, the round stays where the last one was, and the log says why. The game's loader has no part in it, and nothing of it is kept for a match online.

- **The file of pictures** stays in the game's memory for the whole match (list of files `0x83389B60`, 12 bytes each, kind `0x12`; 300,116 bytes), and each time that a tile is drawn, `0x822E5FF8`
  reads its boxes and rows of colours from there. So the other place's file goes over it, and into both pictures' lists of where each tile's piece is (`+0x14`; the file is `+0x18`).
- **Colours**: the 64 rows are 300 to 363 of the game's list at `0x833771A0` (128 bytes each). `0x8230A300` puts them there and then on the graphics card: a texture for each row, 256 by 1, of which 64 are
  filled, 32 bits each. Their numbers are in the list that `0x83376E98` points to, and `0x83333460 + 0x4C * number` is what the game made. The game's thread writes the list, the one that draws the textures.
- **Tiles**: all 62 at once, by the thread that draws, as the next picture has been shown. **The far picture's speed** comes from the 16 bytes behind the new file.
- **The first round** of a rematch or of the next match has its own place: the game reads the files anew. If it ever begins a match without that, the first place is put back.
- The same folder three times in the list: the stage was picked by itself, and what belongs to its first round is there in all of them.

**On the STAGE SELECT page** (`src/menu/stage_choice.*`, `stage_plate*`): to the right of the game's own stages and RANDOM come 2nd Impact's, then New Generation's. The page keeps
the stage in the byte `0x8343650A` (20: RANDOM). An old stage is `0x40` + its number there (`OldStage::number`, for good), so the page's state is saved and played again online like the
rest. `sub_822DF760` is left and right, `sub_822DF960` gives the match its stage (13 for all of ours), `sub_823700D8` draws the name, letter by letter from the plates of the game's own.
Online the greeting has 64 bits, the stages that a PC has; only those that both have are there, and only in player matches with extras (`rules::ExtrasOnline`). **RANDOM** draws from
the game's own stages and all of ours on the page as one list, each as likely as any other (below).
Another fight mode forgets the pick; a rematch keeps it. Making them again swaps whole folders, so a match never loads half of one.

**What RANDOM draws** (`DrawStage` in `src/menu/stage_choice.cpp`, the hook of `sub_822DF960` in `stage_plate_hook.cpp`). The game: with RANDOM (20) in the byte, `sub_822DF960` calls `0x8222D380`, which takes a
number % 20 and makes 18 of 17, which is no stage, so 18 comes twice as often (run in the emulator: 375 of 4000, the others about 200). In a match online (`0x82494A18`) the number is the first one of a generator
started from `0x83358A68`, and the draw (0 to `0x7FFFFFFF`) is left there for the next time. The match's host makes that number and sends it (`0x82215E48`, `0x82215F50`), and it's among what the game
saves and winds back. On one PC another generator is used and `0x83358A68` stays. Arcade mode and the like take a fighter's home there, and have no such page. Ours: the game's 19 stages, then the page's others in its
order, are one list, and the stage is number % how many. Online the number is what the game left in `0x83358A68`, and the list is what both PCs said they have as they connected, the same as for picking by hand:
so both get the same stage, one that either lacks can't come, and a frame that's played again gives the same. If the game left no new number there, it's the game's own stage. On one PC the number is our own,
and the stage of the match before doesn't come again. Online that isn't done: nothing that's saved and the same on both PCs knows the last stage, and a guess that differs would put the two on different stages.
In ranked matches and tournaments, and with a friend whose version has none of this, RANDOM is the game's. The byte stays 20, so the page is on RANDOM again the next time; the match (files, song, the red
colours) goes by what was drawn, like one picked by hand. While the stage loads (`0x83435DA0` is 3) the page's name is that of the drawn stage. A PC with an older version would draw another stage, so the
online version has to differ. `tests/host/stage_hook_test.cpp` runs the hooks with a stand-in for the game, on one PC and on two with other stages.

**The red moon** (`3s-red-moon`, number 33; `src/menu/red_moon.*`) stands on the same page, right after the game's own stages. Everybody has it, and nothing is made or read for it. In the arcade's 3rd Strike
stage 15 is Shin Akuma's: Akuma's pictures, things and song with red colours. The game has only the green ones (`Colors/bg140.bin`, 17 rows). So it's the game's stage 14, and `MakeRed` turns the rows red as
`0x8230A300` copies them (kind 2, row 300, `src/colours/colour_hook.cpp`), by a rule of our own: how light a colour is, times one of three shades. Nothing of the arcade's is in it: the lantern stays orange here and is
teal there. Rows 300 to 316 of the game's list are written nowhere else, and the list isn't kept for a match online. Every match copies them anew, so Akuma's own stage is green again. In Music it has Akuma's song until
it gets one of its own.

**Music**: each has its fighter's song from Music Pack 1 (New Generation) or 2 (2nd Impact), or Urien's without the pack (`SongOfStage`, in `old_stages_list.cpp`). Which song is
whose comes from the disc three times over, and all three agree (checked again on 2027-01-01): each program's list of the stages' songs by the fighter's number (`0x8C1566CC`,
`0x8C1C6F58`), its sound test (a list of numbers, `0x8C4D3924` and `0x8C60F1C8`, with a list of names in the same order: "NEW YORK (SEAN)", "EGYPT (URIEN)"), and the sound: all 16 of
pack 2's files and pack 1's Alex were compared with the disc's songs by the notes that sound, and each had one clear match (0.91 to 0.99 against 0.59 at most for the next).
Pack 1's other nine weren't at hand to compare. The packs play them at 0.84 of the speed that we took for the disc's files. New Generation's fair (slot 6, nobody's) has Gill's song,
because the program's list has number 0x13 there. Ours is one song for the whole match, also where the place changes with the round.

**Names**: the disc's own STAGE SELECT names only the town ("NEW YORK(ALEX)", "TOKYO(KEN)", "MEDITERRANEAN SEA", "HIDDEN SHRINE", "MT.FUJI"). The second line of each plate ("GRAFFITI
ALLEY") is ours, from what the picture shows. The first is the country of the disc's town, or the disc's word where it has no town (AMAZON, MEDITERRANEAN SEA); that Gill's hidden
shrine is in Egypt is ours too. The same place in both games has the same name (TRAMWAY STOP, ANTIQUE SHOP, OKTOBERFEST) and the third line says which game. In the Music menu a pack's
song has the disc's name for its place ("Egypt (Urien), 2nd Impact"), not that of the place in 3rd Strike that its file is named after ("Mexico"): `kHomes` in `music_choice.cpp`.
`tests/host/stage_choice_test.cpp` (`NamesAndSongs`) holds all of this against the disc's tables.

## In front of the fighters

A railing, a post or rain that the old games draw over whoever fights. Until 1 Jan 2027 ours were all on the near picture, so the fighters stood on top
of Ryu's railing.

- **How deep something is** is one number in both old games and in this one: a bigger one is further back. The disc's tables have it for every picture
  and thing (`z` in the two `.json` files): far picture 94 (some 104, 114), near one 84 (94, 104), third one 104, things on them 67 to 104, and
  **2 to 23 for what's in front of the fighters**. Nothing of theirs is between 24 and 66.
- **This game**: `0x833889C0` has a number for each depth, 128 of them (`0x823012E8`: (1 + 512 * depth) times a constant; a smaller one is nearer), and
  every picture and object is drawn at its depth's number. A picture's depth is a byte at `0x8338B350` + picture, copied from `0x821022D8` + 4 * stage
  as the stage loads (94, 84 for nearly all; the fourth, the K.O. burst, is 70). An object's is at `+0x58`; both fighters have 48.
  Which pictures are drawn: a bit each in `0x8338B34A` (two bytes). Where each is: `0x834402A0` + 4 * picture. All three are kept for a match online.
- **The game's own stages** (read from its tables, and each run for 12 frames in the emulator without fighters): stage 10 has its second picture at
  depth 20, in front of whoever fights. The others have pictures only behind (84 to 116) and objects in front at depth 10 to 14: stage 1 one, 4 two,
  6 one, 7 one, 8 three, 9 one, 12 one, 14 one, 15 five, 16 two, 17 two, 18 twelve; 0, 2, 3, 5, 11, 13 and 19 none. They're the game's own and nothing
  of ours touches them.
- **Ours**: what's less deep than the fighters (`kFightersDepth`, 48) and on the near picture is drawn twice: on the near picture as always, and once
  more on a third picture that the game draws in front. That one has the near picture's 30 tiles again, right behind them in `stage13.ppg` (92 tiles),
  with the near one's rows of colours and only the dots that are in front; a square where nothing ever is has no box, so the game draws nothing for it.
  Its depth is the deepest of what's on it (2 to 23), in the 13th byte of the 16 behind `pEND`, so that what the game draws between the two isn't hidden
  by more than in the old game.
- **In the game** (`src/menu/old_stages_hook.cpp`). Stage 13 has two pictures. While the game makes the tiles (`sub_822CD028`) it's told of a third
  mask of tiles (`0x82102274`, the near one's `0x3FFFFFFF`) and of three pictures to make (`0x83388E71`), and both are put back right after. While it draws
  (`sub_822D6090`) the third picture's bit is set if the near one's is, its depth is the file's, and its place is the near one's; after the drawing all
  three are as they were, and so is `0x83389F00` (which picture was drawn last). So all that's kept for a match online is the jungle's. A super art's
  background and the K.O. burst hide the near picture by its bit (`0x821028F8` + stage says which pictures), and ours goes with it. The game lets go of
  all three pictures' tiles by itself (`0x822CCF50`).
- **What moves** (`moving.bin`, version 3): a bit for each dot of the near `still` that's in front, and each thing says whether it is. While playing,
  the dot on top of the near picture goes onto the third one too if what it belongs to is in front. So rain falls in front of the fighters, and
  Elena's vulture flies past in front of them after a K.O. as on the disc.
- **A match with two places** has both with the third picture if one needs it (`HasFrontPicture`), since the game makes the tiles once: the hot
  spring has an empty one for the village's railing.
- **Stages made before** have no third picture and look as they did. The Extras page says that there's more now; as the game starts they're made again by
  themselves when the disc is still where it was (`old-stages-disc.txt` in the data folder, written from this version on) or in the Downloads folder.
  Once for each version and disc (`old-stages-tried.txt`): a stage that can't be made from it would else have all of them made at every start.
  The two pictures, the colours and what moves on them come out the same, byte for byte; a stage with nothing in front has the very same files.

What's in front, by the disc's own numbers (depth in brackets). All of it was on the near picture, behind the fighters.

| Stage (folder) | In front of the fighters |
| --- | --- |
| `ng-ryu-village` | the bridge's railing (20); falling petals (22) |
| `ng-hot-spring` | nothing; a third picture only for the village's |
| `ng-new-york-alley` | four heaps of rubbish along the front (22); the cat at the right (20) |
| `ng-new-york-christmas` | the fire hydrant (20) |
| `ng-hong-kong-street`, `2i-hong-kong-street` | the shop's sign at the right (23) |
| `ng-antique-shop`, `2i-antique-shop` | the incense burner (20); the bamboo in its pot (23) |
| `ng-london-night` | the rain (20) |
| `ng-london-dusk` | nothing; only for the night's |
| `ng-laboratory`, `2i-laboratory-train` | the chain at the left and the pipe at the right (2) |
| `ng-beer-fair`, `2i-beer-fair` | the crate (20, round 1 only); the posts with the rope (19) |
| `ng-beer-fair-closed` | the posts with the rope (19) |
| `ng-ninja-village-day`, `-dusk`, `-night` | the grass with its flowers (18); by night also leaves that fall (22) |
| `ng-hanging-bridge`, `2i-bridge-at-night` | the two leaning trunks with their ropes, and the ropes below (20); the vulture once it has flown off (10; on the post it's 67, behind) |
| `ng-waterfall`, `2i-waterfall-at-night` | nothing; only for the bridge's |
| the other twelve | nothing, and no third picture |

Proven with the game's own code in an emulator, run with the real hooks: the game makes 92 tiles; it draws
the third picture at the depth's number (0.17 for 22, the fighters' 0.375, the near picture's 0.66) with the near one's tiles at the near one's
place; it's gone while the near one is hidden; all 420 places kept for a match online are the same as with the files of before, over 130 frames; a
match that begins at the hot spring has the village's railing in round 2. Not seen on a real graphics card.


## What moves while playing

Each stage's folder also has `moving.bin` (format: `src/menu/old_stage_moving_file.h`): the two pictures without what moves, all pictures of what moves, and when each is where.
Since version 2 a thing can also start with each round or at its end, go at its end, and stand where the loser or the camera is then.
San Francisco Pier and Ruins at Sunset have none, as nothing moves there. `stage13.ppg` shows how the stage starts, so without `moving.bin` it's the still stage.

- **The lists** (`src/menu/old_stages_moving_2i.cpp`, `old_stages_moving_ng.cpp`; numbers only): for each thing its pieces or parts of the sheets, from the back to the front, with its steps in
  1/60 s, and what of the still recipe it's instead of. 2nd Impact's are from runs of the disc's own program over three minutes for each stage and round. Nearly all go round exactly;
  the child with the doll at the fair and the two behind the table in São Paulo have a stretch of 30 to 40 s, cut where it's the same as at its start.
- **Pictures that take turns** aren't things on the disc. In 2nd Impact's program, kind 14 of the things has scripts at `0x8C17D8DC` (20 bytes each; each step a time and a number) and writes the
  number to `0x8C71866C` + 4 * channel; `0x8C0F8D94` draws the stage's sheets by it, from lists of ten 32-bit numbers (layer, x, how wide, y, how high, sheet, x and y there, two more). That's
  Ibuki's and Akuma's waterfalls, Akuma's fire, Ibuki's lanterns and Elena's river. Hugo's sails open as each round starts (`0x8C6B0B20` counts 11/60 s each). The disc draws four of
  those 13 pictures from the same place, most likely by mistake: ours are each from their own. The land behind Necro's train is the third picture, 5 dots to the right in each 1/60 s.
- **The maker** cuts each picture down to what isn't covered by something that stands still in front, so it can go on top. Mirrored edges and copied parts go along with what they're from; only things that
  wander aren't seen in copied parts. What would take too many cut pictures (clouds) stays whole, and what stands in front comes once more on top. The land behind the train is `behind`: only seen through holes.
- **Colours**: a square's row suits all that's ever on it, by how long it's there. The nearest colour is the one with the least 3 r² + 5 g² + 2 b².
- **By rounds**: at Hugo's fair the big mug and a crate are only there in round 1, one sleeps on the pier from round 2 on, and a table comes in round 3. Gill's shooting stars are in round 1 only. Elena's second
  place is the missing `B09`; ours is `2i-waterfall-at-night`. Her vulture flies away after 4 s, in each round.
- **As a round is decided** (`when` in `old_stages_moving.h`): below, under "Rounds and K.O. in the disc's programs".
- **Ours, not the disc's**: Oro's parrot flies on to the edges of our wider picture, at its last speed. The flag in São Paulo doesn't move in the disc's program, although it was noted from the video.
- **The parrot's whole turn** in 2nd Impact is 5541 frames: it sits, flies out, comes back, lands (two pictures of its own) and sits for 103 more.
  Until recipe 4 ours was cut at 5400, in the air, and it jumped onto its perch. New Generation's was whole.
- **As a round starts** (recipe 4): New Generation's girl in the antique shop stands for 128 frames and fans herself three times before she reads (272
  frames), and the one who sleeps in Oro's cave stirs and gets up (244 frames). The disc's program makes all things anew with each round, so both are
  `kEachRound`. The lists had only what repeats after frame 300.
- **`counted`** (`MovingThing`, and as rows in New Generation's list): the steps that count for the colours when not all do. The 64 rows are fitted to
  the whole stage at once, and one step more made the maker choose other rows: up to 150,000 dots of a picture a shade off, though nothing was wrong
  with either. So what's added later doesn't count, and `Colors/bg130.bin` of the three stages is the same file as before. Each counted step has to be
  one of the thing's steps at the same place, or the stage isn't made.
- `tests/host/old_stage_look.cpp` puts a made stage together from its files and gives pictures or a film. `check` says whether `stage13.ppg` is the same as `moving.bin` at its start.

## The pieces that stand on a picture (Double Impact disc)

After the squares, at the next multiple of 2048, most `B*.PK` files have a list of pieces that the disc's game draws by itself. Without them a picture has
holes: on the pier the front of the bicycle, the back of the bench, a rail and the ropes. Numbers are little-endian.

- `+0x10` how many 16 by 16 squares, `+0x14` where their dots are. From `+0x22`, 12 bytes for each frame: x, y (signed, from the middle of the picture's
  lower edge on the pier), two bytes, then where its pieces are.
- There: 72, a number, 1, how many pieces; then 8 bytes for each: square, colour row (low 9 bits), x of its middle, y of its middle in 12 bits with the size
  above it (width `8 << (v >> 12 & 3)`, height `8 << (v >> 14)`). Squares go down first, then across. The first piece is on top.
- The dots: a count and offsets, each 4096 bytes when unpacked, written from the end. See `Unpack` in `src/menu/old_stages.cpp`.
- The colours are in the disc's game (`SFNG2/SF3_2ND.BIN`), 64 to a row, the first being "nothing". The pier's start at `0x207D6C` on the disc that was looked
  at; they're found by a square of the picture on others.
- Looked at so far: all of 2nd Impact's stages but Ibuki's (`B07`) and Akuma's (`B0F`), and New Generation's `B00` to `B0B`, have such a list. On those it's
  mostly what moves (people, cars, animals, signs), and the disc's game decides where it stands, so each needs placing by itself.
- The disc's game moves two of the pier's things from where their numbers put them: the lamp with its flag 176 right and 176 up, onto the grey post, and the
  ropes 49 right. Measured from a picture of the whole stage.

### Where things stand on two more stages (2nd Impact, measured from recordings of the arcade game)

Notes from before the stages were made. All three are in the game now, by the tables of the disc's program (next section) and not by these
measurements: the monkey, the fish and the bamboo are placed, and the fish and the monkey move. The street's old man (310), woman in pink (390) and
shop sign (290) are pieces of New Generation that are still in 2nd Impact's file: its program shows none of them, in any round.

Number in the list, then the left and upper edge of the thing on the 1024 by 512 picture.

- São Paulo (`B0D`, colours from `0x20926C`), by the places that the numbers give plus the thing's own: 3 (576, 384), 5 (672, 416), 2 (656, 464), 24 (736, 464).
  These four fill all the holes. The monkey isn't placed yet.
- Hong Kong street (`B03`, colours from `0x1FA46C`; the people, rows 0 to 9, from `0x20CA6C`): 358 (421, 387), 332 (287, 396), 1 (140, 310), 351 (579, 378),
  75 (144, 401), 383 (210, 370), 5 (516, 320), 70 (513, 275), 74 (130, 406), 53 (679, 405), 71 (133, 449), 339 (523, 357), 407 (326, 381), 3 (352, 435),
  379 (730, 369), 4 (311, 347), 6 (641, 376). The old man (310), the woman in pink (390) and the shop sign (290) also belong to it.
- Indoor stage (`B0B`, colours from `0x1FB96C`; the people, from 784 on, from `0x20CDEC`, right after the street's), from the back to the front: 7 (512, 352),
  8 (673, 288), 6 (752, 365), 5 (129, 321), 764 (129, 337), 836 (554, 340), 23 (273, 416), 3 (313, 277), 784 (468, 383), 321 (583, 275), 2 (289, 346),
  1 (737, 272), 0 (489, 272). Less sure: 6, 1 and 0. Still to place: the bamboo's stem, the fish.
- Hidden Shrine (`B07`): no list. Pages 0 and 2 have the waterfall six times, 272 by 256 each: that's its movement. The first one goes at (141, 176).
  Page 4 is the temple in the distance, at (578, 0), and page 6 the sky, 512 wide.

### Where everything stands on all 15 stages of 2nd Impact

[old-stages-places.json](old-stages-places.json): 225 things (people, objects, moving parts with their frames and times), how fast each picture moves, how far
the camera goes, and where the colours are. Read out of the tables in the player's own disc and compared with the arcade game's: 129 lines are the same in
both, and the pier's and São Paulo's come out exactly as measured before. Numbers only. Not there: Elena's stage in rounds 2 and 3 (its file isn't on
the disc). Yun's thing 79 goes behind the near picture. Eight stages were drawn with it and looked at; none but the pier is in the game yet.

### What changes between rounds, and what moves

Seen in the "Fists Will Fly, at This Location" videos of the stages without fighters (YouTube playlists `PL8_5sYhn3Xynnsm_SbYUQSoExFfgTzUtp`, New Generation, and
`PL8_5sYhn3XyniaU4wd46GHSrcpUHaJMPg`, 2nd Impact), 72 pictures of each, start to end. To look at only; nothing is taken from them.

- **Elena, both games.** Round 1 is on a hanging bridge over the valley with Kilimanjaro. At its end a big bird flies past, the bridge gives way, everybody falls out
  of the picture and it goes black. Round 2 is another place: the winner lands among trees, a waterfall and an elephant. New Generation has it by day with two wrestlers on a beam,
  people and a rider on the elephant; 2nd Impact by night with a fire and the elephant asleep. In 2nd Impact those pictures are `B09`, which isn't on the disc;
  ours is made from New Generation's (`2i-waterfall-at-night`, below).
- **Yun and Yang, New Generation.** The game changes between the street with the tram and the antique shop after round 1. Yun starts in the street, Yang in the shop.
- **Ibuki, New Generation.** After the K.O. the man in white, the big man and the child jump away, and others drop down from the trees: only in round 1, and only when she has lost.
- The videos' maker says that these also differ and aren't shown: New Generation's Winter Street (more kinds), Onsen Town in round 2, Ninja Village in rounds 2 and 3.
- 2nd Impact's others (rooftop, pier, London, resort, retreat, tram, shop, train, São Paulo, Egypt, shrine) stay the same for the whole video. They show single rounds, so that
  isn't proof. Hugo's and Oro's aren't in the playlist; by the disc's tables Hugo's differs in each round and Gill's in round 2.
- What moves: London the boys at the post box and the traffic light; the resort its waterfall and bathers; the shop the big man, the girl and the tank;
  the train its windows and the big tube; São Paulo the flag; New Generation's alley the washing, its Christmas street the tree's lights and the flag, its
  village the people, Oro's cave the parrot, the pot's smoke and the sea, Gill's ruins a wide row of flames; Ibuki's the leaves, the flowers and the people. The pier's things stand still.

### New Generation, all of it

[old-stages-places-new-generation.json](old-stages-places-new-generation.json), read from the player's own disc like the 2nd Impact one. Nothing is missing from the disc. The arcade
game's tables of speeds, camera limits and which picture goes with which round are identical, and 286 of the 363 things have the same line there. Drawn, looked at, and compared
with the videos; none is in the game yet.

- `B00` Gill, `B01` Alex, `B02` Sean, `B06` Necro, `B0A` Oro: the same in every round. `B03` Ryu and Ken: village with Fuji and hot spring; Ryu starts in the village, Ken at the spring.
  `B04` Yun, `B0B` Yang: see above. `B05` Dudley: round 1 night with rain, then dusk. `B08` Ibuki: day, dusk, night, each with pictures and colours of its own. `B09` Elena: bridge, then
  waterfall. `B07` a beer fair with a ship, for a place without a fighter. `B10` to `B13` are maps and clouds.
- Some looks are thrown for as a stage starts (0 to 3): Sean's two men, Christmas tree or motorbike; people in the tram street, at Elena's waterfall and at the fair. `choices` in the
  file. 2nd Impact throws too (`0x8C6AF30A`), so its file may miss some.
- A `B*.PK` can hold several sets of pictures, each from a multiple of 2048 on, and "the same as square n" counts from the set's own start. It can also hold several lists of pieces.
  Sean's far buildings have 256 colours and another packing: a byte of flags, then for each bit a new dot or the last one again. `boxes` in the file says how pages go onto the layers.
- The program (`SFNG/SF3_1ST.BIN`, loaded at `0x8C010000`) first copies its data from `0x8C4C58A0` to `0x8C4D7CC0`; before that the table of things looks empty.
- **2nd Impact's missing `B09`** is `2i-waterfall-at-night`, rounds 2 and 3 of `2i-bridge-at-night` (`MakeNightWaterfall` in `src/menu/old_stages.cpp`). It can't be picked and has no number. Nearly all of the
  near picture is the same drawing as New Generation's waterfall, and all 32 rows of its colours are in the disc's 2nd Impact program (`0x20456C`). Which row each square has is in
  `src/menu/old_stages_night.h`, looked up in the arcade game's map of the stage; every picture is from the player's disc. What 2nd Impact drew anew (elephant, ground, far trees, cliffs)
  is New Generation's drawing in 2nd Impact's colours, matched by brightness, so the elephant is awake. The stars are those of the bridge, and the fire is drawn by our program.

### What still doesn't move, and why

Looked for on 31 Dec 2026 in four ways, each for all stages and rounds. (1) Every piece that the disc's programs show in the recorded runs (2nd Impact
10,800 frames, New Generation 7,200 or 16,000) against our lists and recipes: only the parrot's two landing pictures, the girl's seven and the
sleeper's seven were missing; they're in now. One more is left: somebody in Ryu's village (kind 18, pieces 185 to 189) does something for 497 of 7,200
frames that isn't in the stretch that ours repeats. (2) All of the program's memory that changes from frame to frame while it runs a stage (2nd
Impact): only its things, the numbers of the pictures that take turns, the places of the layers, and a random number. No colours, no lines that are
shifted. (3) Runs about four to eight times as long (40,000 and 60,000 frames): nothing new in 2nd Impact; in New Generation only other ways of what
ours has one way of (London's carriage, the bridge's far birds, the parrot, one more cloud). (4) The things' first 300 frames against what they
repeat: the girl and the sleeper, above.

So what's left needs something that the stage's files and the game's reader don't have:

- **Bystanders who flinch when a fighter is hit beside them.** The things ask `0x8C0D7DFC` (2nd Impact; New Generation's are under "Not done"): the
  fighter's state (`+0x26` is 1, `+0x28` from 14 to 23) and how far he is. Run with that set by hand for half a second, both fighters at 150, 300, ...
  900: in the tram street of both games six things, the birds in the cages among them, show 2 to 13 other pieces when it's at 750, and in New
  Generation's alley three small things at the left (kind 70) when it's at 150. 24 stage-rounds of 2nd Impact read those two words; the others didn't
  react to this one state, which doesn't prove that they never do. It would take a new `when` and, in the game, a hit's place and time from memory
  that's kept for a match online.
- **Somebody in Ryu's village** (New Generation, kind 18, pieces 185 to 189): the 497 frames named above, once in the two minutes that were recorded. Ours repeats 2136 frames without
  them. It needs that thing's stretch cut anew, about twice as long, with the old one as `counted`: not done yet, nothing else stands in its way.
- **Other ways and looks that the dice choose**: which of two men, a tree or a motorbike (`choices` in the New Generation file), how long somebody
  waits, which way a carriage goes. Ours is one recorded way. Nothing stands still because of it.
- **Something hidden behind the Christmas tree** (New Generation's Winter Street, piece 79 at 449, 397) is one dot further right for 1/60 s every 10
  to 35 s. It can't be seen.
- **15 pictures of the man at the table in São Paulo** (2nd Impact's `B0D`, 26 to 40) that no run showed, neither with a round decided nor with a hit
  beside him. Not known when the disc shows them, so nothing is done with them. The same file has no second picture of the flag.
- The rest is under "Not done" below: the bridge that gives way, the boards at the waterfall, the child's curve,
  the petals.

### Rounds and K.O. in the disc's programs

Read from both programs and from runs with their switches set by hand. Addresses are New Generation's, then 2nd Impact's.

- **Which place.** The next round's start adds 1 to a number that begins at 0, up to 2 (`0x8C03AE1E`, `0x8C0BE348`), and a table has the place for each stage and number (`0x8C18A804`,
  `0x8C1D591C`). Who won isn't looked at, a draw counts like any round, and all of the place's things are made anew each time. In `AllRoundPlaces()`: Ryu's village, then twice the hot spring;
  Ken the other way round; Yun's street, then twice the shop; Yang the other way round; Dudley's night, then twice dusk; Ibuki's day, dusk, night; Elena's bridge, then twice the
  waterfall. Yun's and Yang's places are the same pictures, colours and things. The beer fair is one picture with other things: closed from round 2 on, and the table with the mugs goes in round 3.
- **2nd Impact** changes the place only for Elena (`B09`, not on the disc), and things for Hugo and Gill.
- **Is the round decided?** One question (`0x8C085B08`, `0x8C0D7E70`) that only four kinds of things ask: the bear in the hot spring (18), who bows and roars from then on; Elena's vulture (53), the
  same in both games; a man in New Generation's Winter Street (61) who is only there in a look that isn't ours; and Ibuki's companions (82), who also ask whether the loser is fighter 7.
  The winner's side is `0x8C54528B`, the loser's `0x8C54528C`. Setting all of it by hand on every stage changed only one thing more: in Ryu's village up to 30 petals fall at once from then on, and not 16.
- **Not done**: the bridge gives way and everybody falls, and at the start of round 2 the boards at the
  waterfall fall into place: that can't be shown with fighters who stand there. The child of Ibuki's companions falls in a slightly different curve for each place on the disc; ours is the one for
  the middle. The man in white isn't mirrored when she looks the other way. The petals stay as many as they are. People who are startled by a hit close by (`0x8C085A1E`, `0x8C085BA0`) go on as if nothing were.
