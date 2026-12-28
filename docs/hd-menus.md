# Sharp menus

The game draws for 1280x720, whatever the window's size, and that is stretched to the screen. Two things make it sharper. Both are in the
Esc menu, and both only change the looks: players with and without them can play each other.

## Drawing size

Esc, Display. The toolkit's `resolution_scale` (1, 2 or 3): the graphics card draws everything at 2 or 3 times the size. The menus are vector art, so
their text and shapes become really sharp. Pictures stay as they are.

## AI pictures

Esc, Extras, "Download and make them", or `python scripts/hd_menus.py` with the game closed. The menu runs the same script, out of sight
(`src/menu/hd_pictures.cpp`) and reads how far it is from `data/hd-pictures.txt`. The finished pictures can't be offered as a download. It takes every picture of the menus and the fight screen (570 different ones) out of the player's own
`assets/zip`, upscales them with [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (BSD 3-Clause; the ncnn build is MIT) on their graphics
card, and writes a mod to `mods/hd-menus`, which the engine loads by itself. It can be stopped and goes on where it was. **The pictures are
Capcom's art: never commit or share them.** `mods/`, `tools/` and `dumps/` are ignored by git.

- **Which model:** `realesrgan-x4plus`. The anime one made the painted faces into cartoons and changed their eyes.
- **Paintings of characters** (`painted()`): upscalers make eyes too white and bright. The colours are moved back to the original's, everywhere a
  little and around the eyes (`EYES`, a place for each character) a lot.
- **Everything else** (`gentle()`): the AI smears rough concrete and draws lines into soft shades. So its picture is only used where the original
  has a strong edge: letters, icons, faces. The rest is the original, enlarged. A picture without any edges isn't made at all.
- **Size:** 3 times, for 4K. Short animations are 2 times. All together about 3.6 GB on disk; the game loads only what it shows, but keeps it.
- **How the engine knows a picture:** `textures/<16 hex digits>.dds`, the XXH3 of the picture as it is in the console's memory: DXT1 or DXT5,
  the bytes of each half swapped (`guest_bytes()`). The menus' pictures (Flash, `0x824BDB88`) are tiled, in areas of 128 by 128 dots; those of the
  character select and the fight (`0x824701A8`, all of `hirez*.wad.zip`) are in plain rows, each filled up to 128 dots. Checked row by row against
  what the game's own loader writes. What a picture didn't fill was left over from something else, so `src/menu/clean_pictures.cpp`
  clears it: **these pictures need our build**. If one still isn't found, start the game with `texture_dump_enabled = true`, show it, and run
  `python scripts/hd_menus.py` again: it reads the digits from the names under `dumps/`.
- **No two pictures have the same size** (`all_different()`). The engine finds a picture it already has by its place in memory and its size, and
  then shows what was on it before (`TextureCache::FindOrCreateTexture`: `textures_.find(key)`, whose `replacement_content_hash_` is the old
  one). The game uses a place again for the next picture, and 150 of them were 96 by 96, so arrows and buttons swapped now and then.
- **Pictures from an older version** are left out as the game starts, so the game's own ones show, and the update starts by itself (`LeaveOutOldPictures`; a line in the
  corner says so). They show after a restart. When the player presses Stop, `stopped.txt` keeps it from starting by itself again.
- **Never clear more than `PictureMemory()`.** The first version took plain rows for tiles, and wiped the start of whatever came next in memory:
  tops of pictures were missing all over. The sizes are checked against the game's own `D3DDevice_CreateTexture` for 8436 shapes.
- **Small portraits** (command list, replays, life bars) are the big ones made small, so they're drawn again from those (`REDRAWN`). Q has no big one.
  Lettered buttons (`KEPT`) stay as they are: the AI made up its own letters.
- **Life bars** with the player's own colours are another picture, so they stay as they were.

# Button icons

Esc, Controls, "Button icons": Xbox or PlayStation. The game's menus have both sets, from the PlayStation 3 version, and pick with
`_global.platform == "xbox"`. Telling them "ps3" would also change menu rows, messages and what presses do. `src/menu/button_icons.cpp` instead
changes the 21 comparisons that only pick a picture, one byte each, in the copy of the menus that `colours::MountMenuRow` makes as the game starts.
Our own menus ask `menu::ButtonName` and `Canvas::Button`.

# The window

Esc, Display (`src/video/window_mode.*`): Window, Borderless or Fullscreen, at once. Alt + Enter switches between the window and the last of the other two.

- The engine's fullscreen is a window without a frame. Borderless is just that; Fullscreen also keeps it in front of all other windows while it's in use
  (`fullscreen_in_front`). There's no real difference in the picture or its delay: with Direct3D 12 Windows shows both the same way.
- The window can have any size: from a list, or by dragging its edges. It's kept in `last_window_width`
  and `last_window_height`. The engine's own `window_width` would also change the console's screen, and with it the picture's shape, so it's only set while the window opens. The
  picture keeps its shape, with black bars where it doesn't fit. The old `resolution` setting is no longer in the menu.
- **Not yet tried on a real PC.**
