# Controllers

Esc, Controls. Two players on one PC, and what each player's controller does.

- The engine's own `ConfigurableAssignment` gives every device to the first player, so a second controller did the same as the first and the
  game never saw one for Player 2. `src/menu/pad_players.*` puts a list of ours there: the first that's connected is Player 1's, the second
  Player 2's. The keyboard is Player 1's until that's changed.
- `src/menu/pads.*` is what a player sets up: buttons that change places, the middle, reach and deadzone of each stick, from where a trigger
  counts, vibration. Standard library only, tested in `tests/host/pads_test.cpp`.
- It's put in place in the hook of `XamInputGetState` (`live_intercept.cpp`), so for the game and our own menus in it. The Esc menu reads the buttons
  as they are: a mix-up can always be put right there. The hook asks the engine twice, once for controllers and once for the keyboard
  (`ReadOnly`), as the keyboard has keys of its own.
- Either player can open the menu with Start and Back, and move in it.
- Saved in `data/settings.toml`: `pad_players` (a digit for each controller in the order they came, 0 for nobody), `keyboard_player`,
  `pad_setup_1`, `pad_setup_2`, `release_input_1`, `release_input_2`.

Nothing of that changes a fight. The next one does, and needs the same version on both PCs.

## Button release input

To the game, letting go of a button is as good as pressing it when the motion of a special move is done. Each player can turn that off for his own fighter (`src/moves/button_release.*`).

It's in two places, and they're the same setting:

- **The game's own CONTROLS page**, below 3-KICK: **BUTTON RELEASE**, ON or OFF. The page is under HELP & OPTIONS, in the pause menus and at the fighter select, and is always for the controller that opened it.
  Left, right or A change it. As with the buttons above it, it counts with SAVE; CANCEL forgets it, and DEFAULT puts it to ON.
- Esc, Controls, "Button release input". There it counts at once. A CONTROLS page that's open meanwhile shows it when it's opened again.

- `sub_8233DF58` works out a player's buttons for a frame, at `0x83437420` + `0x406` for each player: `+2` held, `+4` held before, `+6` pressed, `+8` let go, `+0x0A` pressed or let go.
  Two punches at once are also `0x80` there, two kicks `0x800`, in the frame that they go down or up in and the one after it. EX moves ask for those.
- Every command of a fighter says which of these its button is looked for in: the low byte of its eighth number. In both lists, over all 20 fighters, it's 5 (`+0x0A`) for special moves, EX moves and Super
  Arts, 3 (`+6`) for throws, leaps and Raging Demon, and none for the rest. No command asks for a button to be let go only, so there's no "hold and let go" that this could break.
- `+0x0A` is read in the four places that bring out moves, and nowhere else: `0x82358F90`, `0x82358718`, `0x82357B78`, `0x82358110`. With OFF it's put together again from presses alone, right after
  `sub_8233DF58`. Our own moves and other inputs come out there too, so they need nothing.
- Target combos: `0x8235AC78` takes a button that was let go for the next hit when a fighter's `+0x221` has its highest bit. `0x822FB540`, a command that moves are written in, does the same. Both see none with OFF.
- Left as they are: moves that go on while a button is held (they read `+2`), those that want fast presses (the reader counts at each press or release), and shaking off a stun.
- The computer's fighter (`+3` of a fighter is 0) is never touched.

**Online** both PCs play both fighters, so both have to know. What a PC sends of its player is 32 bits for each frame (`sub_82215DE0`), of which the pad uses 28. The highest one says "my releases don't
count". It's in every frame, goes where the buttons go, and is there again when frames are played again; `sub_82215DE0` takes it off before the game sees it. So nothing has to be agreed on when
connecting, and a change is good for the next match with the same friend too: what's sent is kept from `SetFight` on. In ranked matches and tournaments as well, as it's only how a player likes his
buttons and gives him nothing that the arcade doesn't have.

**Offline** a change counts at once. Which player a side belongs to: the list at `0x83358608`, `+0x18` on; `+4` of each is the side, `+0x28` whose controller it is. A Local Match can be started the other way round.

**Recordings** keep 12 bits of buttons for each frame, all used, and the 72 bytes of the fight's switches. Byte 69 of those is read by nothing: it gets a bit for each player with releases off
(`sub_822D6688`), and a side that's played from a recording goes by that. Older ones, and those that come with the game, have 0 there: as in the arcade. Changed in the middle of an offline fight, the last
choice is the one that's kept.

Checked by running the game's own code in an emulator: 173 commands for special moves and Super Arts of all 20 fighters, each with one and with two buttons and the motion already done, 346 in all: 330 come out
on a press, the same with ON and OFF, and on letting go with ON only (the other 16 can't come out that way at all). 402 real motions with loose timing, buttons tapped, held up to 50 frames and pressed fast: every frame the
same. The 16 moves that go by a button while they run: the same, tapped, held and fast. Random fights: with OFF no move ever began on a release (with ON about one in five did), rewinds as online the
same, and with ON everything the same as without any of this. The game's own packer and unpacker for the net carry the bit. One thing is different: Lightning Legs by fast presses come at the next press, 2 or 3
frames later, when it was letting go that would have brought them.
A target combo's hit that comes by letting go was only read in the game's code: none came up in 338 tries. **Not yet in the real game**, nor online between two PCs.

### The row on the CONTROLS page

`flash/controlConfig.gfx` in `screens.zip`, changed in the copy that is made as the game starts, like the other menus (`WithReleaseRow` in `src/menu/tidy_screens.cpp`). A file that isn't as expected stays as it was, and the log says so.

- The page is eight rows and SAVE, DEFAULT, CANCEL, for one controller. It asks with `GetConfigData` and gets `ReturnConfigData` (the eight buttons and `controller`); SAVE sends `SaveConfigData`, DEFAULT
  `GetDefaultControllerData`, answered by `DefaultConfigData`. The game's side is `0x822646A0`, in all three menus that show the page.
- Any button on one of its rows gives that button to the row, so there's no way back but CANCEL. On ours only left, right and A do something.
- The rows are 36 dots apart in place of 38, so that the ninth fits above SAVE. Its ON and OFF are the page's own text for SAVE and the like. No picture is changed, so the sharp ones still fit. The words are
  English in all six languages.
- `src/menu/controls_page_hook.cpp`: `buttonRelease` (1 or 0) goes along with `ReturnConfigData` (`0x82264960`), and `ButtonReleaseOn` or `ButtonReleaseOff` comes just before `SaveConfigData`. It's saved for the
  same controller as the buttons, the game's `+0x24`.

Checked by running the page's own steps in a small Flash player of ours, with the game's fonts and pictures: 180 runs of random presses do the same as before, but for the extra row. The game's side is only read.
**Not yet in the real game.**
