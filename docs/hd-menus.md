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

- **Which model:** `realesrgan-x4plus`, and a quicker one on slow PCs, see below. The anime one (`realesrgan-x4plus-anime`) made the painted faces into cartoons and changed their eyes.
- **Paintings of characters** (`painted()`): upscalers make eyes too white and bright. The colours are moved back to the original's, everywhere a
  little and around the eyes (`EYES`, a place for each character) a lot.
- **Everything else** (`gentle()`): the AI smears rough concrete and draws lines into soft shades. So its picture is only used where the original
  has a strong edge: letters, icons, faces. The rest is the original, enlarged. A picture without any edges isn't made at all.
- **Size:** 3 times, for 4K. Short animations are 2 times. All together about 3.6 GB on disk; the game loads only what it shows, but keeps it.
  196 of them are over 2 MB: see "Vulkan, and pictures of over 2 MB".
- **How the engine knows a picture:** `textures/<16 hex digits>.dds`, the XXH3 of the picture as it is in the console's memory: DXT1 or DXT5,
  the bytes of each half swapped (`guest_bytes()`). The menus' pictures (Flash, `0x824BDB88`) are tiled, in areas of 128 by 128 dots; those of the
  character select and the fight (`0x824701A8`, all of `hirez*.wad.zip`) are in plain rows, each filled up to 128 dots. Checked row by row against
  what the game's own loader writes. What a picture didn't fill was left over from something else, so `src/menu/clean_pictures.cpp`
  clears it: **these pictures need our build**. If one still isn't found, start the game with `texture_dump_enabled = true`, show it, and run
  `python scripts/hd_menus.py` again: it reads the digits from the names under `dumps/`.
- **No two pictures have the same size** (`own_size()`, as each is made; `all_different()` for those from before). The engine finds a picture it already has by its place in memory and its size, and
  then shows what was on it before (`TextureCache::FindOrCreateTexture`: `textures_.find(key)`, whose `replacement_content_hash_` is the old
  one). The game uses a place again for the next picture, and 150 of them were 96 by 96, so arrows and buttons swapped now and then.
- **Pictures from an older version** are left out as the game starts, so the game's own ones show, and the update starts by itself (`LeaveOutOldPictures`; a line in the
  corner says so). They show after a restart. When the player presses Stop, `stopped.txt` keeps it from starting by itself again, until they press Go on:
  the corner says that too, at each start.
- **Never clear more than `PictureMemory()`.** The first version took plain rows for tiles, and wiped the start of whatever came next in memory:
  tops of pictures were missing all over. The sizes are checked against the game's own `D3DDevice_CreateTexture` for 8436 shapes.
- **Small portraits** (command list, replays, life bars) are the big ones made small, so they're drawn again from those (`REDRAWN`). Q has no big one.
  Lettered buttons (`KEPT`) stay as they are: the AI made up its own letters.
- **Life bars** with the player's own colours are another picture, so they stay as they were.

## Vulkan, and pictures of over 2 MB

The game comes set to Vulkan (`gpu_backend = "vulkan"` in `sf3tsoereborn.toml`; "any" would be Direct3D 12 on Windows, as the engine tries that first).
Until 1 Jan 2027 the pictures had only ever been seen with Direct3D 12, on one PC.

- **What was wrong:** the engine reads each picture into the PC's memory as plain RGBA, 4 bytes a dot, and on Vulkan brings it to the card as one piece of
  a 2 MB page (`VulkanTextureCache::LoadTextureDataFromReplacementImpl`, `VulkanUploadBufferPool` with its default page). A larger piece isn't given out
  (`GraphicsUploadBufferPool::Request`: `size > page_size_`), without a word in the log, and the engine then fills the picture, which already has the new
  size and kind, from the game's own compressed one. So everything up to 724 by 724 dots was sharp, and **196 of the 577 pictures** were not: all
  paintings, portraits, win screens and backgrounds, up to 5400 by 6300 dots (130 MB). With Direct3D 12 each picture gets a buffer of its own size.
  How such a picture then looks (wrong colours, or empty) was only read, not seen.
- **How it's known:** `tests/vulkan/run.sh` runs the toolkit's own device and pool on any Vulkan, also Mesa's software one, and does the engine's steps
  for each size: 381 arrive, 196 get no piece. The player's `rexgpu-xenos.dll` makes that pool with `0x200000`, and has both functions below.
