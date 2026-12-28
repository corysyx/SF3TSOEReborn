// Takes what has no use on a PC off the game's screens, in a changed copy of the player's own screens.zip: the GAMER CARD button (the
// lobby, the match lists, the leaderboards and the replays) and CHANGE STORAGE DEVICE in Settings. DOWNLOADABLE CONTENT is called CONTENT, and
// opens on the match packs: the colour packs are all in the menu after picking a fighter.
// The main menu's rows are in colours/menu_row.h. Standard library only.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

// One of the game's screens, changed. Nothing when it isn't as expected.
std::optional<std::vector<uint8_t>> WithoutGamerCard(std::span<const uint8_t> flash);
std::optional<std::vector<uint8_t>> WithoutStorageRow(std::span<const uint8_t> options);
// The screen of the installed packs, with the match packs alone.
std::optional<std::vector<uint8_t>> OnlyMatchPacks(std::span<const uint8_t> content);
// A word of the screen's own, or one that stands for a word in the game's lists ("%back"), changed into another.
std::optional<std::vector<uint8_t>> WithWord(std::span<const uint8_t> flash, std::string_view word, std::string_view with);

// All of the above. `left` gets the names of the screens that stay as they were.
std::vector<uint8_t> TidyScreens(std::vector<uint8_t> zip, std::vector<std::string_view>& left);

}  // namespace sf3tsoereborn::menu
