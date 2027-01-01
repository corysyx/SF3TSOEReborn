# Add-ons (DLC)

The player adds their own packs in the Esc menu, under Extras (or Content > DLC Content on the main menu): from their Downloads folder, or a
folder they pick. `src/menu/dlc_files.*` finds the packages of this game in it and unpacks them to `data/0000000000000000/58410B16/00000002`,
and the music packs to `data/music/pack-1` and `pack-2`. Newly added ones work after a restart. Packs are never shared: not in this repository, and not
between players.

| `VersionMajor` in `DLCPackInfo.inf` | Pack | Without the title update |
|---|---|---|
| 1 | Unlock Gill (`Key.txt`) | yes, `sub_821F3FA8` knows both keys |
| 2 | Unlock Dip Switches (`Key.txt`) | yes |
| 3 | Colour packs 1 and 2 (`Color_NN.txt`) | yes |
| 4 | Music packs 1 and 2 (`DLC_MP_NN.txt`) | not by itself: only the update has code for them. We make them play, see below |
| 5 | Match packs 1 and 2 (`DLC_RP_NN.txt`) | yes |

## Why it crashed on 2026-12-27, and `src/menu/add_ons_hook.cpp`

Not the packs themselves. The manager is at `0x83358A04`: its list of packs at +0x10 (first) and +0x14 (end), +0x04 is 1 when the list is complete, +0x08 when all are open.
From reading the code; the crash couldn't be repeated here, so **the cause isn't proven until it has run in the real game**.

- `sub_824B8058` looks for packs. The state machine `sub_821F2DC0` calls it again when somebody signs in (pressing Start), and it first deletes all the packs that there are
  (`sub_82489910`), while loading threads still use them. The crash had text of a pack where an address should be. The hook keeps the first list: nobody installs a pack during a game.
- `sub_824B8638` is the thread that opens a pack, one for each, started while the list is still growing, and nothing locks the list. The hook waits until it's complete.

The log says `[add-ons]` with each pack's name, and whether it opened.

## Music packs

The game reads its list of songs from a file, `Sound/MusicTable/Original.bin`: name, kind (1 = in pieces that repeat, 2 = one file), stage,
volume, first and last repeating piece, number. It picks a song by its number and opens `Sound/BGM/<name>_NN.xma`. A pack's `DLC_MP_NN.bin` is
the same kind of list, and its songs are the same kind of files. So the folders of
both packs go on top of the game's files, like a mod (their names never meet), and the game's list is changed **in memory**.

- Content > Music on the main menu (`src/menu/music_choice.*`, `game_sets.*`, `xma_pieces.*`, `music_draw.*`, `music_length.*`, `music_lists.cpp`, `music_screen.*`). First the places: 3rd Strike's stages,
  the old stages that this PC has, the character select, the main menu, and under MENUS two more: TRAINING (instead of the stage's music, in Training;
  nothing chosen is what the stage has) and WIN SCREEN (the page after a match; nothing chosen is its own song). Then the songs for that place: every stage's in each of the five sets, and
  "Other music" (bonus games, endings, staff roll and so on). A: play only this, Y: add to the playlist or take out, X: listen. On the places Y puts the
  normal song back. "Everything" has the five sets for all of 3rd Strike at once, as Extras in the Esc menu. The row in the Flash menu tells the game
  "MusicPacks" (`src/colours/menu_row.cpp`), and we take that.
- The choice is in `data/music-choice.txt` as `place=songs`: `0=1 14=3:13,4:0 ng-hot-spring=2:4`. A place is 0 to 18 or an old stage's id. A song is
  `set`, the place's own one, or `set:place`, or `set:place:which` for only one of the two that a pack has there. Set 6 is the other music, by
  the number in the game's list. Files from before have only `place=set` and work as they are. Who had the older setting `music_pack` starts with that.
- **Two views.** Simple: left and right change the version of a place's song. Advanced (BACK, and it's remembered): next to the places the rows MUSIC and
  ORDER, on stages CHARACTER THEMES HERE (below), what will be heard and the next song, Y resets the place, and RT copies its songs and its order to the places that are ticked.
- **ORDER, for each place.** SHUFFLE: every song once, in a mixed order, before any comes again, and never the same twice in a row. IN ORDER. RANDOM: any
  song of the game, whatever is chosen for the place. REPEAT ONE: always the first. In the simple view LT changes it where a place has several songs.
  IN ORDER and SHUFFLE begin anew with each start of the game. RANDOM leaves out the short songs (six of the game, Character Select 2, and the short ones made from a disc), which would only go round and round.
