# Add-ons (DLC)

`Install-DLC.bat` takes the player's own packs from Downloads (or a folder dragged onto it) and unpacks them to `data/0000000000000000/58410B16/00000002`.
Packs are never shared: not in this repository, and not between players.

| `VersionMajor` in `DLCPackInfo.inf` | Pack | Without the title update |
|---|---|---|
| 1 | Unlock Gill (`Key.txt`) | yes, `sub_821F3FA8` knows both keys |
| 2 | Unlock Dip Switches (`Key.txt`) | yes |
| 3 | Colour packs 1 and 2 (`Color_NN.txt`) | yes |
| 4 | Music packs 1 and 2 (`DLC_MP_NN.txt`) | **no**: only the update has code for them. The installer leaves them out |
| 5 | Match packs 1 and 2 (`DLC_RP_NN.txt`) | yes |

## Why it crashed on 2026-12-27, and `src/menu/add_ons_hook.cpp`

Not the packs themselves. The manager is at `0x83358A04`: its list of packs at +0x10 (first) and +0x14 (end), +0x04 is 1 when the list is complete, +0x08 when all are open.
From reading the code; the crash couldn't be repeated here, so **the cause isn't proven until it has run in the real game**.

- `sub_824B8058` looks for packs. The state machine `sub_821F2DC0` calls it again when somebody signs in (pressing Start), and it first deletes all the packs that there are
  (`sub_82489910`), while loading threads still use them. The crash had text of a pack where an address should be. The hook keeps the first list: nobody installs a pack during a game.
- `sub_824B8638` is the thread that opens a pack, one for each, started while the list is still growing, and nothing locks the list. The hook waits until it's complete.

The log says `[add-ons]` with each pack's name, and whether it opened.

## Still to do

- The music, with a switch of our own: the packs' files are `.xma` like the game's. Not tried.
- The title update moves everything: 184 addresses of ours, and it isn't the update that `sf3tsoereborn_tu_config.toml` was made for. Left out for now.
