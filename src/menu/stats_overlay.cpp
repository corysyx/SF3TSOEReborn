#include "menu/stats_overlay.h"

#include <cstdio>
#include <string>
#include <utility>

#include <imgui.h>
#include <rex/cvar.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "lobby/canvas.h"
#include "lobby/lobby_overlay.h"
#include "online/play_online.h"

REXCVAR_DEFINE_BOOL(show_game_fps, false, "Video", "Show the game's frames per second in the corner");
REXCVAR_DEFINE_BOOL(show_online_ping, false, "Online", "Show the ping to your friend in the corner while connected");

namespace sf3tsoereborn::menu {
namespace {

class StatsOverlay final : public rex::ui::ImGuiDialog {
public:
    StatsOverlay(rex::ui::ImGuiDrawer* drawer, std::function<uint64_t()> frames)
        : ImGuiDialog(drawer), frames_(std::move(frames)) {}

private:
    void OnDraw(ImGuiIO& io) override
    {
        std::string text;
        if (REXCVAR_GET(show_game_fps)) {
            const double now = ImGui::GetTime();
            if (now - since_ >= 0.5) {
                const uint64_t count = frames_();
                fps_ = since_ > 0 ? double(count - counted_) / (now - since_) : 0;
                since_ = now;
                counted_ = count;
            }
            char number[32];
            std::snprintf(number, sizeof(number), "FPS %.0f", fps_);
            text = number;
        }
        if (REXCVAR_GET(show_online_ping)) {
            const auto status = online::OnlineStatus();
            if (status.state == online::LinkStatus::State::kConnected && status.ping_ms >= 0)
                text += (text.empty() ? "" : "   ") + std::string("PING ") + std::to_string(status.ping_ms) + " MS";
        }
        if (text.empty()) return;
        lobby::Canvas canvas(*ImGui::GetBackgroundDrawList(), io.DisplaySize, lobby::MenuFonts());
        canvas.Text(1264, 14, 17, lobby::kWhite, text, 1);
    }

    std::function<uint64_t()> frames_;
    uint64_t counted_ = 0;
    double since_ = 0, fps_ = 0;
};

}  // namespace

std::unique_ptr<rex::ui::ImGuiDialog> CreateStatsOverlay(rex::ui::ImGuiDrawer* drawer, std::function<uint64_t()> frames)
{
    return std::make_unique<StatsOverlay>(drawer, std::move(frames));
}

}  // namespace sf3tsoereborn::menu
