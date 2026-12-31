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

constexpr ImU32 kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255), kBlack = IM_COL32(0, 0, 0, 255);
constexpr ImU32 kSetColours[] = {kDim, IM_COL32(232, 120, 60, 255), IM_COL32(214, 70, 110, 255), IM_COL32(223, 200, 0, 255), IM_COL32(61, 238, 219, 255), IM_COL32(130, 165, 245, 255), IM_COL32(170, 200, 110, 255)};
constexpr const char* kAbout[] = {"", "The first game, 1997", "The second game, 1997", "As in the arcade, 1999", "As on the Dreamcast", "The 2011 remixes"};
constexpr const char* kSetTabs[] = {"", "NEW GENERATION", "2ND IMPACT", "ARCADE", "ARRANGED", "ONLINE EDITION", "OTHER MUSIC"};
constexpr float kLeft = 70, kRight = 1210, kButtons = 682;

void Panel(Canvas& canvas, float x, float y, float right, float bottom, bool lit)
{
    canvas.Box(x, y, right, bottom, IM_COL32(44, 44, 52, 255), IM_COL32(18, 18, 22, 255));
    canvas.Frame(x, y, right, bottom, lit ? kSelected : IM_COL32(80, 80, 80, 255));
    if (lit) canvas.Box(x, y, x + 8, bottom, kSelected, IM_COL32(0x90, 0x80, 0, 255));
}

void Bars(Canvas& canvas, float right, float bottom, double seconds)
{
    for (int bar = 0; bar < 7; ++bar) {
        const float high = 6 + 8 * float(1 + std::sin(seconds * (5.1 + 1.3 * (bar * 3 % 7)) + bar));
        canvas.Box(right - 56 + 8 * float(bar), bottom - high, right - 51 + 8 * float(bar), bottom, kChanged, kChanged);
    }
}

// The groups side by side, with the buttons that turn them
template <typename Names>
void Tabs(Canvas& canvas, float y, const Names& names, int count, int at)
{
    float x = canvas.Badge(kLeft, y, "LB", kGrey) + 6;
    for (int i = 0; i < count; ++i) {
        const std::string name = names(i);
        const float wide = canvas.Width(name, 18) + 28;
        if (i == at) canvas.Box(x, y - 17, x + wide, y + 17, kSelected, IM_COL32(0xA8, 0x96, 0, 255));
        if (i == at) canvas.Plain(x + 14, y, 18, IM_COL32(20, 20, 20, 255), name);
        else canvas.Text(x + 14, y, 18, kText, name);
        x += wide + 4;
    }
    canvas.Badge(x + 6, y, "RB", kGrey);
}

// What plays there, in short
std::string InUse(const MusicMenu& menu, const MusicMenu::Entry& entry, const SongList& list)
{
    if (entry.like >= 0 && !menu.Changed(entry)) return "THE SAME AS AKUMA'S";
    if (list.empty()) return "Mexico's song";  // an old stage without the pack of its game
    if (list.size() > 1) return "PLAYLIST: " + std::to_string(list.size()) + " SONGS";
    const bool own = entry.places.empty() ? entry.normal == list[0] : list[0].set <= kSongSets && list[0].from == entry.places[0] && !list[0].part;
    return own ? "ITS OWN SONG" : menu.NameOf(list[0]);
}

void DrawPlaces(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kTop = 146, kHigh = 52, kStep = 56, kWide = 562;
    const auto& groups = menu.Groups();
    Tabs(canvas, 112, [&](int i) { return groups[size_t(i)].name; }, int(groups.size()), menu.InGroup());
    const auto& entries = groups[size_t(menu.InGroup())].entries;
    for (int i = 0; i < int(entries.size()); ++i) {
        const auto& entry = entries[size_t(i)];
        const float x = kLeft + float(i / MusicMenu::kRows) * (kRight - kLeft - kWide), y = kTop + kStep * float(i % MusicMenu::kRows), right = x + kWide;
        const bool at = i == menu.At(), everything = entry.places.size() > 2;
        Panel(canvas, x, y, right, y + kHigh, at);
        canvas.Text(x + 22, y + 17, 20, at ? kSelected : kText, entry.name);
        canvas.Text(x + 22, y + 38, 15, kDim, entry.who);
        const auto used = everything ? SongList{} : menu.InUse(entry);
        const int set = everything ? std::max(menu.SetInUse(), 0) : used.size() == 1 ? used[0].set : 0;
        const bool list = used.size() > 1;
        if (at && menu.Playing()) Bars(canvas, right - 40 - canvas.Width(InUse(menu, entry, used), 17) - 14, y + 27, seconds);
        canvas.Text(right - 30, y + 17, 17, list || menu.Changed(entry) ? kChanged : kText, everything ? SetName(set) : InUse(menu, entry, used), 1);
        if (!everything && !list) canvas.Text(right - 30, y + 38, 14, kDim, set ? SetName(set) : "Its own needs the music pack", 1);
        if (list) canvas.Text(right - 30, y + 38, 14, kDim, "One each match", 1);
        const ImU32 colour = list ? kWhite : kSetColours[set];
        canvas.Box(right - 18, y + 9, right - 10, y + 43, colour, colour);
    }
}

