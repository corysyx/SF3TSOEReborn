// Frames per second and online ping in the corner of the game, each switched on in the Esc menu.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>

namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::menu {

// `frames` gives how many frames the game has drawn so far.
std::unique_ptr<rex::ui::ImGuiDialog> CreateStatsOverlay(rex::ui::ImGuiDrawer* drawer, std::function<uint64_t()> frames);

}  // namespace sf3tsoereborn::menu
