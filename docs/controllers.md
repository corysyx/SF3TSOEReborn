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
  `pad_setup_1`, `pad_setup_2`.

Nothing of this changes a fight, so the online version stays the same.
