// The line on the character select screen that offers a fighter's new moves (pick_moves.h).
#pragma once

#include <memory>

namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::moves {

std::unique_ptr<rex::ui::ImGuiDialog> CreatePickOverlay(rex::ui::ImGuiDrawer* drawer);
double PickClock();  // seconds, for pick_moves.h

}  // namespace sf3tsoereborn::moves
