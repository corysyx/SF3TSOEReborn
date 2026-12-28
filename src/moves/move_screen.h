// Move Edit, tied to the game: its row on the main menu, the controller, the player's file, and what each player's versions are in a fight.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "lobby/switch_menu.h"
#include "moves/move_list.h"

namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::moves {

std::unique_ptr<rex::ui::ImGuiDialog> CreateMoveOverlay(rex::ui::ImGuiDrawer* drawer);
bool OnScreenMessage(std::string_view name);  // as in colours/colour_screen.h
bool TakePad(const lobby::Pad& pad);
bool PadTaken();

// For the other PC as two connect (online/link.h).
std::string PackedCustoms();
// The five versions that a player can choose from. Offline both players on this PC have the same. Online it's each one's own, as they
// were when the two connected, so both PCs agree; nothing for either of them while that isn't known.
std::array<Custom, kSlots> CustomsOf(const uint8_t* base, int player, int fighter);

}  // namespace sf3tsoereborn::moves
