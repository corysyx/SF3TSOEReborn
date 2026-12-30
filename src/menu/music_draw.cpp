#include "menu/music_draw.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <imgui.h>

#include "lobby/canvas.h"
#include "menu/music_choice.h"

namespace sf3tsoereborn::menu {
namespace {

using namespace lobby;

constexpr ImU32 kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255), kBlack = IM_COL32(0, 0, 0, 255), kFaint = IM_COL32(95, 95, 95, 255);
constexpr ImU32 kSetColours[] = {kDim, IM_COL32(232, 120, 60, 255), IM_COL32(214, 70, 110, 255), IM_COL32(223, 200, 0, 255), IM_COL32(61, 238, 219, 255), IM_COL32(130, 165, 245, 255)};
constexpr const char* kAbout[] = {"", "The first game, 1997", "The second game, 1997", "As in the arcade, 1999", "As on the Dreamcast", "The 2011 remixes"};
constexpr float kLeft = 70, kMiddle = 560, kSongs = 600, kRight = 1210;

void Panel(Canvas& canvas, float x, float y, float right, float bottom, bool lit)
{
    canvas.Box(x, y, right, bottom, IM_COL32(44, 44, 52, 255), IM_COL32(18, 18, 22, 255));
    canvas.Frame(x, y, right, bottom, lit ? kSelected : IM_COL32(80, 80, 80, 255));
    if (lit) canvas.Box(x, y, x + 8, bottom, kSelected, IM_COL32(0x90, 0x80, 0, 255));
}

void DrawPlaces(Canvas& canvas, const MusicMenu& menu)
{
    constexpr int kShown = 13;
    constexpr float kTop = 106, kHigh = 37, kStep = 41;
    const auto& entries = menu.Entries();
    const int count = int(entries.size()), first = std::clamp(menu.At() - kShown / 2, 0, std::max(0, count - kShown));
    for (int i = first; i < std::min(count, first + kShown); ++i) {
        const float y = kTop + kStep * float(i - first);
        const bool at = i == menu.At();
        Panel(canvas, kLeft, y, kMiddle, y + kHigh, at && !menu.InSongs());
        if (at && menu.InSongs()) canvas.Frame(kLeft, y, kMiddle, y + kHigh, kSelected);
        canvas.Text(kLeft + 22, y + 19, 20, at ? kSelected : kText, entries[size_t(i)].name);
        const int used = menu.InUse(i);
        if (used > 0) canvas.Box(kMiddle - 24, y + 12, kMiddle - 14, y + 25, kSetColours[used], kSetColours[used]);
        canvas.Text(kMiddle - 34, y + 19, 15, used > 0 ? kText : kDim, SetName(used), 1);
    }
    const float x = (kLeft + kMiddle) / 2, end = kTop + kStep * kShown;
    if (first > 0) canvas.Triangle(x - 8, kTop - 6, x, kTop - 14, x + 8, kTop - 6, kDim);
    if (first + kShown < count) canvas.Triangle(x - 8, end + 5, x + 8, end + 5, x, end + 13, kDim);
}

void DrawSets(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kTop = 152, kHigh = 84, kStep = 94;
    canvas.Text(kSongs, 124, 26, kWhite, menu.Entries()[size_t(menu.At())].name);
    for (int set = 1; set <= kSongSets; ++set) {
        const float y = kTop + kStep * float(set - 1);
        const bool lit = menu.InSongs() && set == menu.Set(), has = menu.Has(menu.At(), set);
        Panel(canvas, kSongs, y, kRight, y + kHigh, lit);
        const ImU32 own = has ? kSetColours[set] : IM_COL32(60, 60, 60, 255);
        canvas.Box(kSongs + 24, y + 18, kSongs + 34, y + 66, own, own);
        canvas.Text(kSongs + 52, y + 30, 24, !has ? kFaint : lit ? kSelected : kText, SetName(set));
        const bool pack = set == kNewGeneration || set == kSecondImpact;
        canvas.Text(kSongs + 52, y + 60, 16, has ? kDim : kFaint,
                    has ? kAbout[set] : menu.Has(0, set) ? "No song for this one" : pack ? (set == kNewGeneration ? "Needs Music Pack 1. Add it with DLC Content" : "Needs Music Pack 2. Add it with DLC Content") : "Its files aren't there");
        if (menu.InUse(menu.At()) == set) canvas.Text(kRight - 24, y + 30, 17, kChanged, "IN USE", 1);
        if (menu.Playing() != set || menu.PlayingAt() != menu.At()) continue;
        canvas.Text(kRight - 92, y + 60, 15, kChanged, "PLAYING", 1);
        for (int bar = 0; bar < 7; ++bar) {
            const float high = 8 + 11 * float(1 + std::sin(seconds * (5.1 + 1.3 * (bar * 3 % 7)) + bar));
            canvas.Box(kRight - 80 + 8 * float(bar), y + 74 - high, kRight - 75 + 8 * float(bar), y + 74, kChanged, kChanged);
        }
    }
}

}  // namespace

void DrawMusicMenu(ImDrawList& list, const ImVec2& window, const MusicMenu& menu, const Fonts& fonts, double seconds)
{
    if (window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(10, 10, 12, 255), kBlack);
    canvas.Text(kLeft, 56, 38, kWhite, "MUSIC");
    canvas.Text(kRight, 58, 18, kDim, "Only you hear these. Your opponent keeps their own.", 1);
    DrawPlaces(canvas, menu);
    DrawSets(canvas, menu, seconds);
    float x = kLeft;
    if (!menu.InSongs()) {
        x = canvas.Button(x, 682, "A", kGreen, "CHOOSE A SONG");
    } else {
        x = canvas.Button(x, 682, "A", kGreen, "USE THIS");
        x = canvas.Button(x, 682, "X", kBlue, menu.Playing() == menu.Set() ? "STOP" : "LISTEN");
        if (menu.At() == 0) canvas.Text(kRight, 640, 16, kDim, "A stage that it has no song for keeps its own.", 1);
    }
    canvas.Button(x, 682, "B", kRed, "BACK");
}

}  // namespace sf3tsoereborn::menu