- **The song picker** has favourites (LT) and "never play" (RT), which counts only in SHUFFLE and RANDOM, never for a song that's alone, and not when no
  song would be left. BACK sorts by name, place or length. The lengths come from the first 60 bytes of each file (`XmaSeconds`: samples that are played by
  samples a second), read once by a thread of its own when the menu is first opened. A song with a file missing has no length. Plain songs (below) have theirs at the same place.
- **Playlists** (`music_lists.cpp`): songs with a name of up to 20 letters, for any number of places; up to 30 of them. START on the places and then A opens them (START opens SETUPS AND OPTIONS, with the cursor on its row MAKE AND CHANGE PLAYLISTS): make one,
  add, take out and move songs, then START again to use it in places, name, copy or delete it. While songs are picked for a place there's a tab with them, where a
  new one can begin with what the place has. A place has songs of its own or a playlist, never both, and a change to a playlist counts wherever it's used. Five
  are ready-made (favourites, 3rd Strike Arcade, all three games, bosses, hidden music): they're put together from the songs that are there, and can't be changed.
  All stages with one playlist and one order share its turns, so it goes on from stage to stage; the character select and the main menu have their own.
  In `music-options.txt`: `list.1=RYU_MIX/3:4,5:4` and `use.4=1`, or `use.4=bosses`. Songs of a pack that's away stay in the list.
- **Character themes in the menu** (advanced view only). The tab CHARACTERS lists the 20 fighters by the game's numbers, Gill too, with a mark on those
  that have a theme. A fighter's theme is songs or a playlist, with an order when it has several (SHUFFLE, IN ORDER, REPEAT ONE: never RANDOM). A opens the
  same song picker as a place has, X listens, LT changes the order, Y takes the theme away (asked first with several songs), RT copies it to other fighters
  or to places; a place's music can be copied to fighters too, and "Use it on stages" of a playlist has them. Every stage, old ones too, has a third row
  CHARACTER THEMES HERE (ON/OFF, `theme-off.<place>=1`); "What you'll hear" is then 1 the themes that are set ("First, when its fighter is in the match"),
  2 the place's songs, 3 its normal song, with PLAYS on 2 or 3. Q's place (arcade mode, against Q) is OFF until it's turned on: `theme-on.13=1`, the only
  place that word is read for (`ThemesOn`). On "Everything" the row CHARACTER THEMES ON STAGES sets all stages at once; ON leaves Q's as it is, and
  "All back to normal" puts the rows back but keeps the fighters' themes. The simple view shows no fighters; where it says what a stage plays it adds a line
  when a theme that can be heard comes first there. Deleting a playlist takes it off the fighters as off the places; a new name, songs taken out and packs
  that are away are as for a place (an empty or unplayable theme is skipped). A file from before reads and is written as it was.
- **Character themes in the file and in a match.** `music-options.txt` can hold `theme.ryu=3:4,5:4` (songs) or
  `theme.ken=list:1` (a playlist), `theme-order.ryu=in-order`, and `theme-off.14=1` for a place that keeps its own music whoever fights there. `PlanOf`
  with the fighters of a match (`ThemesOf`: mine first, else player 1's) gives the first one's theme that can be heard, then the place's songs, then the
  normal song. A theme has turns of its own (`theme ryu`), a playlist those of the stages that have it. `training` and `win-screen` are words for music
  that belongs to no stage, saved as an old stage's id is. Only this PC hears any of it. What the game does there is in the notes of 2026-12-31
  (`sub_8231E928` is the same in all modes; fighters `0x83430FBC`, mode `0x83435412`, the page after a match asks for song 54 in `sub_82387F30`).
- **What a match plays by** (`src/menu/music_match.*`, pure, and the hooks in `music_screen.cpp`). Decided once a match, at round 0 in the hook of
  `sub_8231E928`, and kept until the next match: in training (mode 3) and parry training (4) the songs chosen for `training`, if any; else the first
  theme that can be heard, mine before the other's (the other's first with PLAY: THEIRS), unless the place keeps its own music; else the place's songs or playlist; else its normal song.
  The songs go where the place's are in the game's list, as before, so the game asks as it always did. Mine (`MineOf`): online my own side
  (`colours::OwnPlayer`; nothing when watching), in arcade the human (`0x83430FAF`, with the computer at `0x834350C0`; not when somebody joined,
  `0x83430FD5`), else nobody, and then player 1's theme comes first: two on one PC, replays, training. The fighters are the two bytes at `0x83430FBC`,
  the mode is `0x83435412`. Against Q in arcade the place is Q's (13), as the game's number says. Gill's entrance and the bonus games are untouched.
  Old stages and the red moon: as before, with training's songs and themes in front. Every turn moves once a match (`NextMatch`), also in a rematch
  online and when the frame that begins it is played again (`OncePerMatch`). A change in the menu counts from the next match, without a restart.
