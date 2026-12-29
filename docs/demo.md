# Demo mode

`Demo.bat` starts the game with a scene that both fighters play by themselves in a Local Match, to record it. Made for the trailer.

1. Ken, nearly out, parries all of Chun-Li's Houyoku-Sen and wins with Shippu Jinrai-Kyaku.
2. to 4. Ryu, Ken or Sean goes over a Hadoken with the Dive Flip and grabs.

- `src/demo/scenes.*` decides what each player presses, frame by frame, from the fight's memory: distance, state, step of the animation. Standard library only, tested in
  `tests/host/demo_test.cpp`. Hits and parries are the game's own. What it writes: the cursor on the character select, and health and stocks before a scene starts.
- `src/demo/demo_hook.cpp` gives it to the game. `0x822ADB10` runs a frame of everything after `0x822AD0D8` has read the pads (`0x8343FDDC`, `0x834404D0`), so the presses for the
  character select go in there. `0x822D46B8` gives the fight a player's buttons, past the button setup. The pause menu keeps the real controller.
- A scene has rules of its own (`Rules()`): the arcade's with New Moves, full gauges, no timer, four rounds. The saved switches, moves and colours aren't touched.
- The scene is in the environment (`SF3_DEMO_SCENE`), so it can't end up in the settings. Only in a Local Match (mode 1): nothing online changes.

A Local Match waits on a screen of its own until a second player presses Start. In demo mode `0x82265EA8` gets the answer that the screen's movie gives then, the engine's
idle stand-in is Player 2's controller, and every real controller and the keyboard are Player 1's, whatever is set up in Esc, Controls (that isn't changed).

## Parries

`0x822C9F00` asks whether the timer at +0x1C of a player's input (`fighter + 0x390`) is above 0. A tap forward sets it to 8 and it counts down, also while a parry holds both.
So a tap 1 to 7 frames before the kick does it; the scenes tap 3 before. A second tap while the timer runs doesn't count.
Chun-Li's kicks land at steps 72, 84, ... 156, 198, ... 282 and 360 of animation 50 (`fighter + 0x204`).

**Checked** in the emulator with the game's own fight code, from 7 starting places and with the presses on time and a frame late: 15 to 17 parries and the K.O. each time, and every
Dive Flip grab. **Not checked there:** the character select, the start of a round and rematches. Those need the real game.
