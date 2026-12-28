# Add-ons (DLC)

The player adds their own packs in the Esc menu, under Extras (or Content > DLC Content on the main menu): from their Downloads folder, or a
folder they pick. `src/menu/dlc_files.*` finds the packages of this game in it and unpacks them to `data/0000000000000000/58410B16/00000002`,
and the music packs to `data/music/pack-1` and `pack-2`. They work after a restart. Packs are never shared: not in this repository, and not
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
the same kind of list, and its songs are the same kind of files. So `ChosenMusic` (`src/menu/dlc_install.cpp`) writes a copy of the player's own
list with the pack's songs in the places of the same stages, and puts the pack's folder on top of the game's files, like a mod. No game code is
changed. Both of the game's sets (the arcade one, and the one made for the Online Edition) get the pack's songs.

The setting is `music_pack`: `original`, `1` or `2`. Pack 1 has songs for 9 stages and pack 2 for 12, and both for the main menu and the
character select. The other stages keep their own. If a file of the pack is missing, the game's own music plays, and the log says so.
**Not yet heard in the real game.**

## Still to do

- The title update moves everything: 184 addresses of ours, and it isn't the update that `sf3tsoereborn_tu_config.toml` was made for. Left out for now.
