// Draws the lobby's dip switch menu, in the look of the game's own screens.
#pragma once

struct ImDrawList;
struct ImFont;
struct ImVec2;

namespace sf3tsoereborn::lobby {

struct View;

// The same font made for small and large windows; either may be null.
struct Fonts {
    ImFont* small = nullptr;
    ImFont* large = nullptr;
};
void Draw(ImDrawList& list, const ImVec2& window, const View& view, const Fonts& fonts);

}  // namespace sf3tsoereborn::lobby