void DrawSongs(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr int kShown = 13;
    constexpr float kTop = 146, kHigh = 34, kStep = 38, kEnd = 800, kSide = 830;
    constexpr auto kOrder = MusicMenu::kSetOrder;
    Tabs(canvas, 112, [&](int i) { return std::string(kSetTabs[kOrder[size_t(i)]]); }, int(kOrder.size()), int(std::ranges::find(kOrder, menu.Set()) - kOrder.begin()));

    const auto used = menu.InUse(menu.Here());
    const auto normal = menu.Normal(menu.Here());
    const auto& rows = menu.Rows();
    const int count = int(rows.size()), first = std::clamp(menu.Row() - kShown / 2, 0, std::max(0, count - kShown));
    if (rows.empty()) {
        const bool pack = menu.Set() == kNewGeneration || menu.Set() == kSecondImpact;
        canvas.Text(kLeft + 4, 170, 20, kText, pack ? "These songs are in " + std::string(menu.Set() == kNewGeneration ? "Music Pack 1." : "Music Pack 2.") : "Their files aren't there.");
        if (pack) canvas.Text(kLeft + 4, 200, 17, kDim, "If you own it, add it on the main menu: Content, DLC Content.");
    }
    for (int i = first; i < std::min(count, first + kShown); ++i) {
        const SongRow& row = rows[size_t(i)];
        const float y = kTop + kStep * float(i - first), middle = y + kHigh / 2;
        const bool at = i == menu.Row(), ticked = std::ranges::find(used, row.ref) != used.end();
        Panel(canvas, kLeft, y, kEnd, y + kHigh, at);
        canvas.Frame(kLeft + 20, middle - 9, kLeft + 38, middle + 9, ticked ? kChanged : kDim);
        if (ticked) canvas.Box(kLeft + 24, middle - 5, kLeft + 34, middle + 5, kChanged, kChanged);
        canvas.Text(kLeft + 54, middle, 19, at ? kSelected : ticked ? kChanged : kText, row.name);
        canvas.Text(kLeft + 330, middle, 16, kDim, row.about);
        if (menu.Playing() == row.ref) Bars(canvas, kEnd - 16, y + kHigh - 5, seconds);
        else if (normal == row.ref) canvas.Text(kEnd - 16, middle, 15, kDim, "NORMAL", 1);
    }
    const float x = (kLeft + kEnd) / 2, end = kTop + kStep * kShown;
    if (first > 0) canvas.Triangle(x - 8, kTop - 4, x, kTop - 11, x + 8, kTop - 4, kDim);
    if (first + kShown < count) canvas.Triangle(x - 8, end + 1, x + 8, end + 1, x, end + 8, kDim);

    canvas.Box(kSide, kTop, kRight, kTop + kStep * kShown - 4, IM_COL32(30, 30, 36, 255), IM_COL32(14, 14, 18, 255));
    canvas.Frame(kSide, kTop, kRight, kTop + kStep * kShown - 4, IM_COL32(80, 80, 80, 255));
    canvas.Text(kSide + 20, kTop + 26, 20, kWhite, used.size() > 1 ? "PLAYLIST" : "PLAYS HERE");
    if (used.size() > 1) canvas.Text(kRight - 20, kTop + 26, 17, kChanged, std::to_string(used.size()) + " SONGS", 1);
    constexpr size_t kListed = 8;
    float y = kTop + 64;
    for (size_t i = 0; i < used.size() && i < (used.size() > kListed ? kListed - 1 : kListed); ++i, y += 44) {
        canvas.Box(kSide + 20, y - 13, kSide + 26, y + 21, kSetColours[used[i].set], kSetColours[used[i].set]);
        canvas.Text(kSide + 38, y - 4, 18, kText, menu.NameOf(used[i]));
        canvas.Text(kSide + 38, y + 15, 14, kDim, SetName(used[i].set));
    }
    if (used.size() > kListed) canvas.Text(kSide + 38, y + 4, 17, kText, "and " + std::to_string(used.size() - kListed + 1) + " more");
    if (used.empty()) canvas.Text(kSide + 20, y, 17, kText, "Mexico's song");
    const float words = kTop + kStep * kShown - 62;
    canvas.Text(kSide + 20, words, 16, kDim, used.size() > 1 ? "Another one each match, in any order." : "Want more than one? Go to a song");
    if (used.size() > 1) canvas.Text(kSide + 20, words + 24, 16, kDim, "Never in the middle of a match.");
    else canvas.Text(canvas.Badge(canvas.Width("and press ", 16) + kSide + 20, words + 26, "Y", kYellow), words + 26, 16, kDim, "to add it.");
    if (used.size() < 2) canvas.Text(kSide + 20, words + 26, 16, kDim, "and press");
}

