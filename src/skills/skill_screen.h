// Skill Edit, tied to the game: its row on the main menu, the controller, the player's files, and the fight.
#pragma once

#include <filesystem>
#include <memory>
#include <string_view>

#include "lobby/switch_menu.h"

namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::skills {

void SetGameFiles(const std::filesystem::path& game_files);
std::unique_ptr<rex::ui::ImGuiDialog> CreateSkillOverlay(rex::ui::ImGuiDrawer* drawer);

// Everything the menus tell the game (0x822734A8). True: it was our row, which the game doesn't know.
bool OnScreenMessage(std::string_view name);
// Every time the game reads the controller. True: the game must see an untouched one.
bool TakePad(const lobby::Pad& pad);
bool PadTaken();

}  // namespace sf3tsoereborn::skills