- **Training starts over, and the song goes on.** The music's step lets a song go on when the number asked for is the one it began last
  (`0x83441080`) and that one goes round (`0x83440870`); run in an emulator (`step.py`). Then our hook changes nothing and no turn moves, so
  nothing comes in at the middle of a song. A new song comes when training is entered again from the character select, as the select page's song
  was heard in between.
- **The page after a match** asks for song 54 (`55_Win`) in the first step of its scene (`sub_82387F30`; two scenes, `sub_82387E60` and
  `sub_823885C8`, from the game's states 3 and 4: arcade, two on one PC, online, replays). The song chosen for `win-screen` is written over that
  song's name, kind, volume and pieces (`WithWinSong`), with the other songs, so it's there long before the page. One that's heard once by nature
  (55_Win itself, CONTINUE, GAME OVER) is heard once; any other goes round. Its turns are its own (`win-screen`), also with a playlist. "WINNER"
  chosen for a stage is still the real one: a stage's songs are written by name. The page stays 267 frames, or with a button 106 at least, and the
  loading (emulator, `winpage.py`). Who ends a long song: arcade fades the music nine frames before the page ends (`0x8238856C`), and after a match
  of two on one PC the next state does (`0x82319018`). After a match online and after a replay the game asks for nothing, so there we stop a chosen
  song when the scene says it's over, if it's still the page's song and nothing else was asked for: straight at the sound player
  (`sub_82487678`), from `OnMusicFrame`, which isn't in the frames that online play takes back. Nothing that online play saves is written, and
  nothing is sent. Not yet heard in the real game.
- **Setups, for the player.** START on the music menu opens SETUPS AND OPTIONS, in both views. On the left are the music setups: a setup is what plays
  where (each place's songs, orders and playlists, the fighters' themes, where themes count, training, the win screen, and MINE or THEIRS). One is always
  IN USE, and every change in the music menu belongs to that one at once; who never makes another has one, MY MUSIC, and nothing is different from before.
  The playlists themselves, the favourites, "never play", the sorting and Simple/Advanced belong to no setup: all share them. A on another setup: USE THIS
  SETUP (the one in use stays as it is; the other one's music counts from the next song that starts, the menus' song at once). "+ SAVE AS A NEW SETUP"
  asks for a name, typed as a playlist's, and keeps the music of now under it; that one is then in use. Y on a setup: CHANGE THE NAME, MAKE A COPY, DELETE.
  Delete asks; the last one can't be deleted; for the one in use the question says which one is used then. 20 setups are the most. On the right:
  MAKE AND CHANGE PLAYLISTS (what START used to open, so START and A is what START was); PLAY: MINE or THEIRS, for when both fighters have a theme (MINE: my
  fighter's, THEIRS: the opponent's; with two players on one PC MINE is player 1's and THEIRS player 2's; when only one of the two has a theme, that one plays
  either way); RESET ALL MUSIC, which asks first and puts only the setup in use back to the game's own music: playlists, favourites and the other setups
  stay. A playlist that other setups use: the question before deleting it names them, and there the places and themes that had it go back to normal; a
  playlist's new name goes along by itself. Setups can't be sent to a friend yet. When something can't be saved (disk full) the press is taken back and the page says so.
- **Setups, how they're kept** (`src/menu/music_setups.*`, the structs in `music_choice.h`; tests `tests/host/music_setups_test.cpp`, and the random presses in
  `music_choice_test.cpp`). `data/music-choice.txt` and `data/music-options.txt` stay the truth of what plays now, so an older version goes on reading and
  writing them; the new words there are `both=theirs` and, last, `setup=NAME/` (which setup this music is; older versions pass over both and drop them when
  they save). `data/music-setups.txt` has all setups: `music-setups 1`, `current NAME`, then for each `setup NAME`, `choice` + the text of a choice, `options`
  + the text of a setup's part of the options (`SetupPart`: orders, `use.`, themes, `theme-off/on`, `both`, and the playlists that it uses as they were then,
  name and songs), lines with a first word that we don't know (kept and written back as they are), `end`; and as the very last line `setups N`, how many
  there are. A setup without its `end` was cut off and is left out, never taken by halves; a file without the last line, or with another number in it, isn't
  whole either, also when it ends neatly between two setups: then the backup counts if that one is whole, else what can be read, with one log line, and a
  file that isn't whole never takes the backup's place. The file is written whole or not at all, read back before it takes the old one's place, with the one
  from before as `.bak`. The setup in use is in it as it was when the file was last written; on reading, what the two files say always counts for it
  (`ReadMusic`, `KeepNow`). Who has only MY MUSIC and never changes songs and options in one press never gets the file.
  - **Never another playlist under an old number.** A new playlist gets the number above every number that a playlist has or that a place, a theme or any
    setup names (`NewListId`), so none comes again here. An older version still gives the first free one, and so a number can come again; therefore a setup
    notes the playlists that it uses, and its use only counts while the playlist with that number still has the noted name or the noted songs (a new name or
    new songs alone are the same list; both at once is another one). Else that place or theme is back to normal there.
  - **A change that is begun** (`SetupChange`, `WritesFor`, `StoreMusic`). When another setup comes into use, or when one press changes both the songs and the
    options (RESET ALL MUSIC, a playlist put in a place), the setups' file is written first with `next NAME`, `was-choice`, `was-options` and `new-options`
    (what played before, and the options of after; the setup NAME has the songs of after), then the choice, then the options, then the setups' file without
    those lines. A crash after any of them leaves either all as before or, after the next start, all as after: `ReadMusic` finishes the change when each of
    the two files still is as before or as after. If not, the change had been made, the last write had failed and the player went on: what plays stays, and
    is the setup NAME's. If the first write can't be made and another setup would come into use, or only the setups change, nothing is changed and the menu takes the
    press back (`TakeBack`); a change to the setup that stays in use goes on without it, as before this stage. A setups' file that couldn't follow is
    written with the next change.
  - **What plays is never given to a setup that it isn't known to belong to.** When the setups come from the backup, or from a file that isn't whole, and
    `setup=NAME/` in the options names another one than they say is in use, what plays is NAME's: that setup if it's there, else a new one of that name;
    the others stay as they are. A whole setups' file knows better than the word (the options may be from their own backup).
  - Not as it should be, one log line each, and what plays always stays: cut off (see above); nothing of ours in it (one setup with what plays; the file
    is kept as `music-setups.txt.unread`); a number after `music-setups` higher than ours, or more than 4 MB (never written, the page shows only the one
    in use); the options can't be read while setups use playlists (the same: the playlists aren't known, which isn't none); the choice or the options
    gone or unreadable (the setup in use plays as it was last kept).
  - Known limits: one press that changes one file is one write, and needs nothing. A file of what plays that is cut off can still read as less than it was
    (as before this stage; the setups beside it stay). An older version that deletes a playlist and makes a new one with the same name, or the same songs, is
    taken for the same list.
  - Tests: `music_setups_test` (the text, the files, every press with the files under it and a crash after each write), `setups_break_test` (a player's
    files from before, an older version started in between, power cuts, damaged files, a full disk).
  - `WithPlaylists`, `TakeInSetup`, `SharedText`, `ReadShared`: a friend's file with one setup and its playlists fitted among the player's own. Tested, and
    used by nothing yet.
  - MINE/THEIRS in a match: `MatchMusic::fighters` stays mine first, and `MatchPlan` turns the two round when `MusicOptions::theirs` is set, each time a song
    is picked; so it counts from the next song, like any change. Only this PC; nothing of it is sent, and the fight doesn't know.
