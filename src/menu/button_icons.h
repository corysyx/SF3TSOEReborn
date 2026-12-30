// PlayStation buttons in place of Xbox ones, in the game's menus and ours. Esc, Controls, "Button icons". Standard library only.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

// Set once as the game starts, as its own menus are changed then.
void ShowPlayStationButtons(bool on);
bool PlayStationButtons();

// What a player with these buttons calls one: "RT" is "R2" on a PlayStation controller, "A" is "Cross".
const char* ButtonName(const char* xbox);

// Whether our menus show the keyboard's keys in place of the controller's buttons: whichever player 1 used last. These are set
// where the game reads the controller and used where we draw, on different threads.
void ShowKeys(bool on);
bool KeysShown();
// The key for "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "START" or "BACK". `key` as in the settings: "Return", or a list, whose first
// one counts. Given back as it's shown: "ENTER".
void SetKeyName(std::string_view xbox, std::string key);
std::string KeyName(std::string_view xbox);
// For our words: the key or the button, whichever is shown
std::string PromptName(const char* xbox);

// The game's menus have the pictures for both, from its PlayStation 3 version, and pick by the console's name. That name also
// picks menu rows, messages and what a press does, which have to stay as they are. So this turns round only the places that
// pick a picture. `flash` is the menu that's called `name` in the zip; one that isn't as expected isn't touched.
bool PickPlayStationIcons(std::string_view name, std::vector<uint8_t>& flash);
// The menus with such places
std::span<const std::string_view> MenusWithIcons();       // in screens.zip
std::span<const std::string_view> StartMenusWithIcons();  // in startscreen.wad.zip

}  // namespace sf3tsoereborn::menu
