// What Content > Music Packs looks like, in the look of the game's own screens.
#pragma once

struct ImDrawList;
struct ImVec2;

namespace sf3tsoereborn::lobby {
struct Fonts;
}

namespace sf3tsoereborn::menu {

class MusicMenu;
void DrawMusicMenu(ImDrawList& list, const ImVec2& window, const MusicMenu& menu, const lobby::Fonts& fonts, double seconds);

}  // namespace sf3tsoereborn::menu
