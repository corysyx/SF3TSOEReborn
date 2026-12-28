// Puts the rows "COLOUR & PROJECTILE" and "MOVE EDIT" on the game's main menu, next to HELP & OPTIONS, calls the add-ons CONTENT and DLC
// CONTENT, and takes "Join Xbox LIVE Party" off the Multiplayer menu. The menu is a Flash file in assets/zip/screens.zip.
// This makes a changed copy of the player's own file; the original stays as it is. Standard library only.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::colours {

// What the menu tells the game when the row is picked. The game itself doesn't know it: colour_screen.cpp takes it.
inline constexpr std::string_view kRowPicked = "ColourEdit", kMovesPicked = "MoveEdit",  // moves/move_screen.cpp takes the second
                                  kMusicPicked = "MusicPacks";  // and menu/music_screen.cpp this one, in CONTENT

std::optional<std::vector<uint8_t>> AddMenuRow(std::span<const uint8_t> flash);
// The last steps of a menu are init(), which draws it. Puts others before them, in the part of the file that has the word `marker` in it.
std::optional<std::vector<uint8_t>> AddBeforeInit(std::span<const uint8_t> flash, std::string_view marker, std::span<const uint8_t> steps);
// The whole of screens.zip, with the changed menu in it.
std::optional<std::vector<uint8_t>> AddMenuRowToZip(std::span<const uint8_t> zip);
// A zip with another file in place of the one that's called `name`.
std::optional<std::vector<uint8_t>> ReplaceInZip(std::span<const uint8_t> zip, std::string_view name, std::span<const uint8_t> file);

}  // namespace sf3tsoereborn::colours
