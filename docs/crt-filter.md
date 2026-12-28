# CRT filters and Smooth

HELP & OPTIONS > SETTINGS has **CRT FILTER** where the game had SCAN LINES: OFF, ARCADE, TRINITRON, DOT MASK, HOME TV, CABINET, SCAN LINES.
The Esc menu has the same setting (Game tab), and how strong it is. It shows in fights, at once.

**FILTER: SMOOTH** is new too: outlines are drawn round and straight in the screen's own resolution. It's used when CRT FILTER is OFF.

Fullscreen with the 4K drawing size looks best. Picking a filter turns "Smooth edges" (FXAA) off, as that smears the fine pattern; that
part needs a restart.

## How it works

- The game ends a fight's picture with one shader, `PS_SF3Scanline`, when scan lines are on. The engine can load another in its place.
  Ours is `shaders/final_picture.hlsl` with `crt.glsl` and `smooth.glsl`. All of it is our own work.
- `scripts/build_shaders.py` compiles it into `src/video/final_picture_shader.h`. At start `src/video/crt_filter.cpp` writes that to
  `data/crt-filter` and tells the engine, once before it makes its shaders and once after.
- The kind and strength go to the shader in the fourth number of the game's `mBlendConsts`, which nothing else uses.
- `src/video/filter_row.cpp` makes the row longer in the player's own copy of the options screen.

## Where it doesn't work

It needs Direct3D 12, which is what Windows uses unless "vulkan" was picked. On Intel graphics the engine draws in another way, so the
filters show the game's own scan lines instead. The log says `Loaded replacement DXBC 3CA0229867680A80` when ours is in use.
