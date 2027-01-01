#include "menu/stats_overlay.h"

#include <cstdio>
#include <string>
#include <utility>

#include <imgui.h>
#include <rex/cvar.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "colours/colour_screen.h"
#include "lobby/canvas.h"
#include "lobby/lobby_overlay.h"
#include "menu/button_icons.h"
#include "menu/hd_pictures.h"
#include "menu/menu_pad.h"
#include "online/play_online.h"
#include "online/version_note.h"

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
        DrawHdPictures(io);
        DrawInvite(io);
        DrawVersions(io);
        DrawHidden(io);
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

    // Work that starts by itself with the game (LeaveOutOldPictures) says so.
    void DrawHdPictures(ImGuiIO& io)
    {
        constexpr double kEndShows = 12;
        if (!MayShowHdProgress()) return;
        const HdProgress progress = HdPicturesProgress();
        const bool ended = progress.state != HdProgress::kBusy;  // or it was never started, as the player stopped it before
        if (!ended) hd_ended_ = -1;
        else if (hd_ended_ < 0) hd_ended_ = ImGui::GetTime();
        std::string text;
        if (progress.state == HdProgress::kBusy)
            text = "MAKING YOUR HD PICTURES" + (progress.part >= 0 ? "   " + std::to_string(int(100 * progress.part)) + "%" : std::string());
        else if (ImGui::GetTime() - hd_ended_ > kEndShows) return;
        else if (progress.state == HdProgress::kDone) text = "HD PICTURES READY.  RESTART THE GAME TO SEE THEM";
        else text = progress.state == HdProgress::kNothing ? HdIdleNote() : "HD PICTURES COULDN'T UPDATE:  ESC, EXTRAS";
        if (text.empty()) return;
        lobby::Canvas canvas(*ImGui::GetBackgroundDrawList(), io.DisplaySize, lobby::MenuFonts());
        canvas.Text(16, 60, 17, progress.state == HdProgress::kDone ? lobby::kChanged : lobby::kWhite, text);
    }

    // A friend asks us to their match. The menu opens on the page with the answer (settings.cpp).
    void DrawInvite(ImGuiIO& io)
    {
        const double now = ImGui::GetTime();
        if (now - looked_ > 0.5) {
            looked_ = now;
            const auto invite = online::Friends().invite;
            inviter_ = invite ? std::string(online::NameOnly(invite->label)) : std::string();
        }
        if (inviter_.empty() || TheGate().IsOpen()) return;
        lobby::Canvas canvas(*ImGui::GetBackgroundDrawList(), io.DisplaySize, lobby::MenuFonts());
        canvas.Text(640, 36, 20, lobby::kChanged, inviter_ + " invites you to a match.   " + ButtonName("Start") + " + " + ButtonName("Back") + ", or Esc", 0.5f);
    }

    // In the way as little as possible: for a while each time that it's something new.
    void DrawVersions(ImGuiIO& io)
    {
        constexpr double kShows = 20;
        const double now = ImGui::GetTime();
        if (now - versions_looked_ > 0.5) {
            versions_looked_ = now;
            std::string problem = online::VersionProblem(online::OnlineStatus(), online::Friends());
            if (problem != versions_) versions_ = std::move(problem), versions_since_ = now;
        }
        if (versions_.empty() || now - versions_since_ > kShows || TheGate().IsOpen()) return;
        lobby::Canvas canvas(*ImGui::GetBackgroundDrawList(), io.DisplaySize, lobby::MenuFonts());
        canvas.Text(640, 62, 20, lobby::kChanged, versions_, 0.5f);
    }

    // The other player made colours or projectiles of their own, and the switch for them is off on this PC.
    void DrawHidden(ImGuiIO& io)
    {
        if (!colours::SaysHidden() || TheGate().IsOpen()) return;
        lobby::Canvas canvas(*ImGui::GetBackgroundDrawList(), io.DisplaySize, lobby::MenuFonts());
        canvas.Text(640, 150, 20, lobby::kChanged, "You have the other player's colours and projectiles switched off.   Esc, Online", 0.5f);
    }

    double hd_ended_ = -1, looked_ = 0, versions_looked_ = 0, versions_since_ = 0;
    std::string versions_;
    std::string inviter_;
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
