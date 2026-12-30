#include "lobby/switch_menu_draw.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include <imgui.h>

#include "lobby/canvas.h"
#include "lobby/lobby_rules.h"

namespace sf3tsoereborn::lobby {
namespace {

void DrawMenu(Canvas& canvas, const View& view)
{
    const SwitchMenu& menu = *view.menu;
    constexpr float kLeft = 332, kRight = 938, kTop = 160, kBottom = 555, kFirst = 199, kStep = 32.3f;
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(0, 0, 0, 205), IM_COL32(0, 0, 0, 205));

    canvas.Text(640, 102, 34, kText, view.in_settings ? "DIP SWITCHES" : "LOBBY DIP SWITCHES", 0.5f);
    canvas.Text(640, 137, 18, kDim, "They count in Arcade, Local Match, training and player matches that you host. Not in ranked matches or tournaments.", 0.5f);
    canvas.Box(kLeft, kTop, kRight, kBottom, IM_COL32(30, 30, 30, 255), IM_COL32(4, 4, 4, 255));
    canvas.Frame(kLeft, kTop, kRight, kBottom, IM_COL32(70, 70, 70, 255));

    const auto switches = rules::Switches();
    for (size_t row = 0; row < SwitchMenu::RowsOn(menu.Page()); ++row) {
        const size_t index = SwitchMenu::At(menu.Page(), row);
        const rules::Switch& s = switches[index];
        const uint8_t value = menu.Rules()[s.byte];
        const float y = kFirst + kStep * float(row);
        const bool selected = index == menu.Selected();
        if (selected) {
            canvas.Box(kLeft, y - 17, kRight, y + 17, IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 0, 255));
            canvas.Box(kLeft - 12, y - 20, kLeft + 2, y + 20, kSelected, IM_COL32(0x90, 0x80, 0, 255));
            canvas.Triangle(kLeft + 2, y - 20, kLeft + 12, y, kLeft + 2, y + 20, kSelected);
        }
        canvas.Text(kLeft + 20, y, 24, selected ? kSelected : kText, view.words.names[index]);
        const std::string text = view.words.values[index][value];
        const float right = kRight - 42;
        canvas.Text(right, y, 24, selected ? kSelected : value != s.def ? kChanged : kText, text, 1);
        if (selected) {
            const float left = right - canvas.Width(text, 24) - 14;
            canvas.Triangle(left, y - 9, left - 12, y, left, y + 9, kWhite);
            canvas.Triangle(right + 14, y - 9, right + 26, y, right + 14, y + 9, kWhite);
        }
    }
    if (menu.Selected() >= rules::kGameSwitches) canvas.Text(kLeft + 20, 535, 18, kChanged, "EXTRA SWITCHES");
    canvas.Text(635, 535, 22, kDim, std::to_string(menu.Page() + 1) + "/" + std::to_string(SwitchMenu::Pages()), 0.5f);

    canvas.Box(-2000, 560, 3280, 2720, IM_COL32(6, 6, 6, 255), IM_COL32(6, 6, 6, 255));  // hides the lobby's own buttons
    canvas.Box(147, 566, 1133, 626, IM_COL32(18, 18, 18, 255), IM_COL32(18, 18, 18, 255));
    const std::string& description = view.words.descriptions[menu.Selected()];
    canvas.Text(156, 582, 20, kText, view.sending ? "Sending the new switches to your friend..." : description, 0, 960);
    const size_t changed = rules::Changed(menu.Rules()).size();
    canvas.Text(1133, 645, 18, changed ? kChanged : kDim, std::to_string(changed) + " changed from the arcade rules", 1);

    if (view.sending) return;
    float x = canvas.Button(168, 684, "B", kRed, "DONE");
    x = canvas.Button(x, 684, "LT", kGrey, "PAGE LEFT");
    x = canvas.Button(x, 684, "RT", kGrey, "PAGE RIGHT");
    canvas.Button(x, 684, "Y", kYellow, menu.AsksReset() ? "PRESS AGAIN TO RESET ALL" : "RESET ALL", menu.AsksReset() ? kSelected : kText);
}

}  // namespace

void Draw(ImDrawList& list, const ImVec2& window, const View& view, const Fonts& fonts)
{
    if ((!view.in_lobby && !view.in_settings) || window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    if (view.menu) return DrawMenu(canvas, view);
    constexpr float kLine = 524;  // between the last players and the lobby's rules
    float x = 172;
    if (view.hint) {
        const std::string text = view.can_open ? "DIP SWITCHES" : "DIP SWITCHES (press " + menu::PromptName("A") + " first, so you're not ready)";
        x = canvas.Button(x, kLine, "RT", view.can_open ? kGrey : IM_COL32(90, 90, 90, 255), text, view.can_open ? kText : kDim);
    }
    if (!view.add_friend.empty()) canvas.Button(x, kLine, "LT", kGrey, view.add_friend);
    if (!view.notice.empty()) canvas.Text(640, 150, 20, kChanged, view.notice, 0.5f);
}

}  // namespace sf3tsoereborn::lobby
