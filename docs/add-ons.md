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

- Content > Music on the main menu (`src/menu/music_choice.*`, `game_sets.*`, `music_draw.*`, `music_length.*`, `music_lists.cpp`, `music_screen.*`). First the places: 3rd Strike's stages,
  the old stages that this PC has, the character select and the main menu. Then the songs for that place: every stage's in each of the five sets, and
  "Other music" (bonus games, endings, staff roll and so on). A: play only this, Y: add to the playlist or take out, X: listen. On the places Y puts the
  normal song back. "Everything" has the five sets for all of 3rd Strike at once, as Extras in the Esc menu. The row in the Flash menu tells the game
  "MusicPacks" (`src/colours/menu_row.cpp`), and we take that.
- The choice is in `data/music-choice.txt` as `place=songs`: `0=1 14=3:13,4:0 ng-hot-spring=2:4`. A place is 0 to 18 or an old stage's id. A song is
  `set`, the place's own one, or `set:place`, or `set:place:which` for only one of the two that a pack has there. Set 6 is the other music, by
  the number in the game's list. Files from before have only `place=set` and work as they are. Who had the older setting `music_pack` starts with that.
- **Two views.** Simple: left and right change the version of a place's song. Advanced (BACK, and it's remembered): next to the places the rows MUSIC and
  ORDER, what will be heard and the next song, Y resets the place, and RT copies its songs and its order to the places that are ticked.
- **ORDER, for each place.** SHUFFLE: every song once, in a mixed order, before any comes again, and never the same twice in a row. IN ORDER. RANDOM: any
  song of the game, whatever is chosen for the place. REPEAT ONE: always the first. In the simple view LT changes it where a place has several songs.
  IN ORDER and SHUFFLE begin anew with each start of the game. RANDOM leaves out the six short songs, which would only go round and round.
- **The song picker** has favourites (LT) and "never play" (RT), which counts only in SHUFFLE and RANDOM, never for a song that's alone, and not when no
  song would be left. BACK sorts by name, place or length. The lengths come from the first 60 bytes of each file (`XmaSeconds`: samples that are played by
  samples a second), read once by a thread of its own when the menu is first opened. A song with a file missing has no length.
- **Playlists** (`music_lists.cpp`): songs with a name of up to 20 letters, for any number of places; up to 30 of them. START on the places opens them: make one,
  add, take out and move songs, then START again to use it in places, name, copy or delete it. While songs are picked for a place there's a tab with them, where a
  new one can begin with what the place has. A place has songs of its own or a playlist, never both, and a change to a playlist counts wherever it's used. Five
  are ready-made (favourites, 3rd Strike Arcade, all three games, bosses, hidden music): they're put together from the songs that are there, and can't be changed.
  All stages with one playlist and one order share its turns, so it goes on from stage to stage; the character select and the main menu have their own.
  In `music-options.txt`: `list.1=RYU_MIX/3:4,5:4` and `use.4=1`, or `use.4=bosses`. Songs of a pack that's away stay in the list.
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
- A song that's one file gets kind 2 in a stage: the game then starts it again at its end. Kind 0 is for what's heard once.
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

## Still to do

- The title update moves everything: 184 addresses of ours, and it isn't the update that `sf3tsoereborn_tu_config.toml` was made for. Left out for now.
