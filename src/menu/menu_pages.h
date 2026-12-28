// The way from the game's own menus into the Esc menu: Achievements, Content > DLC Content, and Invite Player in the lobby each open it on
// their page. Standard library only.
#pragma once

#include <functional>
#include <optional>
#include <string_view>

namespace sf3tsoereborn::menu {

enum class MenuPage { kOnline = 3, kExtras = 4, kAchievements = 5 };  // the tabs in settings.cpp, from the left

// What the menus tell the game: true for one that the Esc menu answers instead, so the game mustn't see it.
bool OnScreenMessage(std::string_view name);

// How the menu is opened. The menu asks, as it opens, on which page; that answers once.
void SetMenuOpener(std::function<void()> open);
// As Esc does.
void OpenOrClose();
std::optional<MenuPage> TakePage();

}  // namespace sf3tsoereborn::menu
