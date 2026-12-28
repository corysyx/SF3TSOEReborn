// Draws the colour menu, in the look of the game's own screens.
#pragma once

struct ImDrawList;
struct ImVec2;

namespace sf3tsoereborn::lobby { struct Fonts; }

namespace sf3tsoereborn::colours {

class Editor;
void Draw(ImDrawList& list, const ImVec2& window, const Editor& editor, const lobby::Fonts& fonts, double seconds);

}  // namespace sf3tsoereborn::colours
