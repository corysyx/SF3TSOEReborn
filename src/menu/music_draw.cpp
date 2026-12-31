#include "menu/music_draw.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <imgui.h>

#include "lobby/canvas.h"
#include "menu/music_choice.h"

namespace sf3tsoereborn::menu {
namespace {

using namespace lobby;

constexpr ImU32 kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255), kBlack = IM_COL32(0, 0, 0, 255);
constexpr ImU32 kSetColours[] = {kDim, IM_COL32(232, 120, 60, 255), IM_COL32(214, 70, 110, 255), IM_COL32(223, 200, 0, 255), IM_COL32(61, 238, 219, 255), IM_COL32(130, 165, 245, 255), IM_COL32(170, 200, 110, 255)};
constexpr const char* kAbout[] = {"", "The first game, 1997", "The second game, 1997", "As in the arcade, 1999", "As on the Dreamcast", "The 2011 remixes"};
constexpr const char* kTabNames[] = {"ALL", "FAVOURITES", "3RD STRIKE", "2ND IMPACT", "NEW GENERATION", "OTHER"};
constexpr const char* kOrderNames[] = {"SHUFFLE", "IN ORDER", "RANDOM", "REPEAT ONE"};
constexpr const char* kShortOrders[] = {"SHUFFLED", "IN ORDER", "RANDOM", "ONLY THE FIRST"};
constexpr ImU32 kHeart = IM_COL32(214, 70, 110, 255);
constexpr float kLeft = 70, kRight = 1210;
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

void SidePanel(Canvas& canvas, float x, float y, float right, float bottom)
{
    canvas.Box(x, y, right, bottom, IM_COL32(30, 30, 36, 255), IM_COL32(14, 14, 18, 255));
    canvas.Frame(x, y, right, bottom, IM_COL32(80, 80, 80, 255));
}

// Smaller when it's too long for its place. `align` as Canvas has it
void Fit(Canvas& canvas, float x, float y, float size, ImU32 colour, const std::string& text, float room, float align = 0)
{
    canvas.Text(x, y, size * std::min(1.0f, room / std::max(1.0f, canvas.Width(text, size))), colour, text, align);
}

void Heart(Canvas& canvas, float x, float y)
{
    constexpr const char* kRows[] = {".##...##.", "####.####", "#########", "#########", ".#######.", "..#####..", "...###...", "....#...."};
    for (int row = 0; row < 8; ++row)
        for (int column = 0; column < 9; ++column)
            if (kRows[row][column] == '#') canvas.Dots(x - 9, y - 8, 2, column, row, 1, kHeart);
}
void Cross(Canvas& canvas, float x, float y)
{
    for (int i = -3; i <= 3; ++i)
        for (const int column : {i, -i}) canvas.Dots(x - 2, y - 1, 2, column, i, 2, kText);
}
void Tick(Canvas& canvas, float x, float y, bool on)
{
    canvas.Frame(x, y - 9, x + 18, y + 9, on ? kChanged : kDim);
    if (on) canvas.Box(x + 4, y - 5, x + 14, y + 5, kChanged, kChanged);
}

// The buttons at the bottom. When the names of the keys are too long for one line there are two.
struct Prompt {
    const char* name;  // "": left and right
    ImU32 colour;
    std::string what;
    ImU32 text = kText;
};
void Prompts(Canvas& canvas, const std::vector<Prompt>& prompts)
{
    const auto wide = [&](const Prompt& prompt) {
        const float badge = !*prompt.name ? 30 : KeysShown() ? std::max(28.0f, canvas.Width(KeyName(prompt.name), 15) + 14)
                            : prompt.name[1] ? std::max(28.0f, canvas.Width(ButtonName(prompt.name), 14) + 12) : 28;
        return badge + 8 + canvas.Width(prompt.what, 18) + 26;
    };
    float all = 0;
    for (const Prompt& prompt : prompts) all += wide(prompt);
    const bool two = all - 26 > kRight - kLeft + 20;
    float x = kLeft, y = two ? 672 : 682;
    for (const Prompt& prompt : prompts) {
        if (two && x > kLeft && x + wide(prompt) - 26 > kRight + 20) x = kLeft, y = 702;
        if (*prompt.name) {
            x = canvas.Button(x, y, prompt.name, prompt.colour, prompt.what, prompt.text);
        } else {
            canvas.Triangle(x, y, x + 9, y - 7, x + 9, y + 7, kGrey);
            canvas.Triangle(x + 28, y, x + 19, y + 7, x + 19, y - 7, kGrey);
            canvas.Text(x + 38, y, 18, prompt.text, prompt.what);
            x += wide(prompt);
        }
    }
}

// What a button does at the top on the right: which view, or how the songs are sorted
void Views(Canvas& canvas, bool advanced)
{
    float x = kRight;
    for (const bool which : {true, false}) {
        const std::string name = which ? "ADVANCED" : "SIMPLE";
        const float wide = canvas.Width(name, 17) + 24;
        x -= wide;
        if (which == advanced) canvas.Box(x, 40, x + wide, 72, IM_COL32(84, 84, 92, 255), IM_COL32(50, 50, 56, 255));
        canvas.Frame(x, 40, x + wide, 72, IM_COL32(80, 80, 80, 255));
        canvas.Text(x + 12, 56, 17, which == advanced ? kWhite : kDim, name);
    }
    const float badge = KeysShown() ? canvas.Width(KeyName("BACK"), 15) + 14 : canvas.Width(ButtonName("BACK"), 14) + 12;
    canvas.Badge(x - std::max(28.0f, badge) - 10, 56, "BACK", kGrey);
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
    if (menu.OrderHere(entry) == Order::kRandom) return "ANY SONG";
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
    Fit(canvas, kMiddle, y, size, colour, text, room, 0.5f);
}

// The song of the place that the cursor is on
void DrawHere(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kIn = kSide + 20, kRoom = kRight - kSide - 40;
    SidePanel(canvas, kSide, kTop, kRight, kBottom);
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
    const Order order = menu.OrderHere(entry);
    const bool any = order == Order::kRandom;
    const int at = any ? count : used.size() == 1 ? int(std::ranges::find(versions, used[0]) - versions.begin()) : count;
    const std::string heading = "PLAYS IN " + entry.name;
    canvas.Text(kIn, 174, 17 * std::min(1.0f, kRoom / canvas.Width(heading, 17)), kDim, heading);
    if (any) {
        Middle(canvas, 226, 30, kWhite, "ANY SONG", kRoom - 60);
        Middle(canvas, 256, 17, kChanged, "Random: a new one each match", kRoom - 60);
        if (const auto next = menu.Upcoming(entry)) Middle(canvas, 300, 16, kText, "Next is " + menu.LabelOf(*next), kRoom);
    } else if (used.empty()) {
        if (!entry.old.empty()) Middle(canvas, 226, 30, kWhite, "MEXICO'S SONG", kRoom - 60);
        if (!entry.old.empty()) Middle(canvas, 256, 17, kDim, "Its own needs the music pack of its game", kRoom - 60);
    } else if (used.size() > 1) {
        constexpr size_t kListed = 3;
        constexpr const char* kSays[] = {"Shuffled: a new one each match", "In order: the next one each match", "", "Repeat one: always the first"};
        Middle(canvas, 226, 30, kWhite, std::to_string(used.size()) + " SONGS", kRoom - 60);
        Middle(canvas, 256, 17, kChanged, kSays[size_t(order)], kRoom - 60);
        for (size_t i = 0; i < std::min(used.size(), kListed); ++i) {
            const bool more = i == kListed - 1 && used.size() > kListed;
            Middle(canvas, 290 + 22 * float(i), 16, menu.Playing() == used[i] && !more ? kChanged : kText, more ? "and " + std::to_string(used.size() - i) + " more" : menu.LabelOf(used[i]), kRoom);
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
    if (menu.Playing()) Middle(canvas, 436, 16, kDim, "PLAYING NOW" + (any || used.size() > 1 ? ": " + menu.LabelOf(*menu.Playing()) : ""), kRoom);
    if (const size_t songs = menu.Replacing()) {
        canvas.Text(canvas.Arrows(kIn, 494, true), 494, 18, kSelected, "PRESS AGAIN: REPLACES YOUR " + (songs > 1 ? std::to_string(songs) + " SONGS" : "SONG"));
        canvas.Text(kIn, 528, 17, kText, "Nothing has changed yet.");
    } else {
        canvas.Text(kIn, 494, 17, kText, sides && (at < count || (used.empty() && !any)) ? "Left and right change the version." : sides ? "Left and right go back to its own song." : "There's no other version of it here.");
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
    const int count = int(entries.size()), first = menu.First(), end = std::min(count, first + menu.Seen());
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
        const bool any = !everything && menu.OrderHere(entry) == Order::kRandom;
        canvas.Text(kEnd - 30, y + 23, 17, used.size() > 1 || menu.Changed(entry) ? kChanged : kText, everything ? SetName(set) : InUse(menu, entry, used), 1);
        const ImU32 colour = used.size() > 1 || any ? kWhite : kSetColours[set];
        canvas.Box(kEnd - 18, y + 8, kEnd - 10, y + 38, colour, colour);
    }
    const float x = (kLeft + kEnd) / 2;
    if (first > 0) canvas.Triangle(x - 8, kTop - 4, x, kTop - 11, x + 8, kTop - 4, kDim);
    if (end < count) canvas.Triangle(x - 8, kBottom + 8, x + 8, kBottom + 8, x, kBottom + 15, kDim);
    DrawHere(canvas, menu, seconds);
}

// A place and what's chosen for it, next to the list of places
void DrawPlace(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kFrom = 370, kIn = kFrom + 20, kEnd = kRight - 20, kPanel = 326;
    const auto& entry = menu.Here();
    if (entry.Everything()) {
        const int set = std::max(menu.SetInUse(), 0);
        canvas.Text(kFrom, 162, 20, kWhite, "EVERYTHING");
        Panel(canvas, kFrom, 184, kRight, 228, false);
        canvas.Text(kFrom + 22, 206, 18, kText, "ONE SET FOR ALL");
        canvas.Text(kEnd, 206, 17, set ? kSetColours[set] : kText, SetName(set), 1);
        canvas.Text(kFrom, 256, 16, kDim, "For all of 3rd Strike's stages, the character select and the main menu. The old stages keep their own songs.", 0, kRight - kFrom);
        canvas.Text(canvas.Badge(kFrom, 312, "A", kGreen), 312, 17, kText, "shows the sets.");
        return;
    }
    const SongList used = menu.InUse(entry);
    const Order order = menu.OrderHere(entry);
    const bool any = order == Order::kRandom, several = used.size() > 1, follows = entry.like >= 0 && !menu.Changed(entry), chosen = menu.Changed(entry);
    const auto normal = menu.Normal(entry), next = menu.Upcoming(entry);

    // "Alex, Ken" are at home there; the character select is nobody's.
    canvas.Text(kFrom, 162, 20, kWhite, entry.name);
    canvas.Text(kRight, 162, 16, kDim, entry.who, 1);
    const auto row = [&](float y, int which, const std::string& name, const std::string& value, bool sides) {
        const bool at = menu.InRows() && menu.AtRow() == which;
        Panel(canvas, kFrom, y, kRight, y + 44, at);
        canvas.Text(kFrom + 22, y + 22, 18, at ? kSelected : kText, name);
        const float end = kRight - (sides ? 40 : 20);
        canvas.Text(end, y + 22, 17, chosen ? kChanged : kText, value, 1);
        if (!sides) return;
        const ImU32 colour = at ? kSelected : kDim;
        const float left = end - canvas.Width(value, 17) - 20;
        canvas.Triangle(kRight - 19, y + 22, kRight - 28, y + 29, kRight - 28, y + 15, colour);
        canvas.Triangle(left, y + 22, left + 9, y + 15, left + 9, y + 29, colour);
    };
    row(184, MusicMenu::kMusicRow, "MUSIC", InUse(menu, entry, used), false);
    row(232, MusicMenu::kOrderRow, "ORDER", several || any ? kOrderNames[size_t(order)] : "ONE SONG", menu.InRandom() != 0);
    constexpr const char* kSays[] = {"SHUFFLE: every song once, in a mixed order, before any comes again. A new song each match.",
                                     "IN ORDER: from the first to the last, then again. A new song each match.",
                                     "RANDOM: any song of the game but the short ones and those you never play. A new song each match.",
                                     "REPEAT ONE: always the first of them, every match."};
    Fit(canvas, kFrom, 300, 16, kDim, several || any ? kSays[size_t(order)] : "ONE SONG: the same each match. For more than one, open MUSIC.", kRight - kFrom);

    SidePanel(canvas, kFrom, kPanel, kRight, 640);
    canvas.Text(kIn, 352, 18, kWhite, "WHAT YOU'LL HEAR");
    if (menu.Playing()) {
        Bars(canvas, kEnd, 360, seconds);
        Fit(canvas, kEnd - 70, 352, 15, kChanged, "Playing now: " + menu.LabelOf(*menu.Playing()), 520, 1);
    } else {
        canvas.Text(kEnd, 352, 15, kDim, "Only you hear this", 1);
    }
    const auto box = [&](float y, const char* number, const std::string& name, const std::string& about, bool plays) {
        canvas.Box(kIn, y, kEnd, y + 58, IM_COL32(54, 54, 62, 255), IM_COL32(34, 34, 40, 255));
        if (plays) canvas.Frame(kIn, y, kEnd, y + 58, kChanged);
        canvas.Text(kIn + 24, y + 29, 24, plays ? kChanged : kDim, number);
        canvas.Text(kIn + 60, y + 20, 18, plays ? kChanged : kDim, name);
        Fit(canvas, kIn + 60, y + 42, 15, kDim, about, 620);
        if (plays) canvas.Text(kEnd - 20, y + 29, 16, kChanged, "PLAYS", 1);
    };
    const std::string then = next ? ", next is " + menu.LabelOf(*next) : "";
    const std::string what = any ? std::to_string(menu.InRandom()) + " songs" + then : several ? std::to_string(used.size()) + " songs" + then : used.empty() ? "" : menu.LabelOf(used[0]);
    const bool yours = chosen && !what.empty();
    box(376, "1", yours && any ? "ANY SONG" : yours && !several ? "YOUR SONG" : "YOUR SONGS", yours ? what : "Nothing chosen", yours);
    if (entry.like >= 0) box(444, "2", "THE SAME AS AKUMA'S", follows ? what : "Whatever his own stage has", !yours);
    else box(444, "2", normal || entry.old.empty() ? "ITS NORMAL SONG" : "MEXICO'S SONG", normal ? menu.LabelOf(*normal) : entry.old.empty() ? "" : "Its own needs the music pack of its game", !yours);

    // The songs themselves, in two columns
    constexpr size_t kListed = 10;
    if (any) {
        canvas.Text(kIn, 530, 16, kDim, several ? "Your " + std::to_string(used.size()) + " songs here stay for when you change the order again." : "Songs you don't want to hear: open MUSIC and mark them as never play.");
    } else if (!several) {
        canvas.Text(kIn, 530, 16, kDim, "Want something else, or more than one? MUSIC has every song.");
    }
    for (size_t i = 0; several && !any && i < std::min(used.size(), kListed); ++i) {
        const float x = i < kListed / 2 ? kIn : kIn + 410, y = 524 + 24 * float(i % (kListed / 2));
        const bool more = i == kListed - 1 && used.size() > kListed, never = order == Order::kShuffle && menu.Never(used[i]);
        const ImU32 colour = more ? kDim : kSetColours[used[i].set];
        canvas.Box(x, y - 8, x + 6, y + 8, colour, colour);
        Fit(canvas, x + 18, y, 15, more || never ? kDim : next == used[i] ? kChanged : kText, more ? "and " + std::to_string(used.size() - i) + " more" : menu.LabelOf(used[i]) + (never ? " (never plays)" : ""), 370);
    }
}

void DrawAdvanced(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kEnd = 340;
    const auto& groups = menu.Groups();
    Tabs(canvas, 112, [&](int i) { return groups[size_t(i)].name; }, int(groups.size()), menu.InGroup());
    const auto& entries = groups[size_t(menu.InGroup())].entries;
    const int count = int(entries.size()), first = menu.First(), end = std::min(count, first + menu.Seen());
    for (int i = first; i < end; ++i) {
        const float y = kTop + 38 * float(i - first);
        const bool at = i == menu.At();
        Panel(canvas, kLeft, y, kEnd, y + 34, at && !menu.InRows());
        if (at && menu.InRows()) {
            canvas.Box(kLeft, y, kEnd, y + 34, IM_COL32(70, 66, 30, 255), IM_COL32(40, 38, 18, 255));
            canvas.Frame(kLeft, y, kEnd, y + 34, IM_COL32(150, 136, 20, 255));
        }
        Fit(canvas, kLeft + 18, y + 17, 17, at ? kSelected : kText, entries[size_t(i)].name, 226);
        if (menu.Changed(entries[size_t(i)])) canvas.Box(kEnd - 18, y + 13, kEnd - 10, y + 21, kChanged, kChanged);
    }
    const float x = (kLeft + kEnd) / 2;
    if (first > 0) canvas.Triangle(x - 8, kTop - 4, x, kTop - 11, x + 8, kTop - 4, kDim);
    if (end < count) canvas.Triangle(x - 8, 642, x + 8, 642, x, 649, kDim);
    DrawPlace(canvas, menu, seconds);
}

std::string Length(int seconds) { return std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60); }

constexpr int kShown = 12;  // songs, or places to copy to
constexpr float kListEnd = 800, kListStep = 41, kListHigh = 37, kAside = 830, kAsideIn = 850, kAsideEnd = 1190, kListBottom = 634;

int DrawArrows(Canvas& canvas, int at, int count)
{
    const int first = std::clamp(at - kShown / 2, 0, std::max(0, count - kShown));
    const float x = (kLeft + kListEnd) / 2;
    if (first > 0) canvas.Triangle(x - 8, kTop - 4, x, kTop - 11, x + 8, kTop - 4, kDim);
    if (first + kShown < count) canvas.Triangle(x - 8, kListBottom + 4, x + 8, kListBottom + 4, x, kListBottom + 11, kDim);
    return first;
}

void Listed(Canvas& canvas, float y, const MusicMenu& menu, const SongList& songs, size_t most)
{
    for (size_t i = 0; i < std::min(songs.size(), most); ++i, y += 26) {
        const bool more = i == most - 1 && songs.size() > most;
        const ImU32 colour = more ? kDim : kSetColours[songs[i].set];
        canvas.Box(kAsideIn, y - 9, kAsideIn + 6, y + 9, colour, colour);
        Fit(canvas, kAsideIn + 18, y, 16, more ? kDim : kText, more ? "and " + std::to_string(songs.size() - i) + " more" : menu.LabelOf(songs[i]), kAsideEnd - kAsideIn - 18);
    }
}

void DrawSongs(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    Tabs(canvas, 112, [&](int i) { return std::string(kTabNames[i]); }, MusicMenu::kTabs, menu.AtTab());
    const auto& entry = menu.Here();
    const auto used = menu.InUse(entry);
    const auto normal = menu.Normal(entry);
    const Order order = menu.OrderHere(entry);
    const bool any = order == Order::kRandom;
    const auto& rows = menu.Rows();
    const int count = int(rows.size()), first = DrawArrows(canvas, menu.RowAt(), count);
    if (rows.empty()) {
        const int pack = menu.AtTab() == MusicMenu::kNew ? 1 : menu.AtTab() == MusicMenu::kSecond ? 2 : 0;
        if (menu.AtTab() == MusicMenu::kFavourites) {
            canvas.Text(kLeft + 4, 170, 20, kText, "You have no favourites yet.");
            canvas.Text(canvas.Badge(kLeft + 4, 204, "LT", kGrey), 204, 17, kDim, "on a song makes it one. All of them are here then.");
        } else {
            canvas.Text(kLeft + 4, 170, 20, kText, pack ? "These songs are in Music Pack " + std::to_string(pack) + "." : "Their files aren't there.");
            if (pack) canvas.Text(kLeft + 4, 200, 17, kDim, "If you own it, add it on the main menu: Content, DLC Content.");
        }
    }
    for (int i = first; i < std::min(count, first + kShown); ++i) {
        const Picked& song = rows[size_t(i)];
        const float y = kTop + kListStep * float(i - first), middle = y + kListHigh / 2;
        const bool at = i == menu.RowAt(), ticked = !any && std::ranges::find(used, song.ref) != used.end(), never = menu.Never(song.ref);
        Panel(canvas, kLeft, y, kListEnd, y + kListHigh, at);
        Tick(canvas, kLeft + 20, middle, ticked);
        Fit(canvas, kLeft + 54, middle, 18, at ? kSelected : never ? kDim : ticked ? kChanged : kText, song.name, 224);
        Fit(canvas, kLeft + 294, middle, 16, kDim, song.from, 156);
        canvas.Text(kLeft + 466, middle, 15, kSetColours[song.ref.set], SetLabel(song.ref.set));
        if (menu.Favourite(song.ref)) Heart(canvas, kLeft + 622, middle);
        if (never) Cross(canvas, kLeft + 622, middle);
        if (menu.Playing() == song.ref) Bars(canvas, kListEnd - 24, y + kListHigh - 7, seconds);
        else if (!song.seconds.empty()) canvas.Text(kListEnd - 34, middle, 16, kDim, Length(song.seconds[0]), 1);
        canvas.Box(kListEnd - 20, y + 8, kListEnd - 12, y + 29, kSetColours[song.ref.set], kSetColours[song.ref.set]);
    }

    SidePanel(canvas, kAside, kTop, kRight, kListBottom);
    constexpr float kRoom = kAsideEnd - kAsideIn;
    if (!rows.empty()) {
        const Picked& song = rows[size_t(menu.RowAt())];
        Fit(canvas, kAsideIn, 176, 24, kWhite, Capitals(song.name), kRoom);
        canvas.Text(kAsideIn, 202, 16, kSetColours[song.ref.set], SetName(song.ref.set));
        float y = 244;
        const auto line = [&](const char* name, const std::string& value) {
            if (value.empty()) return;
            canvas.Text(kAsideIn, y, 17, kText, name);
            Fit(canvas, kAsideEnd, y, 17, kText, value, kRoom - canvas.Width(name, 17) - 16, 1);
            y += 28;
        };
        line(song.ref.set == kOtherSongs ? "About" : song.who.empty() ? "For" : "From", song.from);
        line("Fighter", song.who);
        // A stage's second round has a song of its own.
        const auto& seconds_of = song.seconds;
        line("Length", seconds_of.empty() ? "" : Length(seconds_of[0]) + (seconds_of.size() > 1 ? " and " + Length(seconds_of[1]) + " (round 2)" : ""));
        if (menu.Favourite(song.ref)) {
            Heart(canvas, kAsideIn + 9, y + 2);
            canvas.Text(kAsideIn + 28, y + 2, 17, kText, "One of your favourites");
        } else if (menu.Never(song.ref)) {
            Cross(canvas, kAsideIn + 9, y + 2);
            Fit(canvas, kAsideIn + 28, y + 2, 17, kText, "Never plays in SHUFFLE or RANDOM", kRoom - 28);
        } else if (normal == song.ref) {
            canvas.Text(kAsideIn, y + 2, 17, kDim, "The normal song here");
        }
    }
    for (int bar = 0; bar < 21 && !rows.empty(); ++bar) {
        const float high = menu.Playing() ? 6 + 18 * float(1 + std::sin(seconds * (4.3 + 1.1 * (bar * 5 % 7)) + bar * 1.7)) : 3, x = kAsideIn + 2 + 16 * float(bar);
        const ImU32 colour = menu.Playing() ? kChanged : IM_COL32(60, 60, 66, 255);
        canvas.Box(x, 420 - high, x + 10, 420, colour, colour);
    }
    canvas.Box(kAsideIn, 446, kAsideEnd, 447, IM_COL32(80, 80, 80, 255), IM_COL32(80, 80, 80, 255));
    canvas.Text(kAsideIn, 474, 18, kWhite, "PLAYS HERE");
    if (menu.Asking()) {
        canvas.Text(kAsideIn, 506, 17, kSelected, "PRESS AGAIN: ONLY THIS ONE STAYS", 0, kRoom);
        canvas.Text(kAsideIn, 556, 16, kText, "Your " + std::to_string(used.size()) + " songs here would go.", 0, kRoom);
        canvas.Text(kAsideIn, 580, 16, kText, "Nothing has changed yet.");
        return;
    }
    if (used.size() > 1 && !any) Fit(canvas, kAsideEnd, 474, 16, kChanged, std::to_string(used.size()) + " SONGS, " + kShortOrders[size_t(order)], 200, 1);
    if (any) {
        canvas.Text(kAsideEnd, 474, 16, kChanged, "RANDOM", 1);
        canvas.Text(kAsideIn, 506, 16, kText, "Any song but the short ones and those you never play. Add one, and only what you pick plays.", 0, kRoom);
    } else if (used.empty()) {
        canvas.Text(kAsideIn, 502, 16, kText, "Mexico's song");
    } else {
        Listed(canvas, 504, menu, used, 5);
    }
    if (used.size() < 2 && !any) canvas.Text(canvas.Badge(kAsideIn, 580, "Y", kYellow), 580, 16, kDim, "adds a song: more than one can play.");
}

void DrawCopy(Canvas& canvas, const MusicMenu& menu)
{
    const auto& groups = menu.Groups();
    Tabs(canvas, 112, [&](int i) { return groups[size_t(i)].name; }, int(groups.size()), menu.CopyGroup());
    const auto targets = menu.Targets();
    const int count = int(targets.size()), first = DrawArrows(canvas, menu.CopyAt(), count);
    if (targets.empty()) canvas.Text(kLeft + 4, 170, 20, kText, "There's no other place in this group.");
    for (int i = first; i < std::min(count, first + kShown); ++i) {
        const auto& entry = *targets[size_t(i)];
        const float y = kTop + kListStep * float(i - first), middle = y + kListHigh / 2;
        const bool at = i == menu.CopyAt(), ticked = menu.Ticked(entry), changed = menu.Changed(entry);
        Panel(canvas, kLeft, y, kListEnd, y + kListHigh, at);
        Tick(canvas, kLeft + 20, middle, ticked);
        Fit(canvas, kLeft + 54, middle, 18, at ? kSelected : ticked ? kChanged : kText, entry.name, 250);
        Fit(canvas, kLeft + 320, middle, 16, kDim, entry.who, 150);
        Fit(canvas, kListEnd - 20, middle, 16, changed ? kChanged : kDim, InUse(menu, entry, menu.InUse(entry)), 210, 1);
    }

    SidePanel(canvas, kAside, kTop, kRight, kListBottom);
    constexpr float kRoom = kAsideEnd - kAsideIn;
    const auto& here = menu.Here();
    const auto used = menu.InUse(here);
    const Order order = menu.OrderHere(here);
    const bool any = order == Order::kRandom;
    Fit(canvas, kAsideIn, 174, 17, kDim, "FROM " + here.name, kRoom);
    canvas.Text(kAsideIn, 204, 22, kWhite, any ? "ANY SONG" : used.size() > 1 ? std::to_string(used.size()) + " SONGS" : "ONE SONG");
    if (any || used.size() > 1) canvas.Text(kAsideEnd, 204, 16, kChanged, kShortOrders[size_t(order)], 1);
    if (menu.OnlyOrder()) canvas.Text(kAsideIn, 238, 16, kText, "RANDOM, a new song each match. Songs chosen there stay for when you change it again.", 0, kRoom);
    else Listed(canvas, 238, menu, used, 4);
    canvas.Box(kAsideIn, 344, kAsideEnd, 345, IM_COL32(80, 80, 80, 255), IM_COL32(80, 80, 80, 255));
    const size_t ticks = menu.Ticks();
    const std::string places = std::to_string(ticks) + (ticks == 1 ? " PLACE" : " PLACES");
    canvas.Text(kAsideIn, 374, 20, ticks ? kChanged : kWhite, ticks ? "TO " + places : "TICK WHERE IT GOES");
    if (!ticks) return;
    const auto replaced = menu.Replaced();
    canvas.Text(kAsideIn, 406, 16, kText, replaced.empty() ? "Nothing that you chose is replaced." : menu.OnlyOrder() ? "Random takes the place of:" : "Replaces what you chose for:");
    constexpr size_t kListed = 6;
    for (size_t i = 0; i < std::min(replaced.size(), kListed); ++i) {
        const float y = 434 + 24 * float(i);
        const bool more = i == kListed - 1 && replaced.size() > kListed;
        Fit(canvas, kAsideIn, y, 16, more ? kDim : kText, more ? "and " + std::to_string(replaced.size() - i) + " more" : replaced[i]->name, 190);
        if (!more) Fit(canvas, kAsideEnd, y, 15, kDim, InUse(menu, *replaced[i], menu.InUse(*replaced[i])), 140, 1);
    }
    if (menu.Asking()) canvas.Text(canvas.Badge(kAsideIn, 600, "RT", kGrey), 600, 17, kSelected, "PRESS AGAIN TO COPY");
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
    const auto& here = menu.Here();
    const bool playing = menu.Playing().has_value();
    std::vector<Prompt> prompts;
    if (menu.Shown() == Page::kPlaces) {
        canvas.Text(kLeft, 56, 38, kWhite, "MUSIC");
        Views(canvas, menu.Advanced());
        const bool everything = here.Everything(), any = menu.OrderHere(here) == Order::kRandom;
        if (menu.Advanced()) DrawAdvanced(canvas, menu, seconds);
        else DrawPlaces(canvas, menu, seconds);
        const bool order = menu.InRows() && menu.AtRow() == MusicMenu::kOrderRow;
        prompts.push_back({"A", kGreen, everything ? "CHOOSE A SET" : !menu.Advanced() ? "ALL SONGS" : order ? "NEXT ORDER" : menu.InRows() ? "CHOOSE SONGS" : "CHANGE"});
        if (!everything && (!menu.InUse(here).empty() || any)) prompts.push_back({"X", kBlue, playing ? "STOP" : "LISTEN"});
        if (!menu.Advanced() && menu.CanOrder(here)) prompts.push_back({"LT", kGrey, "CHANGE ORDER"});
        if (menu.Asking()) prompts.push_back({"Y", kYellow, everything ? "PRESS AGAIN: ALL PLACES, OLD STAGES TOO" : "PRESS AGAIN: YOUR SONGS HERE GO", kSelected});
        else if (menu.Changed(here)) prompts.push_back({"Y", kYellow, everything ? "ALL BACK TO NORMAL" : menu.Advanced() ? "RESET THIS PLACE" : "BACK TO NORMAL"});
        if (menu.Advanced() && !everything && (!menu.InUse(here).empty() || any)) prompts.push_back({"RT", kGrey, "COPY TO..."});
        prompts.push_back({"B", kRed, menu.InRows() ? "BACK" : "DONE"});
    } else if (menu.Shown() == Page::kSongs) {
        constexpr const char* kSorted[] = {"SORTED BY NAME", "SORTED BY PLACE", "SORTED BY LENGTH"};
        const std::string sorted = kSorted[size_t(menu.SortNow())];
        const float words = kRight - canvas.Width(sorted, 16), badge = KeysShown() ? canvas.Width(KeyName("BACK"), 15) + 14 : canvas.Width(ButtonName("BACK"), 14) + 12;
        const float left = words - std::max(28.0f, badge) - 10;
        canvas.Text(words, 56, 16, kText, sorted);
        canvas.Badge(left, 56, "BACK", kGrey);
        Fit(canvas, kLeft, 56, 34, kWhite, "SONGS FOR " + here.name, left - kLeft - 20);
        DrawSongs(canvas, menu, seconds);
        const auto used = menu.InUse(here);
        if (!menu.Rows().empty()) {
            const SongRef ref = menu.Rows()[size_t(menu.RowAt())].ref;
            const bool ticked = menu.OrderHere(here) != Order::kRandom && std::ranges::find(used, ref) != used.end();
            prompts.push_back({"A", kGreen, menu.Asking() ? "PRESS AGAIN" : "PLAY ONLY THIS", menu.Asking() ? kSelected : kText});
            if (!ticked || used.size() > 1) prompts.push_back({"Y", kYellow, ticked ? "TAKE OUT" : "ADD"});
            prompts.push_back({"X", kBlue, menu.Playing() == ref ? "STOP" : "LISTEN"});
            prompts.push_back({"LT", kGrey, menu.Favourite(ref) ? "NOT A FAVOURITE" : "FAVOURITE"});
            prompts.push_back({"RT", kGrey, menu.Never(ref) ? "MAY PLAY AGAIN" : "NEVER PLAY"});
        }
        prompts.push_back({"B", kRed, "BACK"});
        constexpr const char* kJumps[] = {"NEXT LETTER", "NEXT PLACE", "TEN ON"};
        if (!menu.Rows().empty()) prompts.push_back({"", kGrey, kJumps[size_t(menu.SortNow())]});
    } else if (menu.Shown() == Page::kCopy) {
        Fit(canvas, kLeft, 56, 34, kWhite, "COPY THE MUSIC OF " + here.name, kRight - kLeft);
        DrawCopy(canvas, menu);
        const auto targets = menu.Targets();
        if (!targets.empty()) {
            prompts.push_back({"A", kGreen, menu.Ticked(*targets[size_t(menu.CopyAt())]) ? "UNTICK" : "TICK"});
            prompts.push_back({"X", kBlue, std::ranges::all_of(targets, [&](const auto* entry) { return menu.Ticked(*entry); }) ? "NONE OF THESE" : "ALL OF THESE"});
        }
        if (menu.Ticks()) prompts.push_back({"RT", kGrey, menu.Asking() ? "PRESS AGAIN TO COPY" : "COPY", menu.Asking() ? kSelected : kText});
        prompts.push_back({"B", kRed, menu.Asking() ? "NO" : "BACK"});
    } else {
        canvas.Text(kLeft, 56, 38, kWhite, "MUSIC: " + here.name);
        DrawSets(canvas, menu, seconds);
        prompts.push_back(menu.Asking() ? Prompt{"A", kGreen, "PRESS AGAIN: YOUR SONGS IN SOME PLACES GO", kSelected} : Prompt{"A", kGreen, "USE THIS"});
        prompts.push_back({"X", kBlue, playing && menu.Playing()->set == menu.Set() ? "STOP" : "LISTEN"});
        prompts.push_back({"B", kRed, "BACK"});
    }
    Prompts(canvas, prompts);
}

}  // namespace sf3tsoereborn::menu
