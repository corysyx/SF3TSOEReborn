// What our own menus are drawn with, in the look of the game's own screens. Used by the lobby's switch menu and the colour menu.
#pragma once

#include <algorithm>
#include <cfloat>
#include <string>

#include <imgui.h>

#include "lobby/switch_menu_draw.h"
#include "menu/button_icons.h"

namespace sf3tsoereborn::lobby {

// The game's own colours, from its Flash files.
inline constexpr ImU32 kText = IM_COL32(0xBA, 0xBA, 0xBA, 255), kSelected = IM_COL32(0xDF, 0xC8, 0x00, 255);
inline constexpr ImU32 kDim = IM_COL32(0x80, 0x80, 0x80, 255), kChanged = IM_COL32(0x3D, 0xEE, 0xDB, 255);
inline constexpr ImU32 kWhite = IM_COL32(0xF0, 0xF0, 0xF0, 255);
// The controller's buttons
inline constexpr ImU32 kRed = IM_COL32(205, 45, 40, 255), kYellow = IM_COL32(225, 200, 60, 255), kGrey = IM_COL32(200, 200, 200, 255);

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
    // Dots of a picture: `size` is how big one is. Whole dots of the window, so that no gaps show.
    void Dots(float x, float y, float size, int column, int row, int width, ImU32 colour)
    {
        const ImVec2 from = At(x + size * float(column), y + size * float(row));
        const ImVec2 to = At(x + size * float(column + width), y + size * float(row + 1));
        list_.AddRectFilled({float(int(from.x)), float(int(from.y))}, {float(int(to.x)), float(int(to.y))}, colour);
    }
    void Triangle(float x1, float y1, float x2, float y2, float x3, float y3, ImU32 colour)
    {
        list_.AddTriangleFilled(At(x1, y1), At(x2, y2), At(x3, y3), colour);
    }
    // The same without the shadow, for dark letters on a bright colour
    void Plain(float x, float y, float size, ImU32 colour, const std::string& text, float align = 0)
    {
        list_.AddText(font_, size * scale_, At(x - align * Width(text, size), y - 0.51f * size), colour, text.c_str());
    }
    // One of the controller's buttons, or its key when the keyboard was used last. Gives where words after it can start.
    float Badge(float x, float y, const char* name, ImU32 colour)
    {
        if (menu::KeysShown()) return Key(x, y, menu::KeyName(name), colour);
        const bool trigger = name[1] != '\0';
        const char* const shown = trigger ? menu::ButtonName(name) : name;
        const float width = trigger ? std::max(28.0f, Width(shown, 14) + 12) : 28;
        if (trigger) {
            list_.AddRectFilled(At(x, y - 11), At(x + width, y + 11), colour, 5 * scale_);
            Plain(x + width / 2, y, 14, IM_COL32(30, 30, 30, 255), shown, 0.5f);
        } else if (menu::PlayStationButtons()) {
            Shape(x + 14, y, name[0]);
        } else {
            list_.AddCircleFilled(At(x + 14, y), 13 * scale_, colour);
            Plain(x + 14, y, 17, IM_COL32(20, 20, 20, 255), name, 0.5f);
        }
        return x + width + 8;
    }
    // A button, then what it does. Gives where the next one can start.
    float Button(float x, float y, const char* name, ImU32 colour, const std::string& what, ImU32 text = kText)
    {
        const float words = Badge(x, y, name, colour);
        Text(words, y, 18, text, what);
        return words + Width(what, 18) + 26;
    }
    // The d-pad, or only left and right. Gives where words after it can start.
    float Arrows(float x, float y, bool only_sides)
    {
        if (only_sides) {
            Triangle(x, y, x + 11, y - 8, x + 11, y + 8, kGrey);
            Triangle(x + 28, y, x + 17, y + 8, x + 17, y - 8, kGrey);
        } else {
            list_.AddRectFilled(At(x, y - 5), At(x + 28, y + 5), kGrey, 2 * scale_);
            list_.AddRectFilled(At(x + 9, y - 14), At(x + 19, y + 14), kGrey, 2 * scale_);
        }
        return x + 38;
    }

private:
    // The PlayStation button in the place of an Xbox one
    void Shape(float x, float y, char xbox)
    {
        list_.AddCircleFilled(At(x, y), 13 * scale_, IM_COL32(28, 28, 32, 255));
        list_.AddCircle(At(x, y), 13 * scale_, IM_COL32(120, 120, 125, 255), 0, scale_);
        const float thick = 2.2f * scale_;
        if (xbox == 'A') {
            list_.AddLine(At(x - 5.5f, y - 5.5f), At(x + 5.5f, y + 5.5f), IM_COL32(130, 170, 235, 255), thick);
            list_.AddLine(At(x - 5.5f, y + 5.5f), At(x + 5.5f, y - 5.5f), IM_COL32(130, 170, 235, 255), thick);
        } else if (xbox == 'B') {
            list_.AddCircle(At(x, y), 6.5f * scale_, IM_COL32(240, 90, 90, 255), 0, thick);
        } else if (xbox == 'X') {
            list_.AddRect(At(x - 6, y - 6), At(x + 6, y + 6), IM_COL32(225, 145, 205, 255), 0, 0, thick);
        } else {
            list_.AddTriangle(At(x, y - 7.5f), At(x + 7, y + 4.5f), At(x - 7, y + 4.5f), IM_COL32(70, 205, 165, 255), thick);
        }
    }
    // A key of the keyboard, as wide as its name needs. Grey for a button whose colour says that it does nothing now.
    float Key(float x, float y, const std::string& name, ImU32 button)
    {
        const bool off = std::max({button & 255, button >> 8 & 255, button >> 16 & 255}) < 100;
        const float width = std::max(28.0f, Width(name, 15) + 14);
        list_.AddRectFilled(At(x, y - 13), At(x + width, y + 14), off ? IM_COL32(60, 60, 60, 255) : IM_COL32(150, 150, 150, 255), 5 * scale_);
        list_.AddRectFilled(At(x, y - 13), At(x + width, y + 11), off ? IM_COL32(100, 100, 100, 255) : IM_COL32(245, 245, 245, 255), 5 * scale_);
        Plain(x + width / 2, y - 1, 15, IM_COL32(25, 25, 25, 255), name, 0.5f);
        return x + width + 8;
    }
    ImDrawList& list_;
    float scale_, left_, top_;
    ImFont* font_;
};

}  // namespace sf3tsoereborn::lobby
