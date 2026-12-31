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
constexpr float kTop = 146, kBottom = 642, kSide = 730, kMiddle = (kSide + kRight) / 2;  // the places, and the panel next to them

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
    if (entry.like >= 0 && !menu.Changed(entry)) return "The same as Akuma's";
    if (list.empty()) return entry.old.empty() ? "" : "Mexico's song";  // an old stage without the pack of its game
    if (list.size() > 1) return std::to_string(list.size()) + " SONGS";
    const bool own = entry.places.empty() && entry.like < 0 ? entry.normal == list[0] : menu.Own(entry, list[0]);
    return own ? "Its own song" : menu.NameOf(list[0]);
}

std::string Capitals(std::string text)
{
    for (char& c : text)
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    return text;
}

// In the middle of the panel, smaller when it's too long for it
void Middle(Canvas& canvas, float y, float size, ImU32 colour, const std::string& text, float room)
{
    canvas.Text(kMiddle, y, size * std::min(1.0f, room / std::max(1.0f, canvas.Width(text, size))), colour, text, 0.5f);
}

// The song of the place that the cursor is on
void DrawHere(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kIn = kSide + 20, kRoom = kRight - kSide - 40;
    canvas.Box(kSide, kTop, kRight, kBottom, IM_COL32(30, 30, 36, 255), IM_COL32(14, 14, 18, 255));
    canvas.Frame(kSide, kTop, kRight, kBottom, IM_COL32(80, 80, 80, 255));
    const auto& entry = menu.Here();
    if (entry.Everything()) {
        const int set = std::max(menu.SetInUse(), 0);
        canvas.Text(kIn, 174, 17, kDim, "PLAYS EVERYWHERE");
        Middle(canvas, 226, 30, kWhite, set ? SetName(set) : "MIXED", kRoom);
        Middle(canvas, 256, 17, set ? kSetColours[set] : kDim, set ? kAbout[set] : "Not all from one set", kRoom);
        canvas.Text(kIn, 340, 17, kText, "One set for all of 3rd Strike's stages, the character select and the main menu. The old stages keep their own songs.", 0, kRoom);
        canvas.Text(canvas.Badge(kIn, 528, "A", kGreen), 528, 17, kText, "shows the sets.");
        canvas.Text(kIn, 610, 16, kDim, "Only you hear this. It's saved straight away.");
        return;
    }

    const SongList used = menu.InUse(entry), versions = menu.Versions(entry);
    const int count = int(versions.size());
    const int at = used.size() == 1 ? int(std::ranges::find(versions, used[0]) - versions.begin()) : count;
    const std::string heading = "PLAYS IN " + entry.name;
    canvas.Text(kIn, 174, 17 * std::min(1.0f, kRoom / canvas.Width(heading, 17)), kDim, heading);
    if (used.empty()) {
        if (!entry.old.empty()) Middle(canvas, 226, 30, kWhite, "MEXICO'S SONG", kRoom - 60);
        if (!entry.old.empty()) Middle(canvas, 256, 17, kDim, "Its own needs the music pack of its game", kRoom - 60);
    } else if (used.size() > 1) {
        constexpr size_t kListed = 3;
        Middle(canvas, 226, 30, kWhite, std::to_string(used.size()) + " SONGS", kRoom - 60);
        Middle(canvas, 256, 17, kDim, "Another one each match", kRoom - 60);
        for (size_t i = 0; i < std::min(used.size(), kListed); ++i) {
            const bool more = i == kListed - 1 && used.size() > kListed;
            Middle(canvas, 290 + 22 * float(i), 16, menu.Playing() == used[i] && !more ? kChanged : kText, more ? "and " + std::to_string(used.size() - i) + " more" : menu.NameOf(used[i]) + ", " + kSetTabs[used[i].set], kRoom);
        }
    } else {
        // An old stage's own song has the stage's name: the packs have no titles.
        const bool stages = entry.places.empty() && entry.normal == used[0];
        Middle(canvas, 226, 30, kWhite, stages ? entry.name : Capitals(menu.TitleOf(used[0])), kRoom - 60);
        Middle(canvas, 256, 17, kSetColours[used[0].set], SetName(used[0].set), kRoom - 60);
        const std::string name = menu.NameOf(used[0]);
        const bool part = !entry.places.empty() && used[0].from == entry.places[0];
        if (at == count && used[0].set <= kSongSets)
            Middle(canvas, 316, 16, kDim, part ? "Only one of its two songs" : menu.TitleOf(used[0]) != name ? "From " + name : "Another stage's song", kRoom);
    }
    if (at < count) {
        const float left = kMiddle - 13 * float(count) + 5;
        for (int i = 0; i < count; ++i) {
            const ImU32 colour = i == at ? kSelected : IM_COL32(80, 80, 86, 255);
            canvas.Box(left + 26 * float(i), 286, left + 26 * float(i) + 16, 292, colour, colour);
        }
        Middle(canvas, 316, 16, kDim, count > 1 ? "Version " + std::to_string(at + 1) + " of " + std::to_string(count) : "The only version", kRoom);
    }
    const bool sides = count > 1 || (count == 1 && at == count);
    if (sides) {
        canvas.Triangle(kIn + 2, 238, kIn + 11, 231, kIn + 11, 245, kSelected);
        canvas.Triangle(kRight - 21, 238, kRight - 30, 245, kRight - 30, 231, kSelected);
    }
    for (int bar = 0; bar < 17; ++bar) {
        const float high = menu.Playing() ? 6 + 22 * float(1 + std::sin(seconds * (4.3 + 1.1 * (bar * 5 % 7)) + bar * 1.7)) : 3, x = kMiddle - 133 + 16 * float(bar);
        const ImU32 colour = menu.Playing() ? kChanged : IM_COL32(60, 60, 66, 255);
        canvas.Box(x, 410 - high, x + 10, 410, colour, colour);
    }
    if (menu.Playing()) Middle(canvas, 436, 16, kDim, "PLAYING NOW", kRoom);
    if (const size_t songs = menu.Replacing()) {
        canvas.Text(canvas.Arrows(kIn, 494, true), 494, 18, kSelected, "PRESS AGAIN: REPLACES YOUR " + (songs > 1 ? std::to_string(songs) + " SONGS" : "SONG"));
        canvas.Text(kIn, 528, 17, kText, "Nothing has changed yet.");
    } else {
        canvas.Text(kIn, 494, 17, kText, sides && (at < count || used.empty()) ? "Left and right change the version." : sides ? "Left and right go back to its own song." : "There's no other version of it here.");
        canvas.Text(canvas.Badge(kIn, 528, "A", kGreen), 528, 17, kText, "opens every other song.");
    }
    canvas.Text(kIn, 588, 16, kDim, "Only you hear this. Your opponent keeps their own.");
    canvas.Text(kIn, 610, 16, kDim, "It's saved straight away.");
}

