# CRT filters and Smooth

HELP & OPTIONS > SETTINGS has **CRT FILTER** where the game had SCAN LINES: OFF, ARCADE, TRINITRON, DOT MASK, HOME TV, CABINET, SCAN LINES.
The Esc menu has the same setting (Display tab), and how strong it is. It shows in fights, at once.

**FILTER: SMOOTH** is new too: outlines are drawn round and straight in the screen's own resolution. It's used when CRT FILTER is OFF.

Fullscreen with the 4K drawing size looks best. Picking a filter turns "Smooth edges" (FXAA) off, as that smears the fine pattern; that
part needs a restart.

The life bars, gauges, names and numbers stay sharp, with faint lines.

## How it works

- The game ends a fight's picture with one shader, `PS_SF3Scanline`, when scan lines are on. The engine can load another in its place.
  Ours is `shaders/final_picture.hlsl` with `crt.glsl` and `smooth.glsl`. All of it is our own work.
- `scripts/build_shaders.py` compiles it into `src/video/final_picture_shader.h` and `final_picture_spirv.h`. At start `src/video/crt_filter.cpp` writes that to
  `data/crt-filter` and tells the engine, once before it makes its shaders and once after.
- The kind and strength go to the shader in the fourth number of the game's `mBlendConsts`, which nothing else uses.
- The game draws the bars on a layer of their own (`+0x148` of its drawing state, depth `+0x14C`; the fight is `+0x140` and `+0x144`) and
  joins the two before this step. The hook on `0x82232148` gives our shader that layer in place of the lines, noise and shade the old
  one used, and adds 16 to the number that says which filter.
- `src/video/filter_row.cpp` makes the row longer in the player's own copy of the options screen.

## Direct3D and Vulkan

Each needs its own file: `shaders/final_picture.hlsl` and `shaders/final_picture.frag`, with the filters themselves shared. Change both, and
make both again (`scripts/build_shaders.py`, once with `--spirv`). They give the same picture, compared dot by dot on software drivers.

With **Direct3D 12 on Intel graphics** the engine draws in another way ("rov"), where the filters don't show; the game's own scan lines do.
Vulkan works there. The Esc menu says so. The log says `Loaded replacement DXBC` or `Loaded replacement SPIR-V 3CA0229867680A80` when ours
is in use.
