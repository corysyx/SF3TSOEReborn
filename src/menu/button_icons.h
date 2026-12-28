// PlayStation buttons in place of Xbox ones, in the game's menus and ours. Esc, Controls, "Button icons". Standard library only.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

// Set once as the game starts, as its own menus are changed then.
void ShowPlayStationButtons(bool on);
bool PlayStationButtons();

// What a player with these buttons calls one: "RT" is "R2" on a PlayStation controller, "A" is "Cross".
const char* ButtonName(const char* xbox);

// The game's menus have the pictures for both, from its PlayStation 3 version, and pick by the console's name. That name also
// picks menu rows, messages and what a press does, which have to stay as they are. So this turns round only the places that
// pick a picture. `flash` is the menu that's called `name` in the zip; one that isn't as expected isn't touched.
bool PickPlayStationIcons(std::string_view name, std::vector<uint8_t>& flash);
// The menus with such places
std::span<const std::string_view> MenusWithIcons();       // in screens.zip
std::span<const std::string_view> StartMenusWithIcons();  // in startscreen.wad.zip

}  // namespace sf3tsoereborn::menu
