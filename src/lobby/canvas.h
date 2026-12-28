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
    // One of the controller's buttons, then what it does. Gives where the next one can start.
    float Button(float x, float y, const char* name, ImU32 colour, const std::string& what, ImU32 text = kText)
    {
        const bool trigger = name[1] != '\0', playstation = menu::PlayStationButtons();
        const char* const shown = trigger ? menu::ButtonName(name) : name;
        const float width = trigger ? std::max(28.0f, Width(shown, 14) + 12) : 28;
        if (trigger) {
            list_.AddRectFilled(At(x, y - 11), At(x + width, y + 11), colour, 5 * scale_);
            Centre(x + width / 2, y, 14, IM_COL32(30, 30, 30, 255), shown);
        } else if (playstation) {
            Shape(x + 14, y, name[0]);
        } else {
            list_.AddCircleFilled(At(x + 14, y), 13 * scale_, colour);
            Centre(x + 14, y, 17, IM_COL32(20, 20, 20, 255), name);
        }
        Text(x + width + 8, y, 18, text, what);
        return x + width + 8 + Width(what, 18) + 26;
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
    void Centre(float x, float y, float size, ImU32 colour, const char* text)
    {
        list_.AddText(font_, size * scale_, At(x - Width(text, size) / 2, y - 0.51f * size), colour, text);
    }
    ImDrawList& list_;
    float scale_, left_, top_;
    ImFont* font_;
};

inline constexpr ImU32 kRed = IM_COL32(205, 45, 40, 255), kYellow = IM_COL32(225, 200, 60, 255), kGrey = IM_COL32(200, 200, 200, 255);

}  // namespace sf3tsoereborn::lobby
