// Puts the lobby's dip switch menu on the screen, on top of the game.
#pragma once

#include <filesystem>
#include <memory>

struct ImFontAtlas;

namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::lobby {

// Adds the game's menu font, read from the player's own game files. Without it the menu uses the plain one.
void AddMenuFont(ImFontAtlas* atlas, const std::filesystem::path& game_files);
struct Fonts;
const Fonts& MenuFonts();  // for our other menus
std::unique_ptr<rex::ui::ImGuiDialog> CreateOverlay(rex::ui::ImGuiDrawer* drawer);

}  // namespace sf3tsoereborn::lobby
