#include "moves/pick_overlay.h"

#include <chrono>
#include <string>

#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "lobby/canvas.h"
#include "lobby/lobby_overlay.h"
#include "moves/pick_moves.h"

namespace sf3tsoereborn::moves {
namespace {

class PickOverlay final : public rex::ui::ImGuiDialog {
public:
    explicit PickOverlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

private:
    void OnDraw(ImGuiIO& io) override
    {
        for (int player = 0; player < 2; ++player) {
            const auto offer = ThePick().Offer(player, PickClock());
            if (!offer) continue;
            lobby::Canvas canvas(*ImGui::GetBackgroundDrawList(), io.DisplaySize, lobby::MenuFonts());
            constexpr float kWide = 330, kTop = 622, kBottom = 700, kEdge = 24;
            const float left = player ? 1280 - kEdge - kWide : kEdge;
            canvas.Box(left, kTop, left + kWide, kBottom, IM_COL32(30, 30, 30, 230), IM_COL32(4, 4, 4, 230));
            canvas.Frame(left, kTop, left + kWide, kBottom, offer->on ? lobby::kSelected : IM_COL32(70, 70, 70, 255));
            canvas.Text(left + 14, kTop + 20, 19, offer->on ? lobby::kSelected : lobby::kDim, std::string("NEW MOVES: ") + (offer->on ? "ON" : "OFF"));
            canvas.Text(left + 14, kTop + 40, 13, offer->on ? lobby::kText : lobby::kDim, NewMovesOf(offer->fighter));
            canvas.Button(left + 14, kTop + 61, "BACK", IM_COL32(200, 200, 200, 255), offer->on ? "TURN OFF" : "TURN ON");
        }
    }
};

}  // namespace

std::unique_ptr<rex::ui::ImGuiDialog> CreatePickOverlay(rex::ui::ImGuiDrawer* drawer) { return std::make_unique<PickOverlay>(drawer); }

double PickClock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

}  // namespace sf3tsoereborn::moves
