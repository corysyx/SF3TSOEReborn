#include "menu/music_draw.h"

#include <string>

#include <imgui.h>

#include "lobby/canvas.h"
#include "menu/music_choice.h"

namespace sf3tsoereborn::menu {
namespace {

using namespace lobby;

constexpr ImU32 kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255), kBlack = IM_COL32(0, 0, 0, 255);

const char* NameOf(int pack) { return pack == 0 ? "THE GAME'S OWN" : pack == 1 ? "NEW GENERATION" : pack == 2 ? "2ND IMPACT" : "MIXED"; }
const char* About(int pack)
{
    return pack == 1 ? "Music Pack 1: songs from the first Street Fighter III." : pack == 2 ? "Music Pack 2: songs from the second Street Fighter III." : "The song that you picked in the game's own options.";
}

void Panel(Canvas& canvas, float x, float y, float right, float bottom, bool lit)
{
    canvas.Box(x, y, right, bottom, IM_COL32(44, 44, 52, 255), IM_COL32(18, 18, 22, 255));
    canvas.Frame(x, y, right, bottom, lit ? kSelected : IM_COL32(80, 80, 80, 255));
    if (lit) canvas.Box(x, y, x + 8, bottom, kSelected, IM_COL32(0x90, 0x80, 0, 255));
}

void DrawTiles(Canvas& canvas, const MusicMenu& menu)
{
    constexpr float kLeft = 100, kTop = 150, kWide = 258, kHigh = 108, kStepX = 274, kStepY = 121;
    const auto& tiles = menu.Tiles();
    for (int i = 0; i < int(tiles.size()); ++i) {
        const float x = kLeft + kStepX * float(i % MusicMenu::kColumns), y = kTop + kStepY * float(i / MusicMenu::kColumns);
        const bool lit = i == menu.At();
        const int pack = menu.InUse(tiles[size_t(i)]);
        Panel(canvas, x, y, x + kWide, y + kHigh, lit);
        canvas.Text(x + 24, y + 38, 23, lit ? kSelected : kText, tiles[size_t(i)].name);
        canvas.Text(x + 24, y + 74, 17, pack ? kChanged : kDim, NameOf(pack));
    }
}

void DrawSongs(Canvas& canvas, const MusicMenu& menu)
{
    constexpr float kLeft = 300, kRight = 980, kTop = 220, kHigh = 92, kStep = 106;
    const auto& tile = menu.Tiles()[size_t(menu.At())];
    canvas.Text(640, 176, 28, kText, tile.name, 0.5f);
    for (int row = 0; row < int(tile.packs.size()); ++row) {
        const float y = kTop + kStep * float(row);
        const int pack = tile.packs[size_t(row)];
        const bool lit = row == menu.Row();
        Panel(canvas, kLeft, y, kRight, y + kHigh, lit);
        canvas.Text(kLeft + 30, y + 32, 25, lit ? kSelected : kText, NameOf(pack));
        canvas.Text(kLeft + 30, y + 66, 17, kDim, About(pack));
        if (row == menu.Playing()) canvas.Triangle(kRight - 34, y + 22, kRight - 18, y + 31, kRight - 34, y + 40, kChanged);
        if (menu.InUse(tile) == pack) canvas.Text(kRight - 48, y + 32, 18, kChanged, "IN USE", 1);
    }
    if (tile.places.size() > 2) canvas.Text(640, kTop + kStep * float(tile.packs.size()) + 20, 17, kDim, "For every stage and menu that the pack has a song for. The others get the game's own.", 0.5f);
}

}  // namespace

void DrawMusicMenu(ImDrawList& list, const ImVec2& window, const MusicMenu& menu, const Fonts& fonts)
{
    if (window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(10, 10, 12, 255), kBlack);
    canvas.Text(100, 86, 40, kWhite, "MUSIC PACKS");
    canvas.Box(100, 116, 1180, 118, IM_COL32(90, 90, 90, 255), IM_COL32(90, 90, 90, 255));
    if (menu.Tiles().empty()) {
        canvas.Text(640, 330, 26, kText, "NO MUSIC PACKS YET", 0.5f);
        canvas.Text(640, 372, 19, kDim, "Add your own with DLC CONTENT, then start the game again.", 0.5f);
        canvas.Button(100, 672, "B", kRed, "BACK");
        return;
    }
    if (!menu.InList()) {
        DrawTiles(canvas, menu);
        const float x = canvas.Button(100, 672, "A", kGreen, "CHOOSE");
        canvas.Button(x, 672, "B", kRed, "BACK");
        return;
    }
    DrawSongs(canvas, menu);
    float x = canvas.Button(100, 672, "A", kGreen, "USE THIS");
    x = canvas.Button(x, 672, "X", kBlue, menu.Playing() == menu.Row() ? "STOP" : "LISTEN");
    canvas.Button(x, 672, "B", kRed, "BACK");
}

}  // namespace sf3tsoereborn::menu
