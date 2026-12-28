// Combo Edit, tied to the game: its row on the main menu, the controller, the player's files, and playing a combo in training and Versus.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>

#include "lobby/switch_menu.h"

namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::combos {

void SetGameFiles(const std::filesystem::path& game_files);
std::unique_ptr<rex::ui::ImGuiDialog> CreateComboOverlay(rex::ui::ImGuiDrawer* drawer);

// Everything the menus tell the game (0x822734A8). True: it was our row, which the game doesn't know.
bool OnScreenMessage(std::string_view name);
// Every time the game reads the controller. True: the game must see an untouched one.
bool TakePad(const lobby::Pad& pad);
bool PadTaken();
// Buttons the game mustn't see now: the clicks of the sticks, in such a fight.
uint16_t HiddenButtons();

}  // namespace sf3tsoereborn::combos
