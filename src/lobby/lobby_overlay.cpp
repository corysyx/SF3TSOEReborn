#include "lobby/lobby_overlay.h"

#include <cstring>
#include <fstream>
#include <iterator>

#include <imgui.h>
#include <rex/logging/macros.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "lobby/game_font.h"
#include "lobby/lobby_rules.h"
#include "lobby/switch_menu_draw.h"
#include "rules/rules_hook.h"

namespace sf3tsoereborn::lobby {
namespace {

Fonts g_fonts;  // UI thread only

ImFont* Add(ImFontAtlas* atlas, const Bytes& font, float size)
{
    void* copy = IM_ALLOC(font.size());  // the atlas frees it
    std::memcpy(copy, font.data(), font.size());
    ImFontConfig config;
    config.OversampleH = config.OversampleV = 2;
    return atlas->AddFontFromMemoryTTF(copy, int(font.size()), size, &config);
}

class Overlay final : public rex::ui::ImGuiDialog {
public:
    explicit Overlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

private:
    void OnDraw(ImGuiIO& io) override
    {
        // The list behind all windows: nothing here takes the mouse, and F4 stays on top.
        lobby::DrawCombos(*ImGui::GetBackgroundDrawList(), io.DisplaySize, rules::CombosLeft(), g_fonts);
        lobby::Draw(*ImGui::GetBackgroundDrawList(), io.DisplaySize, CurrentView(), g_fonts);
    }
};

}  // namespace

void AddMenuFont(ImFontAtlas* atlas, const std::filesystem::path& game_files)
{
    std::ifstream in(game_files / "zip" / "font.wad.zip", std::ios::binary);
    const Bytes zip{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const auto font = MenuFont(zip);
    if (!font) {
        REXLOG_WARN("[lobby] the game's menu font couldn't be read; the lobby menu uses a plain one");
        return;
    }
    g_fonts = {Add(atlas, *font, 28.0f), Add(atlas, *font, 60.0f)};
}

const Fonts& MenuFonts() { return g_fonts; }

std::unique_ptr<rex::ui::ImGuiDialog> CreateOverlay(rex::ui::ImGuiDrawer* drawer)
{
    // The toolkit takes the last font added for its own windows too; those keep the font they had.
    ImGuiIO& io = drawer->GetIO();
    if (g_fonts.normal && !io.Fonts->Fonts.empty()) io.FontDefault = io.Fonts->Fonts.front();
    return std::make_unique<Overlay>(drawer);
}

}  // namespace sf3tsoereborn::lobby