- Orders, favourites, "never play", the view and the sorting are in `data/music-options.txt`, not in `music-choice.txt`: older versions would take such
  words for stages, and lose them with the next change. So an older version still reads and writes the choice as before, and knows no orders: it shuffles.
- A place's next song is picked one match ahead (`Turns`), so that the menu can say it, with random numbers of our own. `sub_8231E928` (stage, round) asks
  for a round's song, and at round 0 we move on before the song begins. What it asked for is at `0x8350EBD0`; the number there says which place it is.
  It moves on once for each match: a match begins in `sub_82334538`, and the same beginning played again online doesn't count (`OncePerMatch`).
- **Online play takes frames back** (`src/menu/music_rewind.*`, `music_rewind_hook.*`). The music's step `sub_822AA4B0` is in each frame, so a song began
  anew when its first frame was played again (`sub_821FBE58`). Now its calls to the sound player are only noted down in such frames, and after the last
  one the difference is done once: a song that's asked for again goes on, another one begins, one that isn't asked for any more ends. A song that had been
  stopped too early can only begin from its start. The step's own numbers are saved with the fight and differ between two PCs with other songs, before
  this as well; only the music's own code reads them. Checked in an emulator, not yet heard in the real game.
- A song that's one file gets kind 2 in a stage: the game then starts it again at its end, always at its very start ("One file with a loop
  inside", below). Kind 0 is for what's heard once.
- **Q has songs (39 to 41, and in the other sets), but no stage.** The game asks for them only in arcade mode when the opponent is Q, whatever stage
  that is. Its table of the stages' songs is at `0x820FC274`; the stage select page skips Q's number, and there's no stage17.ppg.
