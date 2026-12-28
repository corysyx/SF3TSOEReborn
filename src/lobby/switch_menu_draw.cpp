#include "lobby/switch_menu_draw.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include <imgui.h>

#include "lobby/lobby_rules.h"

namespace sf3tsoereborn::lobby {
namespace {

// The game's own colours, from its Flash files.
constexpr ImU32 kText = IM_COL32(0xBA, 0xBA, 0xBA, 255), kSelected = IM_COL32(0xDF, 0xC8, 0x00, 255);
constexpr ImU32 kDim = IM_COL32(0x80, 0x80, 0x80, 255), kChanged = IM_COL32(0x3D, 0xEE, 0xDB, 255);
constexpr ImU32 kWhite = IM_COL32(0xF0, 0xF0, 0xF0, 255);

// Draws in the game's own measure, 1280 by 720, placed in the middle of the window as the game's picture is.
class Canvas {
public:
    Canvas(ImDrawList& list, const ImVec2& window, const Fonts& fonts)
        : list_(list), scale_(std::min(window.x / 1280.0f, window.y / 720.0f)),
          left_((window.x - 1280.0f * scale_) / 2), top_((window.y - 720.0f * scale_) / 2),
          font_(scale_ > 1.4f && fonts.large ? fonts.large : fonts.normal ? fonts.normal : ImGui::GetFont()) {}

    ImVec2 At(float x, float y) const { return {left_ + x * scale_, top_ + y * scale_}; }
    float Width(const std::string& text, float size) const
    {
        return font_->CalcTextSizeA(size * scale_, FLT_MAX, 0, text.c_str()).x / scale_;
    }
    // `y` is the middle of a line of capitals. `align` 0: x is the left end, 0.5: the middle, 1: the right end.
    void Text(float x, float y, float size, ImU32 colour, const std::string& text, float align = 0, float wrap = 0)
    {
        const ImVec2 at = At(x - align * Width(text, size), y - 0.51f * size);
        const float shadow = std::max(1.0f, 1.5f * scale_);
        const float width = wrap * scale_;
        list_.AddText(font_, size * scale_, {at.x + shadow, at.y + shadow}, IM_COL32(0, 0, 0, 200), text.c_str(), nullptr, width);
        list_.AddText(font_, size * scale_, at, colour, text.c_str(), nullptr, width);
    }
    void Box(float x, float y, float right, float bottom, ImU32 upper, ImU32 lower)
    {
        list_.AddRectFilledMultiColor(At(x, y), At(right, bottom), upper, upper, lower, lower);
    }
    void Frame(float x, float y, float right, float bottom, ImU32 colour)
    {
        list_.AddRect(At(x, y), At(right, bottom), colour, 0, 0, std::max(1.0f, scale_));
    }
    void Triangle(float x1, float y1, float x2, float y2, float x3, float y3, ImU32 colour)
    {
        list_.AddTriangleFilled(At(x1, y1), At(x2, y2), At(x3, y3), colour);
    }
    // One of the controller's buttons, then what it does. Gives where the next one can start.
    float Button(float x, float y, const char* name, ImU32 colour, const std::string& what, ImU32 text = kText)
    {
        const bool trigger = name[1] != '\0';
        if (trigger) {
            list_.AddRectFilled(At(x, y - 11), At(x + 28, y + 11), colour, 5 * scale_);
            Centre(x + 14, y, 14, IM_COL32(30, 30, 30, 255), name);
        } else {
            list_.AddCircleFilled(At(x + 14, y), 13 * scale_, colour);
            Centre(x + 14, y, 17, IM_COL32(20, 20, 20, 255), name);
        }
        Text(x + 36, y, 18, text, what);
        return x + 36 + Width(what, 18) + 26;
    }

private:
    void Centre(float x, float y, float size, ImU32 colour, const char* text)
    {
        list_.AddText(font_, size * scale_, At(x - Width(text, size) / 2, y - 0.51f * size), colour, text);
    }
    ImDrawList& list_;
    float scale_, left_, top_;
    ImFont* font_;
};

constexpr ImU32 kRed = IM_COL32(205, 45, 40, 255), kYellow = IM_COL32(225, 200, 60, 255), kGrey = IM_COL32(200, 200, 200, 255);

void DrawMenu(Canvas& canvas, const View& view)
{
    const SwitchMenu& menu = *view.menu;
    constexpr float kLeft = 332, kRight = 938, kTop = 160, kBottom = 555, kFirst = 199, kStep = 32.3f;
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(0, 0, 0, 205), IM_COL32(0, 0, 0, 205));

    canvas.Text(640, 102, 34, kText, "LOBBY DIP SWITCHES", 0.5f);
    canvas.Text(640, 137, 18, kDim, "For the matches in this lobby. Your saved switches stay as they are.", 0.5f);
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
    canvas.Button(x, 684, "Y", kYellow, "RESET DEFAULT");
}

}  // namespace

void Draw(ImDrawList& list, const ImVec2& window, const View& view, const Fonts& fonts)
{
    if (!view.in_lobby || window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    if (view.menu) return DrawMenu(canvas, view);
    if (view.hint) {
        const std::string text = view.can_open ? "DIP SWITCHES" : "DIP SWITCHES (press A first, so you're not ready)";
        canvas.Button(172, 540, "RT", view.can_open ? kGrey : IM_COL32(90, 90, 90, 255), text, view.can_open ? kText : kDim);
    }
    if (!view.notice.empty()) canvas.Text(640, 150, 20, kChanged, view.notice, 0.5f);
}

}  // namespace sf3tsoereborn::lobby
