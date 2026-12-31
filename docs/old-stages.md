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
as the near one, big end first), four zeros. `FarMark` in `src/menu/old_stage_file.h` makes them. The game never sees them; `src/menu/old_stages_hook.cpp` takes them out of the
loaded file and moves the far picture only while it's drawn (`sub_822D6090`), to 512 + (near - 512) * speed, and up * speed. The game's own table of speeds (`0x82100A18`) is
copied into the state that's kept for a match online, so it isn't touched. All 62 tiles must be there, or the stage moves like the jungle.

**The picked stage's files** go in as the game loads stage 13, by `OldStageOfMatch()` (`src/menu/old_stages_here.*`): nothing for the jungle. `sub_8230DC30` (group 33) asks for all of a stage's
files, for every match; both of ours are read there. `sub_82383420` would start to read one in the background and gets the bytes instead. The place for the pictures is
300,116 bytes (a list of sizes in the game, `0x82E35F70`, not the file's), so a stage can't be bigger, with the 16 bytes. The colours are 8192. No folder is put on top of
the game's files: the list of those, with their sizes, is made once as the program starts.

**On the STAGE SELECT page** (`src/menu/stage_choice.*`, `stage_plate*`): to the right of the game's own stages and RANDOM come 2nd Impact's, then New Generation's. The page keeps
the stage in the byte `0x8343650A` (20: RANDOM). An old stage is `0x40` + its number there (`OldStage::number`, for good), so the page's state is saved and played again online like the
rest. `sub_822DF760` is left and right, `sub_822DF960` gives the match its stage (13 for all of ours), `sub_823700D8` draws the name, letter by letter from the plates of the game's own.
Online the greeting has 64 bits, the stages that a PC has; only those that both have are there, and only in player matches with extras (`rules::ExtrasOnline`). RANDOM has the game's own only.
Another fight mode forgets the pick; a rematch keeps it. Making them again swaps whole folders, so a match never loads half of one.

**Music**: each has its fighter's song from Music Pack 1 (New Generation) or 2 (2nd Impact), or Urien's without the pack (`SongOfStage`). Which song is whose was found by comparing all 25
songs of the packs with those on the disc, whose program lists them by fighter: every one had one clear match. The packs play them at 0.84 of the speed that we took for the disc's files.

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

### Where things stand on two more stages (2nd Impact, measured from recordings of the arcade game; not in the game yet)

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
  people and a rider on the elephant; 2nd Impact by night with a fire and the elephant asleep. In 2nd Impact those pictures are `B09`, which isn't on the disc.
- **Yun and Yang, New Generation.** The game changes between the street with the tram and the antique shop after round 1. Yun starts in the street, Yang in the shop.
- **Ibuki, New Generation.** After the K.O. the man in white, the big man and the child jump away, and others drop down from the trees.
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
- For 2nd Impact's missing `B09`: New Generation's waterfall in 2nd Impact's colours comes out mostly right (trees, cliffs, ground), but the sky is wrong, and the elephant and the
  far trees were drawn anew for 2nd Impact.