- An old stage's own song is its fighter's in the music pack of that game. It has one choice for all rounds, also when its place changes between them.
- `sub_821E2EC0` reads the list into a map at `*0x8334AF30`; `sub_821E3B20` finds a song in it by number: name (0x34 bytes), kind +0x34, place +0x38,
  volume +0x3C, first +0x40, last +0x44, number +0x48. Our hook writes the chosen songs over name, kind, volume and pieces, in both of the
  game's sets (the arcade one, and the one made for the Online Edition). When a name in memory isn't the one in the file, nothing is written.
- A song in pieces goes on to the new one with its next piece. In the menus it starts at once: `0x82EF8AC0` says what plays, and `sub_821E0258` starts
  another in its place. Listening borrows song 63, which nothing uses.

Pack 1 has songs for 9 stages and pack 2 for 12, and both for the main menu and the character select. A pack with a file missing can't be
chosen, and the log says so. Checked with the game's own loader in an emulator: all 116 songs are where we expect them, and a changed one gives the
right file names. **The menu of 31 December 2026 (any song in any place, playlists with names, orders, the two views, the song picker, copying) hasn't been tried in the real game yet.** What's played is only for this PC; it's no part of the match.

## One file with a loop inside: the arcade's character select

"Character Select, Arcade" (`o53_P_Sel.xma`, 28.4 s) began again at its very start each time, in every place where it was picked, the character
select too. Now its start and the part that goes round are two pieces, `data/music/arcade/Sound/BGM/a53_P_Sel_00.xma` and `_01.xma`, made on the
player's PC from the player's own file when the game starts (`WithLoop` in `src/menu/game_sets.cpp`, `src/menu/xma_pieces.*`), and its entry is
"in pieces, piece 1 repeats". Heard: 0 to 28.063 s, then from 8.832 s again. **Not yet heard in the real game.**

- **Why it was so.** How a song repeats is only in the game's list: kind 1 goes from its last piece to its "first repeating" one, and kind 2 (one
  file) asks for the same file again, so it has no other place to go back to than its start. What the file's own head says of a loop (all of the
  game's say "from sample 384, for the whole length") only tells the game which samples of the file to play (`sub_824B77D8`). Run in an emulator, the game's
  own code from the select page's request (`sub_823190A0`: song 0x35 in arcade mode, 0x42 else, through `sub_822AA4B0`, `sub_821E0258`,
  `sub_821E0350`, the sound player and XAudio2, with made-up plain sound): a song of kind 2 there does repeat, whole, again and again; two pieces with
  first = last = 1 give the start once and then piece 1 for ever, as one unbroken tone. The same code plays it on a stage, in the menus and for
  LISTEN.