void DrawSets(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kTop = 146, kHigh = 84, kStep = 94, kEnd = 800;
    for (int set = 1; set <= kSongSets; ++set) {
        const float y = kTop + kStep * float(set - 1);
        const bool lit = set == menu.Set(), has = menu.HasSet(set), pack = set == kNewGeneration || set == kSecondImpact;
        const ImU32 own = has ? kSetColours[set] : IM_COL32(60, 60, 60, 255);
        Panel(canvas, kLeft, y, kEnd, y + kHigh, lit);
        canvas.Box(kLeft + 24, y + 18, kLeft + 34, y + 66, own, own);
        canvas.Text(kLeft + 52, y + 30, 24, !has ? kDim : lit ? kSelected : kText, SetName(set));
        canvas.Text(kLeft + 52, y + 60, 16, kDim, has ? kAbout[set] : !pack ? "Its files aren't there" : set == kNewGeneration ? "Needs Music Pack 1. Add it with DLC Content" : "Needs Music Pack 2. Add it with DLC Content");
        if (menu.SetInUse() == set) canvas.Text(kEnd - 24, y + 30, 17, kChanged, "IN USE", 1);
        if (menu.Playing() && menu.Playing()->set == set) Bars(canvas, kEnd - 24, y + 74, seconds);
    }
    canvas.Text(830, 176, 17, kDim, "For all stages of 3rd Strike, the character select and the main menu. A place that it has no song for keeps its own, and so do the old stages.", 0, 370);
}

}  // namespace

void DrawMusicMenu(ImDrawList& list, const ImVec2& window, const MusicMenu& menu, const Fonts& fonts, double seconds)
{
    if (window.x < 1 || window.y < 1) return;
    using Page = MusicMenu::Page;
    Canvas canvas(list, window, fonts);
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(10, 10, 12, 255), kBlack);
    canvas.Text(kLeft, 56, 38, kWhite, menu.Shown() == Page::kPlaces ? "MUSIC" : "MUSIC: " + menu.Here().name);
    float x = kLeft;
    if (menu.Shown() == Page::kPlaces) {
        canvas.Text(kRight, 58, 18, kDim, "Only you hear these. Your opponent keeps their own.", 1);
        DrawPlaces(canvas, menu, seconds);
        const bool everything = menu.Here().places.size() > 2;
        x = canvas.Button(x, kButtons, "A", kGreen, everything ? "CHOOSE" : "CHOOSE SONGS");
        if (!everything && !menu.InUse(menu.Here()).empty()) x = canvas.Button(x, kButtons, "X", kBlue, menu.Playing() ? "STOP" : "LISTEN");
        if (menu.Asking()) x = canvas.Button(x, kButtons, "Y", kYellow, "PRESS AGAIN: ALL PLACES, OLD STAGES TOO", kSelected);
        else if (menu.Changed(menu.Here())) x = canvas.Button(x, kButtons, "Y", kYellow, everything ? "ALL BACK TO NORMAL" : "BACK TO NORMAL");
    } else if (menu.Shown() == Page::kSongs) {
        DrawSongs(canvas, menu, seconds);
        const auto used = menu.InUse(menu.Here());
        if (!menu.Rows().empty()) {
            const SongRef ref = menu.Rows()[size_t(menu.Row())].ref;
            const bool ticked = std::ranges::find(used, ref) != used.end();
            x = canvas.Button(x, kButtons, "A", kGreen, "PLAY ONLY THIS");
            if (!ticked || used.size() > 1) x = canvas.Button(x, kButtons, "Y", kYellow, ticked ? "TAKE OUT" : "ADD TO PLAYLIST");
            x = canvas.Button(x, kButtons, "X", kBlue, menu.Playing() == ref ? "STOP" : "LISTEN");
        }
    } else {
        DrawSets(canvas, menu, seconds);
        x = canvas.Button(x, kButtons, "A", kGreen, "USE THIS");
        x = canvas.Button(x, kButtons, "X", kBlue, menu.Playing() && menu.Playing()->set == menu.Set() ? "STOP" : "LISTEN");
    }
    canvas.Button(x, kButtons, "B", kRed, "BACK");
}

}  // namespace sf3tsoereborn::menu
