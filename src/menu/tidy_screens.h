// Takes what has no use on a PC off the game's screens, in a changed copy of the player's own screens.zip: the GAMER CARD button (the
// lobby, the match lists, the leaderboards and the replays) and CHANGE STORAGE DEVICE in Settings. DOWNLOADABLE CONTENT is called CONTENT, and
// opens on the match packs: the colour packs are all in the menu after picking a fighter.
// The CONTROLS page, where buttons are given to punches and kicks, gets a row BUTTON RELEASE: menu/controls_page_hook.h.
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
// The CONTROLS page with our row. It tells the game one of the first two when SAVE is picked, just before the game's own message, and is told
// the third, 1 or 0, along with the buttons.
inline constexpr std::string_view kReleaseOn = "ButtonReleaseOn", kReleaseOff = "ButtonReleaseOff", kReleaseShown = "buttonRelease";
std::optional<std::vector<uint8_t>> WithReleaseRow(std::span<const uint8_t> controls);
// A word of the screen's own, or one that stands for a word in the game's lists ("%back"), changed into another.
std::optional<std::vector<uint8_t>> WithWord(std::span<const uint8_t> flash, std::string_view word, std::string_view with);

// All of the above. `left` gets the names of the screens that stay as they were.
std::vector<uint8_t> TidyScreens(std::vector<uint8_t> zip, std::vector<std::string_view>& left);

}  // namespace sf3tsoereborn::menu