- **The way round it** (`src/video/large_pictures_pool.cpp`, Windows): the engine's graphics part is a DLL of its own and calls the toolkit's pool through
  its list of imported functions. As the game starts, before the first picture, our two functions are put there for the pool's constructor and its
  `Request`. Of the two pools that carry data for copying only the one for pictures asks for single pieces; before its first page its page size is
  set to what the largest picture in `mods/hd-menus/textures` needs, in whole pages, 256 MB at most. Nothing else changes, and the toolkit's files on
  disk are never touched. With it all 577 arrive and read back right in the same run. **Not yet seen on a real PC.**
- **What it costs:** a page stays until the game ends, and a frame that brings many large pictures needs several: 260 MB with one picture a frame,
  650 to 780 MB with twenty. That is the PC's memory, not the card's. The engine also keeps every picture it has shown in the PC's memory (up to
  3.6 GB for all), and on the card as many as `texture_cache_memory_limit_hard` allows; both are the same with Direct3D 12.
- **If the engine's DLL is ever another one** the log says `[hd] rexgpu-xenos.dll isn't as expected`, nothing is changed, and the menu says how many
  pictures are too large for Vulkan. On Linux there's no such list to change: there large pictures still don't show.
- **What else was compared** between the two ways, all alike: how a picture is found (fingerprint of the game's memory, the key's size and kind changed
  to RGBA, one level, the layout of the game's own one kept for watching its memory), the order of the colours, the largest size (16384 dots or more on
  every card), how much the card may hold and what's thrown out first. `vertex_shader_not_found` at the start of a log is the engine's saved list of
  pipelines without their shaders: those are skipped and made again when they're drawn. It has nothing to do with pictures.

## When it doesn't work on a PC

**First look at the line under "HD pictures" in Esc, Extras** (also the second line of Copy report, and `[hd] pictures:` in the game's log at the start and
the end): `Vulkan, 570 found, 34 shown in this session, 0 failed`. "found" is what the engine will find, by its own rule. "shown" and "failed" are counted
where the engine asks for the piece (see above), so only on Vulkan; "failed" ones are too large for the page. `not in use: switched off`, or
`from an older version, being made again`, says that the engine wasn't given them. No line at all: there are no pictures yet.

The menu says what to do, and **Copy report** puts a short report on the clipboard, without the player's name, folders or addresses. Its first five
lines say which state the PC is in (`HdReportHead`): 1 the versions of the game, the tool and the pictures; 2 how the game draws (the setting, and
whether Vulkan or Direct3D 12 is loaded), the PC's graphics cards, and the cards that the AI tool itself saw; 3 how many pictures were made and are
there, how many are listed but gone, how many are still to make, and whether they're switched on, shown in this run, or stopped; 4 the last error in
the log; 5 the log's last line with its time, how long ago that was, and what runs now. Then what the menu shows, the log's last 30 lines with the
newest first (a chat program cuts off the end), and what the log says about the PC. The log is `logs/hd-menus.log` (`data/hd-menus.log` when that
can't be written); the one before it is `hd-menus-before.log`. Its line "found:" says what was in the folders as the tool began.

- **Nothing is called ready or finished that isn't** (`HdPicturesIn`, `tests/host/hd_states_test.cpp`). The game counts the pictures: "Ready" needs
  every picture of `made.txt` to be there, and the menu says "412 of your pictures are finished and show after a restart. 158 are still to make."
  (`unfinished.txt`: how many are left, and of how many, written after each picture). Before, a folder with the right version and no picture was "Ready,
  and up to date" with no button but Delete, and a run that was cut off before its first picture was "Some of your pictures are finished".
- **Every state that the folders can be in** is in that test, with what each older version left behind, and for each one "Delete HD pictures and start
  again" is shown to leave nothing of ours: that button is the way out of all of them. The script in real folders: see "Checking the tool" below.
- **Switched off** (the tick "Use them") stays in `mods/mods.toml` when the pictures are deleted. Whoever presses Download and make them, Go on or
  Delete HD pictures and start again gets them switched on (`SwitchOn`): else "Done. They show after a restart" would never come true.
- **A script that a game left behind** holds the tool's lock, and nothing could be made or deleted until the PC was restarted. The game that holds
  the lock of the games (`OnlyOne`) ends it (`EndLeftOverScript`, by `running.txt`), as the script itself does when it starts. One that was started
  in a window is the player's, and the message says to close it, or to restart the PC when there's no such window.
- **Work that starts by itself must get somewhere** (`MayStartByItself`, `data/hd-tries.txt`). Making them shares the graphics card with the running
  game. Should that ever end the game or the driver, it would do so a minute after every start. After three starts in a row that brought no new picture
  it waits, and the corner says "HD PICTURES DIDN'T GET ON IN 3 STARTS: ESC, EXTRAS". The player's own press counts anew. **Whether the upscaler and
  the game get along on one small card has never been seen on a real PC.**
- **A laptop that sleeps** looked like a graphics card that hangs: "stuck", and the rest was made in a worse way. The time that everything stood still
  doesn't count now (`ASLEEP`), and a card that lost its work by sleeping gets the same way again.
- **The Microsoft Store's Python** writes below `AppData` into a copy of its own. With the game in such a folder the game would never see a picture,
  so that Python isn't used there (`Fits`, exit code 8), and the next one is tried. Not seen on a real PC.
- **A folder with too long a name** (over 260 letters with the Python packages in it) gets its own message. So does a disk that fills up meanwhile.

- **Seen on a friend's laptop** (Store Python, Quadro T1000): the first try on a new PC always ended with "No module named 'xxhash'". Python remembers a
  folder on its path that wasn't there as empty, so it never saw what pip had just put into it. Now other Pythons do the trying (`works()`), and the folder
  only goes on the path once it's right. Then the game was closed in the middle, and the upscaler went on without it and held its folder: "Cannot create a
  file when that file already exists", for good. Now each run has new folders (`unused()`), nothing needs an old one to be gone (`clear_away()`), the
  script ends with the game (`--game`), and the game first ends what still runs from its own `tools/hd-menus` (`EndLeftOvers`). Why Windows' job
  object didn't end it isn't known.
- **Python:** the one in `Play.bat` (Setup used it), `py -3`, `python`, the registry, the usual folders; 64-bit, 3.9 or newer. If one can't have the packages
  (exit code 3), the next is tried. With none, a button installs it with winget. We don't bring our own.
- **Packages:** pip, then the same files straight from PyPI (`WHEELS`, with their SHA-256; Python 3.11 to 3.15, 64-bit Windows).
- **Downloads** (`fetch()`) go on where they were cut. Python and Windows' own curl take turns. The upscaler's zip from the browser's Downloads folder is taken too.
- **Nobody has to guess whether it still works** (`Meter`). A friend's log ended with "577 to make": the first line after that came a minute later, the
  bar stood at 0, and the menu gave no time. Now the menu says "Making picture 120 of 577 (menus, 45%), about 20 minutes left", new every second or so, with
  a bar for all of the work (a sixth line in `data/hd-pictures.txt`, in thousandths). The log gets a line for each batch, each decision with its reason, and
  at least each minute. It also names the versions of numpy, pillow and xxhash that are in use, and from where.
- **Small pictures first** (`ORDER`): the menus are half of the pictures and a fifth of the work. Each one is finished in a second thread while the
  upscaler makes the next, and kept at once. So a stop or a closed game loses only those in the works, and the finished ones show after any restart, as
  `unfinished.txt` says that some are missing (`HdPictures::kSome`).
- **The upscaler** (`Upscaler`): the best model; if it fails, smaller parts, the quick model, each other graphics card, and at last the processor, with the
  PyPI package `ncnn`, as the upscaler's program itself has no such way (`-g -1` is "invalid gpu device"). Cards under 7 GB start with small parts. A picture
  that isn't about the original (black, broken: `seems_right()`) is made again in the next way. An error from Vulkan ends a way at once. 90 seconds without
  a sign of life count as stuck (3 minutes until the first one); then the card gets one more try, with small parts and the quick model.
- **Slow cards:** all of it is about 210 million dots. The first pictures show how fast the card is, with at least 5 seconds of measuring and without the
  longest pause, as Windows can hold anything up for a moment. With two cards the other one is tried before a card counts as slow. If the best model would need over 45 minutes for
  all, the quick one (`realesr-animevideov3`) does it, about 15 times faster, and the menu says so. After `hold_to()` its faces look nearly the same.
  Esc, Extras has "How: Automatic, Quick, Best" (`hd_pictures_way`). By hand: `--best`, `--quick`, `--gpu 1`, `--again`.
- **How long on a laptop's Quadro T1000:** never measured. From the models' size: about 15,000 dots a second with the best one, so nearly 4 hours, and
  about 250,000 with the quick one, so 15 minutes for the card. With the rest of the work, and the game running meanwhile, 20 to 40 minutes.
- **Delete HD pictures and start again...** (`src/menu/hd_files.cpp`) first says how many files go and how large they are. It takes the pictures that are in
  `made.txt` (from before there was a list: those that look as the script writes them), and in the tools' folders only names that the script gives. It
  never follows a link, and leaves everything else where it is, also in the same folder. What's in use just then goes as the game starts next time
  (`data/hd-delete.txt`): only the files listed there, if they still have the same size and time, and not at all once the player has pressed Go on. While
  the script runs, also from a window, nothing is deleted. The script doesn't touch pictures there that aren't its own either.

## Checking the tool

`tests/host/hd_state.cpp` is a small program that says what the game would say of a game folder, and deletes as the button does. With it and a stand-in
for the upscaler, the script was run in folders in each state (they need the game's files, so they aren't in the repository): a PC's first time, the
first version's leftovers, those of 31 December (version 2 written before the first picture, with and without Stop), the game closed in the middle
twice, Stop and Go on, a script from before that still runs, a sleeping laptop, a full disk and one that fills up, version 2's pictures, and Delete
from the middle. Each ends with all pictures and "ready". Not checked anywhere: a real graphics card, Windows itself, an antivirus.

## A simpler way that needs no graphics card (not built)

Sharp resampling without AI: Lanczos, and a little unsharp mask on the colours. All 570 pictures took 140 seconds on one slow processor thread, most of
it for the large paintings, and are the same 3.8 GB. Letters and buttons come out nearly as the AI's, paintings clearly softer. It could be a first set
that shows after one restart, replaced by the AI's as they come, or what's used when no way works. The pictures only load as the game starts, so it
would not show "at once" either.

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


## The new name on the title screen

Esc, Extras, "Title screen": New name (the default) or The original, shown at the next start. `src/menu/title_name.cpp`, with a host test
(`tests/host/title_name_test.cpp`; give it `assets/zip/startscreen.wad.zip` and it checks the real file too).

- **What changes:** as the game starts, a copy of the player's `startscreen.wad.zip` goes to `data/colour_edit/zip`, where the PlayStation
  icons' copy already went. In it only the Flash file `startscreen.gfx` is changed, and two pictures of ours are added. The player's own
  files are never written.
- **The game's logo and "Fight for the Future" stay the game's own pictures, byte for byte.** The Flash file only places them anew: the
  logo's clip shows the logo at 0.84 of its size with TM and (R) still beside it, and a new shape shows rows 79 to 119 of the old ONLINE
  EDITION picture, which are those words. So the sharp pictures of `mods/hd-menus` still count for both: the engine knows them by what is on them.
- **ULTRA and ONLINE are ours:** drawn by `scripts/title_name.py` with the open font Anton (`third_party/README.md`) and kept in
  `src/menu/title_art.h` as finished DXT5 files, deflated, 3 dots for a unit, so they are sharp at 4K without `mods/hd-menus`. ULTRA is in the
  logo's clip, under the logo, so it flies in and flashes white with it. What the logo hides of it is cut away: the logo fades in, and it
  would show through.
  ONLINE is in the small plate's clip and slides down with it, under the game's own shade over the lower screen, as ONLINE EDITION was.
- **Our pictures count one stage dot for each of theirs** (1024 by 512 in the Flash file, 1024 by 512 in the DDS) and the shape's place makes
  them small. The game's own pictures count smaller than they are (583 by 289 for 1024 by 512), stretched over the whole picture; with one for
  one it can't matter how the game divides.
- **Another look** is another run of the script: the table at the end of `title_art.h` (`kLook`) has every place and size, in twips.
- **"Press START button"** stood 10 units right of the middle and is moved. With PlayStation icons the line is "Press (START) to begin", in a
  clip with a frame for each language; that one is left as it was.
- **If anything isn't as expected** (another Flash file, other pictures, a zip with a note at its end) nothing is changed, and the log says
  `[title] the title screen isn't as expected (why)`.
- **Not yet seen in the real game.** Checked with a small renderer of our own against the player's recording. To look at on a PC: the fly-in,
  New name with and without PlayStation icons, with and without `mods/hd-menus`, and The original again.