- **The loop, measured** on the decoded file (47998 samples a second): the music is one phrase of 9.615 s, nearly three times; the first 4.2 s of the
  first time are another beginning. From 7.5 s on, what comes 922996 samples (two phrases) later is the same (r = 0.99 and more; the player of the
  arcade board is a sample or two early or late from phrase to phrase, so it's never the same to the sample). One phrase later fits as well, but a
  piece's length goes in steps of 128 samples: two phrases are 12 samples (0.25 ms) off a step, one phrase 58. So the loop is 923008 samples from
  sample 423936. Of the 160 frames where it could begin after 7.5 s this one has about the least at the crossing: the value jumps by 0.003 of full
  scale where the song's own steps from sample to sample are 0.013, the slope changes no more than it does anywhere there, and there's no more
  high sound in any short window over the crossing than the song has there itself. The last 0.33 s of the file are never heard.
- **The pieces are copies of whole frames**, nothing is decoded or encoded. An XMA2 file is packets of 2048 bytes (head: frames that begin in it,
  where the first begins), with frames of 512 samples one behind the other, each with its length in its first 15 bits and in its last bit whether
  another frame begins in the same packet. `XmaPart` lays the frames it needs in packets of their own, whole frames only and the rest all ones, as
  the last packet of a block is in the game's files; the head is the file's, with the new numbers of frames, samples played (from 384, as every
  piece of the game) and blocks. A part begins one frame before its first sample that's heard, and ends exactly one frame behind the one with
  its last: the game's XAudio2 sends the decoder from that frame to the file's last one (seen in the emulator, as for the game's own pieces), and
  the SDK's decoder (`xma_context.cpp`) finishes a frame's samples with the first 192 of the frame it decodes next. Only the file that was
  measured is cut (its size and a mark of its bytes); with any other, or when the pieces can't be written, the song is one file as before, and
  the log says so. The pieces are looked at again at each start and made anew when they aren't as they should be.
- **Checked here.** The two pieces decoded by ffmpeg, start and three rounds joined: the same to the sample as the whole file decoded and cut at
  those places (66.5 s). Walked the way the SDK's decoder walks a buffer (its code, step for step in Python): every frame, bit for bit, in order.
  The game's XAudio2 in the emulator takes both files and finds in them the very frames where the played part ends. **Not run:** the SDK's decoder
  itself (its ffmpeg isn't here), and the real game. `tests/host/xma_pieces_test.cpp` has the cutting with made-up frames: which frames a part
  has, each packet as a decoder reads it, the head, damaged and cut-short files, and the pieces in the folders.
- **The other songs that are one file**, of those that are among the files here: the arranged character select (`53_P_Sel`, 81.6 s) is 17 bars of
  4.8 s to within a millisecond and has nothing twice: the whole file is its loop. `65_menu` (163.5 s) fades out and `3rd_strike` (183 s) and pack 1's
  main menu (18.5 s) begin and end with silence: songs with an end, which the game itself repeats whole. Nothing to change. The old songs have their
  loops from the disc's own list. Not measured, their files weren't here: the game's other music (bonus games, endings, staff roll, name entry,
  the short tunes), pack 1's character select and pack 2's character select and main menu (each one file, kind 2 in the pack's own list). A
  loop found in one of them needs only a line like `kSelectLoop`.

## Plain songs: sound that isn't XMA under an `.xma` name

The game plays a song's file whatever kind of sound is in it, so a song that a player's PC makes from his own disc needs no XMA encoder and no
change to the game. `src/menu/plain_song.*` writes such files from samples (any rate in, 44100 stereo out, a loop from and to given samples) and
`XmaSeconds` reads their length. The old games' songs below are made with it. Found by reading the game and by running its own code in an emulator,
**not yet heard in the real game**.

- The loader `sub_824B77D8` copies 0x34 bytes of the `fmt ` chunk without looking at the kind and hands them to XAudio2's `CreateSourceVoice`
  (`sub_824B7980`). The game's XAudio2 (`sub_829D4E00`) has its own voice for plain sound (`sub_829DC0F8`); only the XMA one makes XMA contexts.
- The file: `RIFF`, size, `WAVE`, `fmt ` with 0x34 bytes (kind 1, 2 channels, 44100, 176400, 4, 16, then zeros; at +0x24 we put the number of
  samples for the menu), `data`, and the samples **with the high byte first**. A `fmt ` of 16 bytes as in a normal WAV makes the game read outside
  the file's memory, and the other byte order is noise.
- A file is read whole and its sound copied whole once more (`XPhysicalAlloc`), and two pieces are in memory at a time. So a song is cut into pieces
  of about 10 s (1.7 MB; the game's own biggest has 3.7 MB). There are only 27 names, `_00` to `_1A`.
- A loop is made with the list, not in the file: kind 1 with the first and the last repeating piece. Pieces follow each other without a gap or click.
  The end of a piece is noticed by XAudio2's OnBufferEnd (`sub_824B7598`), nothing reads a length. Pause, volume and fading go through the voice
  and work the same.
- The next piece is only asked for when one begins (`sub_821E0350`), so no piece is shorter than a second: a short loop is written out several times.

## Old songs: what the music packs don't have of New Generation and 2nd Impact

The Dreamcast disc Double Impact has 32 songs of New Generation and 36 of 2nd Impact. The two music packs have the stages' songs, the openings (as
"main menu") and the character selects; 20 of each game are left: jingles, the endings, the staff rolls, 2nd Impact's Shin Akuma and bonus game.
`src/menu/old_music.*` makes those 40 on the player's PC from their own disc, as the old stages are made. Nothing from the disc is in this repository or
goes to another player. **Made and checked here with a real disc's files; not yet heard in the real game.**

- **For the player.** Esc menu, Extras: "Old stages > Make them" makes the stages and then the songs; "Old songs > Make only the songs" for who has the
  stages. The same folder with the disc's Track 3. It runs on a thread of its own with a progress bar and a Stop button, takes about 10 seconds and 210 MB,
  and says so when the disk has less than 260 MB free. All or none: the songs are made in `data/music/old.new` and put in place of `data/music/old` at the end,
  so stopping, a disc that can't be read or a full disk leave what was there. "Delete the songs" only marks them (`delete-me`): the running game may still ask for one; they go at its next start. The Music menu has them after a restart.
- **On the disc** a song is `SFNG/M1NN.ADP` or `SFNG2/M2NN.ADP` (NN in hex): no header, one byte a stereo sample, the left channel in the high half,
  Yamaha's 4-bit ADPCM. Both games play them at **37296** samples a second (the disc's programs set it at `0x8C10CA94` in 2nd Impact's; at that speed the packs'
  songs fit the disc's in pitch and time).
- **Where a song repeats from** is in the disc's programs (`SFNG/SF3_1ST.BIN`, `SFNG2/SF3_2ND.BIN`, loaded at 0x8C010000): a list with 36 bytes a song: +4 the
  repeat's start in bytes, +8 the last byte, +12 0xFF when it repeats, +16 the name's address ("m114.adp"), +20 the decoder's step and value of both channels at
  the start of the repeat. `LoopOnDisc` looks the song up by its name and takes nothing when the size isn't the file's. Decoding a file up to that start gives
  exactly the stored step and value, which is how the format, the sides and the unit were proven.
- **What the game gets** (`data/music/old/Sound/BGM`, plain songs as above, and `songs.bin`, the same kind of list as a pack's): a song that repeats is in
  pieces of about 10 seconds, the start of the repeat on a cut (`OLD_2I_1B_00.xma` ...; kind 1). One that's heard once is one file of kind 0 when it's up to
  20 seconds (3.5 MB, the size of the game's own biggest). The two longer ones (Ending 1 of each game, 48 and 43 s) are pieces that repeat as a whole:
  the game reads a file whole and holds two of them, and a file of 8 MB was never tried; in a menu's or a stage's place such a song would begin again at its
  end anyway. They're made twice as loud, the few loudest samples bent and not cut off (the disc's are -21 dB on
  average, the packs' -15), and have volume 90, as the packs' (80 to 100).
- **In the Music menu** they are ordinary songs: in the list of all songs and under their game's tab, with its name and colour ("Staff Roll, New Generation"),
  for any place and any playlist. In the files they are set 6 (the other music) with the numbers below, so that nothing which goes by a whole set changes:
  "Everything > New Generation", a place's own song, the ready-made playlists (also "hidden music") are as before. RANDOM draws the 13 that are 25 seconds
  or longer and none of the short ones. A song in a playlist whose file isn't there is left out, as one of a pack that's away, and is called "Needs the old songs".
- **The names** are the disc's own. Its sound test has a list of song numbers (`0x8C4D3924` in New Generation's program, `0x8C60F1C8` in 2nd
  Impact's) and beside it a list of names in the same order: OPENING TITLE, PLAYER SELECT, VERSUS, JUDGEMENT, A NEW CHALLENGER, A WINNER, A WINNER (10
  WINS), CONTINUE, the stages ("NEW YORK (ALEX)", "EGYPT (URIEN)", ...), SHIN AKUMA, BONUS GAME, ENDING 1 to 8, STAFF ROLL, GAME OVER, NAME ENTRY, RANKING,
  CAPCOM LOGO. Until 2027-01-01 nine of them were only numbers ("Short Tune 6") or guesses ("Winner 1"). New Generation's number 32 (`M120`) is in
  neither list, so it's still "Short Tune 32". Nobody has listened yet. `M202` and `M203` are in the program's list but not on the disc.
- **Character Select 2** (`66_p_se2`, number 69): the arranged set's second song for the character select, 20 seconds that repeat. The game has its files and
  never asks for it; it's now in "Other music", and like the other short ones RANDOM leaves it out.

| In the menu | On the disc | Game | Number in set 6 | Length | Repeats | In RANDOM | Why that name |
|---|---|---|---|---|---|---|---|
| Versus | `SFNG/M103.ADP` | New Generation | 103 | 0:05 | heard once | no | the disc's sound test |
| Judgement | `SFNG/M107.ADP` | New Generation | 107 | 0:08 | heard once | no | the disc's sound test |
| A New Challenger | `SFNG/M106.ADP` | New Generation | 106 | 0:03 | heard once | no | the disc's sound test |
| A Winner | `SFNG/M104.ADP` | New Generation | 104 | 0:06 | heard once | no | the disc's sound test |
| A Winner (10 Wins) | `SFNG/M105.ADP` | New Generation | 105 | 0:06 | heard once | no | the disc's sound test |
| Continue | `SFNG/M109.ADP` | New Generation | 109 | 0:24 | from 9.6 s | no | asked for right after a countdown of ten |
| Ending 1 | `SFNG/M114.ADP` | New Generation | 120 | 0:48 | heard once | yes | the endings' part of the program; heard once |
| Ending 2 | `SFNG/M115.ADP` | New Generation | 121 | 0:27 | from 2.1 s | yes | the endings' part |
| Ending 3 | `SFNG/M116.ADP` | New Generation | 122 | 0:19 | from 1.6 s | no | the endings' part |
| Ending 4 | `SFNG/M117.ADP` | New Generation | 123 | 2:23 | from 2.2 s | yes | the endings' part |
| Ending 5 | `SFNG/M118.ADP` | New Generation | 124 | 0:22 | from 2.4 s | no | the endings' part |
| Ending 6 | `SFNG/M119.ADP` | New Generation | 125 | 0:58 | from 2.7 s | yes | the endings' part |
| Ending 7 | `SFNG/M11A.ADP` | New Generation | 126 | 0:18 | from 2.7 s | no | the endings' part |
| Ending 8 | `SFNG/M11F.ADP` | New Generation | 131 | 0:28 | from 2.6 s | yes | the endings' part |
| Staff Roll | `SFNG/M11B.ADP` | New Generation | 127 | 2:02 | from 105.7 s | yes | asked for after every ending |
| Game Over | `SFNG/M10A.ADP` | New Generation | 110 | 0:05 | heard once | no | the disc's sound test |
| Name Entry | `SFNG/M11C.ADP` | New Generation | 128 | 0:05 | from 1.6 s | no | the disc's sound test |
| Ranking | `SFNG/M108.ADP` | New Generation | 108 | 0:04 | heard once | no | the disc's sound test |
| Capcom Logo | `SFNG/M11E.ADP` | New Generation | 130 | 0:05 | heard once | no | the disc's sound test |
| Short Tune 32 | `SFNG/M120.ADP` | New Generation | 132 | 0:18 | heard once | no | not in the disc's sound test |
| Judgement | `SFNG2/M207.ADP` | 2nd Impact | 147 | 0:08 | heard once | no | the disc's sound test |
| A New Challenger | `SFNG2/M206.ADP` | 2nd Impact | 146 | 0:04 | heard once | no | the disc's sound test |
| A Winner | `SFNG2/M204.ADP` | 2nd Impact | 144 | 0:06 | heard once | no | the disc's sound test |
| A Winner (10 Wins) | `SFNG2/M205.ADP` | 2nd Impact | 145 | 0:07 | heard once | no | the disc's sound test |
| Continue | `SFNG2/M209.ADP` | 2nd Impact | 149 | 0:09 | from 2.2 s | no | asked for right after a countdown of ten |
| Shin Akuma | `SFNG2/M225.ADP` | 2nd Impact | 177 | 1:27 | from 9.0 s | yes | number 15 in the list of the stages' songs, after Akuma's |
| Bonus Game | `SFNG2/M229.ADP` | 2nd Impact | 181 | 0:18 | from 3.6 s | no | number 16, the last, in that list |
| Ending 1 | `SFNG2/M214.ADP` | 2nd Impact | 160 | 0:43 | heard once | yes | the endings' part of the program; heard once |
| Ending 2 | `SFNG2/M215.ADP` | 2nd Impact | 161 | 0:28 | from 2.9 s | yes | the endings' part |
| Ending 3 | `SFNG2/M216.ADP` | 2nd Impact | 162 | 0:20 | from 2.7 s | no | the endings' part |
| Ending 4 | `SFNG2/M217.ADP` | 2nd Impact | 163 | 2:23 | from 4.0 s | yes | the endings' part |
| Ending 5 | `SFNG2/M218.ADP` | 2nd Impact | 164 | 0:20 | from 1.2 s | no | the endings' part |
| Ending 6 | `SFNG2/M219.ADP` | 2nd Impact | 165 | 0:57 | from 2.0 s | yes | the endings' part |
| Ending 7 | `SFNG2/M21A.ADP` | 2nd Impact | 166 | 0:17 | from 1.5 s | no | the endings' part |
| Ending 8 | `SFNG2/M21F.ADP` | 2nd Impact | 171 | 0:27 | from 1.8 s | yes | the endings' part |
| Staff Roll | `SFNG2/M21B.ADP` | 2nd Impact | 167 | 2:03 | from 8.2 s | yes | asked for after every ending |
| Game Over | `SFNG2/M20A.ADP` | 2nd Impact | 150 | 0:04 | heard once | no | the disc's sound test |
| Name Entry | `SFNG2/M21C.ADP` | 2nd Impact | 168 | 0:09 | from 2.0 s | no | the disc's sound test |
| Ranking | `SFNG2/M208.ADP` | 2nd Impact | 148 | 0:04 | heard once | no | the disc's sound test |
| Capcom Logo | `SFNG2/M21E.ADP` | 2nd Impact | 170 | 0:05 | heard once | no | the disc's sound test |

## Still to do

- The title update moves everything: 184 addresses of ours, and it isn't the update that `sf3tsoereborn_tu_config.toml` was made for. Left out for now.
