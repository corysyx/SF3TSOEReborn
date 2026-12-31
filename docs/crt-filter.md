# Draw filters and CRT filters

HELP & OPTIONS > SETTINGS, and SETTINGS in a fight's pause menu, have three rows for the picture of a fight, and all can be on at the same time:

- **DRAW FILTER** (was FILTER, with three choices): how the arcade's 384 by 224 dots are drawn. CRISP, SMOOTH, HD SMOOTH, SCALE2X, SCALE3X, EAGLE, HQ, XBR SQUARE, XBR ROUND, BOLD, BLEND,
  SOFT, NONE. NONE is the game's own.
- **CRT FILTER** (was SCAN LINES): an old screen on top of that. OFF, ARCADE, TRINITRON, DOT MASK, HOME TV, CABINET, SCAN LINES, LIGHT, CGA MONITOR, VGA MONITOR, DOTS OF LIGHT, TRINITRON TV,
  OLD TV, HANDHELD, BLACK AND WHITE.
- **CURVED SCREEN** (new, under CRT FILTER): how round the screen's front is. AUTO leaves it to the CRT filter, of which some are round and some flat; OFF is always flat; SLIGHT,
  MEDIUM and STRONG are always round, also with the CRT filter off. `screen_curve` in the Esc menu.

The Esc menu has the same settings (Display tab: `draw_filter`, `crt_filter`), and how strong the CRT filter is. They show at once. Until somebody picks a draw filter, what the game's own
setting says counts (`game`).

Fullscreen with the 4K drawing size looks best. Picking a CRT filter turns "Smooth edges" (FXAA) off, as that smears the fine pattern; that
part needs a restart.

The life bars, gauges, names and numbers stay sharp, with faint lines.

## How it works

- The game ends a fight's picture with one shader, `PS_SF3Scanline`, when scan lines are on. The engine can load another in its place.
  Ours is `shaders/final_picture.hlsl` with `draw.glsl` and `crt.glsl`. All of it is our own work: the names of the draw filters are those of well-known rules, and the code isn't
  anybody else's, so they don't match other programs dot for dot.
- With a draw filter the tube's beam has the filtered picture instead of the arcade's dots, so the outlines are round under the lines too.
- `scripts/build_shaders.py` compiles it into `src/video/final_picture_shader.h` and `final_picture_spirv.h`. At start `src/video/crt_filter.cpp` writes that to
  `data/crt-filter` and tells the engine, once before it makes its shaders and once after.
- Both kinds and the strength go to the shader (`ForShader`) in the fourth number of the game's `mBlendConsts`, which nothing else uses.
- The game draws the bars on a layer of their own (`+0x148` of its drawing state, depth `+0x14C`; the fight is `+0x140` and `+0x144`) and
  joins the two before this step. The hook on `0x82232148` gives our shader that layer in place of the lines, noise and shade the old
  one used, and adds 16 to the number that says which filter.
- `src/video/filter_row.cpp` makes the two rows longer in the player's own copy of the options screen.
- CURVED SCREEN is a row the screen didn't have. Its steps know their rows by number, so ours is one more at the end of the screen's list, where no number changes, and only shown
  under CRT FILTER; going up and down follows what's shown. It tells the game `CurvedScreen` and the value's number as one word, which the game's own steps (`sub_8227ACA0`) don't
  know and so leave alone, and is told `curvedScreen` along with the other values. `scripts/testing/options_screen_check.py` plays the screen without the game.
- The game keeps its FILTER as one byte, 0 to 2 (`+0x2E68F8` of the player's saved data), and looks it up in a table of three. So ours is a setting of its own, and the byte
  only ever gets the nearest of those three (`sub_8227BE48`; and `sub_824D7F30` while
  `sub_8227B8F8` reads the screen, as that saves the data at once).

## Direct3D and Vulkan

Each needs its own file: `shaders/final_picture.hlsl` and `shaders/final_picture.frag`, with the filters themselves shared. Change both, and
make both again (`scripts/build_shaders.py`, once with `--spirv`). They give the same picture, compared dot by dot on software drivers.

With **Direct3D 12 on Intel graphics** the engine draws in another way ("rov"), where the filters don't show; the game's own scan lines do.
Vulkan works there. The Esc menu says so. The log says `Loaded replacement DXBC` or `Loaded replacement SPIR-V 3CA0229867680A80` when ours
is in use.
