# Sharp menus

The game draws for 1280x720, whatever the window's size, and that is stretched to the screen. Two things make it sharper. Both are in Esc,
Game, and both only change the looks: players with and without them can play each other.

## Drawing size

The toolkit's `resolution_scale` (1, 2 or 3): the graphics card draws everything at 2 or 3 times the size. The menus are vector art, so
their text and shapes become really sharp. Pictures stay as they are.

## AI pictures

`HD-Menus.bat` runs `scripts/hd_menus.py`. It takes the main menu characters out of the player's own `assets/zip/mainmenu.zip`, upscales
them with [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (BSD 3-Clause; the ncnn build is MIT) on their graphics card, and writes a mod to
`mods/hd-menus`, which the engine loads by itself. **The pictures are Capcom's art: never commit or share them.** `mods/`, `tools/` and
`dumps/` are ignored by git.

- **Which model:** `realesrgan-x4plus`. The anime one made the painted faces into cartoons and changed their eyes. Neither is good with the
  rough concrete of the menu backgrounds; those need something gentler.
- **Eyes:** upscalers make them too white and bright. `faithful()` moves the colours back to the original's, everywhere a little and around the
  eyes (`EYES`, a place for each character) a lot. Made small again, the eyes are then about three times as close to the original.
- **How the engine knows a picture:** `textures/<16 hex digits>.dds`, the XXH3 of the picture as it is in the console's memory: DXT5, tiled, the
  bytes of each half swapped (`guest_bytes()`; the same as the toolkit's `GetTiledOffset2D`, checked). Any size will do, as plain RGBA8.
- **Not sure yet:** gill, hugo, sean and twelve have sizes that aren't powers of two. If the game's loader changes them, their digits are
  others. Then start the game once with `texture_dump_enabled = true`, look at them on the main menu, and run `HD-Menus.bat` again: it
  finds the digits in the names under `dumps/`.