void DrawPlaces(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kHigh = 46, kStep = 50, kEnd = 700;
    const auto& groups = menu.Groups();
    Tabs(canvas, 112, [&](int i) { return groups[size_t(i)].name; }, int(groups.size()), menu.InGroup());
    const auto& entries = groups[size_t(menu.InGroup())].entries;
    const int count = int(entries.size()), first = menu.First(), end = std::min(count, first + MusicMenu::kRows);
    for (int i = first; i < end; ++i) {
        const auto& entry = entries[size_t(i)];
        const float y = kTop + kStep * float(i - first);
        const bool at = i == menu.At(), everything = entry.Everything();
        Panel(canvas, kLeft, y, kEnd, y + kHigh, at);
        const bool who = !entry.who.empty();
        canvas.Text(kLeft + 22, y + (who ? 16 : 23), 19, at ? kSelected : kText, entry.name);
        if (who) canvas.Text(kLeft + 22, y + 35, 14, kDim, entry.who);
        const auto used = everything ? SongList{} : menu.InUse(entry);
        const int set = everything ? std::max(menu.SetInUse(), 0) : used.size() == 1 ? used[0].set : 0;
        canvas.Text(kEnd - 30, y + 23, 17, used.size() > 1 || menu.Changed(entry) ? kChanged : kText, everything ? SetName(set) : InUse(menu, entry, used), 1);
        const ImU32 colour = used.size() > 1 ? kWhite : kSetColours[set];
        canvas.Box(kEnd - 18, y + 8, kEnd - 10, y + 38, colour, colour);
    }
    const float x = (kLeft + kEnd) / 2;
    if (first > 0) canvas.Triangle(x - 8, kTop - 4, x, kTop - 11, x + 8, kTop - 4, kDim);
    if (end < count) canvas.Triangle(x - 8, kBottom + 8, x + 8, kBottom + 8, x, kBottom + 15, kDim);
    DrawHere(canvas, menu, seconds);
}

void DrawSongs(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr int kShown = 13;
    constexpr float kHigh = 34, kStep = 38, kEnd = 800, kSide = 830;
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
    constexpr float kHigh = 84, kStep = 94, kEnd = 800;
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
        DrawPlaces(canvas, menu, seconds);
        const bool everything = menu.Here().Everything();
        x = canvas.Button(x, kButtons, "A", kGreen, everything ? "CHOOSE A SET" : "ALL SONGS");
        if (!everything && !menu.InUse(menu.Here()).empty()) x = canvas.Button(x, kButtons, "X", kBlue, menu.Playing() ? "STOP" : "LISTEN");
        if (menu.Asking()) x = canvas.Button(x, kButtons, "Y", kYellow, everything ? "PRESS AGAIN: ALL PLACES, OLD STAGES TOO" : "PRESS AGAIN: YOUR SONGS HERE GO", kSelected);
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
        x = menu.Asking() ? canvas.Button(x, kButtons, "A", kGreen, "PRESS AGAIN: YOUR SONGS IN SOME PLACES GO", kSelected) : canvas.Button(x, kButtons, "A", kGreen, "USE THIS");
        x = canvas.Button(x, kButtons, "X", kBlue, menu.Playing() && menu.Playing()->set == menu.Set() ? "STOP" : "LISTEN");
    }
    canvas.Button(x, kButtons, "B", kRed, menu.Shown() == Page::kPlaces ? "DONE" : "BACK");
}

}  // namespace sf3tsoereborn::menu
