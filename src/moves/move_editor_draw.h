// Draws Move Edit, in the look of the game's own screens.
#pragma once

#include <functional>

#include "colours/colour_editor.h"

struct ImDrawList;
struct ImVec2;

namespace sf3tsoereborn::lobby { struct Fonts; }

namespace sf3tsoereborn::moves {

class MoveEditor;
// Picture `number` of the fighter that the menu is on, or none; the colours that he wears; his way to stand.
struct Drawn {
    std::function<const colours::Picture*(int number)> picture;
    colours::Palette colours{};
    int stands = 1;
};
void Draw(ImDrawList& list, const ImVec2& window, const MoveEditor& editor, const Drawn& drawn, const lobby::Fonts& fonts, double seconds);

}  // namespace sf3tsoereborn::moves
