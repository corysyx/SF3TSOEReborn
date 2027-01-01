#include "menu/music_draw.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <imgui.h>

#include "colours/colour_editor.h"
#include "lobby/canvas.h"
#include "menu/music_choice.h"

namespace sf3tsoereborn::menu {
namespace {

using namespace lobby;

constexpr ImU32 kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255), kBlack = IM_COL32(0, 0, 0, 255);
constexpr ImU32 kSetColours[] = {kDim, IM_COL32(232, 120, 60, 255), IM_COL32(214, 70, 110, 255), IM_COL32(223, 200, 0, 255), IM_COL32(61, 238, 219, 255), IM_COL32(130, 165, 245, 255), IM_COL32(170, 200, 110, 255)};
constexpr const char* kAbout[] = {"", "The first game, 1997", "The second game, 1997", "As in the arcade, 1999", "As on the Dreamcast", "The 2011 remixes"};
constexpr const char* kTabNames[] = {"ALL", "FAVOURITES", "PLAYLISTS", "3RD STRIKE", "2ND IMPACT", "NEW GENERATION", "OTHER"};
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

// The groups that are shown now: the fighters only in the advanced view. `at`: the one that the cursor is in
void GroupTabs(Canvas& canvas, const MusicMenu& menu, int at)
{
    const auto& groups = menu.Groups();
    const auto shown = menu.Tabs();
    Tabs(canvas, 112, [&](int i) { return groups[size_t(shown[size_t(i)])].name; }, int(shown.size()), int(std::ranges::find(shown, at) - shown.begin()));
}

// "CHUN-LI" is "Chun-Li" in a line of words.
std::string Cased(std::string name)
{
    for (size_t i = 1; i < name.size(); ++i)
        if (name[i] >= 'A' && name[i] <= 'Z' && name[i - 1] != '-' && name[i - 1] != ' ') name[i] = char(name[i] - 'A' + 'a');
    return name;
}

// What the music is for, in a heading: a fighter's is his theme
std::string Called(const MusicMenu::Entry& entry) { return entry.Theme() ? entry.name + "'S THEME" : entry.name; }

// "Ryu, Ken and 2 more"
std::string Names(const std::vector<const MusicMenu::Entry*>& entries, size_t most, bool cased)
{
    std::string names;
    for (size_t i = 0; i < std::min(entries.size(), most); ++i) names += (i ? ", " : "") + (cased ? Cased(entries[i]->name) : entries[i]->name);
    return entries.size() > most ? names + " and " + std::to_string(entries.size() - most) + " more" : names;
}

// What plays where nothing can be heard of what's chosen, or nothing is
const char* Nothing(const MusicMenu::Entry& entry)
{
    // An old stage without the pack of its game has Mexico's. The page after a match is only without a song when the game's files aren't there.
    return entry.Theme() ? "Not set" : entry.old == kTrainingMusic ? "The stage's music" : entry.old.empty() || entry.Extra() ? "" : "Mexico's song";
}

// What plays there, in short
std::string InUse(const MusicMenu& menu, const MusicMenu::Entry& entry, const SongList& list)
{
    if (entry.like >= 0 && !menu.Changed(entry)) return "The same as Akuma's";
    if (menu.OrderHere(entry) == Order::kRandom) return "ANY SONG";
    if (const std::string id = menu.ListOf(entry); !id.empty()) return "PLAYLIST: " + menu.ListName(id) + (menu.PlayableIn(id).empty() ? " (EMPTY)" : "");
    if (list.empty()) return Nothing(entry);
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
    const std::string list = menu.ListOf(entry);
    const bool playlist = !any && !list.empty() && !menu.PlayableIn(list).empty();
    const std::string heading = entry.old == kWinMusic ? "PLAYS ON THE WIN SCREEN" : "PLAYS IN " + entry.name;
    canvas.Text(kIn, 174, 17 * std::min(1.0f, kRoom / canvas.Width(heading, 17)), kDim, heading);
    if (any) {
        Middle(canvas, 226, 30, kWhite, "ANY SONG", kRoom - 60);
        Middle(canvas, 256, 17, kChanged, "Random: a new one each match", kRoom - 60);
        if (const auto next = menu.Upcoming(entry)) Middle(canvas, 300, 16, kText, "Next is " + menu.LabelOf(*next), kRoom);
    } else if (used.empty()) {
        if (!entry.old.empty()) Middle(canvas, 226, 30, kWhite, Capitals(Nothing(entry)), kRoom - 60);
        if (!entry.old.empty()) Middle(canvas, 256, 17, kDim, !entry.Extra() ? "Its own needs the music pack of its game" : entry.old == kTrainingMusic ? "Nothing is chosen for Training" : "Its file isn't there", kRoom - 60);
    } else if (used.size() > 1 || playlist) {
        constexpr size_t kListed = 3;
        constexpr const char* kSays[] = {"Shuffled: a new one each match", "In order: the next one each match", "", "Repeat one: always the first"};
        Middle(canvas, 226, 30, kWhite, playlist ? menu.ListName(list) : std::to_string(used.size()) + " SONGS", kRoom - 60);
        Middle(canvas, 256, 17, kChanged, used.size() < 2 ? "A playlist with one song" : (playlist ? std::to_string(used.size()) + " songs. " : "") + kSays[size_t(order)], kRoom - 60);
        for (size_t i = 0; i < std::min(used.size(), kListed); ++i) {
            const bool more = i == kListed - 1 && used.size() > kListed;
            Middle(canvas, 290 + 22 * float(i), 16, menu.Playing() == used[i] && !more ? kChanged : kText, more ? "and " + std::to_string(used.size() - i) + " more" : menu.LabelOf(used[i]), kRoom);
        }
    } else {
        // An old stage's own song has the stage's name: the packs have no titles.
        const bool stages = entry.places.empty() && !entry.Extra() && entry.normal == used[0];
        Middle(canvas, 226, 30, kWhite, stages ? entry.name : Capitals(menu.TitleOf(used[0])), kRoom - 60);
        Middle(canvas, 256, 17, kSetColours[ShownSet(used[0])], SetName(ShownSet(used[0])), kRoom - 60);
        const std::string name = menu.NameOf(used[0]);
        const bool part = !entry.places.empty() && used[0].from == entry.places[0];
        if (at == count && used[0].set <= kSongSets)
            Middle(canvas, 316, 16, kDim, part ? "Only one of its two songs" : menu.TitleOf(used[0]) != name ? "From " + name : "Another stage's song", kRoom);
    }
    if (at < count && !playlist) {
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
        canvas.Text(canvas.Arrows(kIn, 494, true), 494, 18, kSelected, !list.empty() ? "PRESS AGAIN: NOT THIS PLAYLIST ANY MORE" : "PRESS AGAIN: REPLACES YOUR " + (songs > 1 ? std::to_string(songs) + " SONGS" : "SONG"));
        canvas.Text(kIn, 528, 17, kText, "Nothing has changed yet.");
    } else {
        canvas.Text(kIn, 494, 17, kText, sides && (at < count || (used.empty() && !any)) ? "Left and right change the version." : sides ? "Left and right go back to its own song." : "There's no other version of it here.");
        canvas.Text(canvas.Badge(kIn, 528, "A", kGreen), 528, 17, kText, "opens every other song.");
    }
    // What's said above isn't all of it where a fighter's theme counts.
    if (menu.ThemeFirst(entry)) {
        const auto with = menu.WithTheme();
        const std::string who = Cased(with[0]->name);
        Fit(canvas, kIn, 560, 16, kChanged, with.size() == 1 ? who + "'s theme comes first, when " + who + " is in the match." : "Themes come first when in the match: " + Names(with, 2, true) + ".", kRoom);
    }
    canvas.Text(kIn, 588, 16, kDim, "Only you hear this. Your opponent keeps their own.");
    canvas.Text(kIn, 610, 16, kDim, "It's saved straight away.");
}

void DrawPlaces(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kHigh = 46, kStep = 50, kEnd = 700;
    const auto& groups = menu.Groups();
    GroupTabs(canvas, menu, menu.InGroup());
    const auto& entries = groups[size_t(menu.InGroup())].entries;
    const int count = int(entries.size()), first = menu.First(), end = std::min(count, first + menu.Seen());
    for (int i = first; i < end; ++i) {
        const auto& entry = entries[size_t(i)];
        const float y = kTop + kStep * float(i - first);
        const bool at = i == menu.At(), everything = entry.Everything();
        Panel(canvas, kLeft, y, kEnd, y + kHigh, at);
        const std::string& under = entry.who.empty() ? entry.about : entry.who;
        const bool who = !under.empty();
        canvas.Text(kLeft + 22, y + (who ? 16 : 23), 19, at ? kSelected : kText, entry.name);
        if (who) canvas.Text(kLeft + 22, y + 35, 14, kDim, under);
        const auto used = everything ? SongList{} : menu.InUse(entry);
        const int set = everything ? std::max(menu.SetInUse(), 0) : used.size() == 1 ? used[0].set : 0;
        const bool any = !everything && menu.OrderHere(entry) == Order::kRandom;
        Fit(canvas, kEnd - 30, y + 23, 17, used.size() > 1 || menu.Changed(entry) ? kChanged : kText, everything ? SetName(set) : InUse(menu, entry, used), kEnd - 30 - kLeft - 22 - std::max(canvas.Width(entry.name, 19), canvas.Width(under, 14)) - 20, 1);
        const ImU32 colour = used.size() > 1 || any || (!everything && !menu.ListOf(entry).empty()) ? kWhite : kSetColours[set];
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
    constexpr float kFrom = 370, kIn = kFrom + 20, kEnd = kRight - 20, kRowStep = 44, kBoxStep = 54;
    const auto& entry = menu.Here();
    const bool theme = entry.Theme();
    float y = 184;
    const auto row = [&](int which, const std::string& name, const std::string& value, bool sides, bool changed) {
        const bool at = menu.InRows() && menu.AtRow() == which;
        Panel(canvas, kFrom, y, kRight, y + 40, at);
        canvas.Text(kFrom + 22, y + 20, 18, at ? kSelected : kText, name);
        const float end = kRight - (sides ? 40 : 20);
        Fit(canvas, end, y + 20, 17, changed ? kChanged : kText, value, end - kFrom - 60 - canvas.Width(name, 18), 1);
        if (sides) {
            const ImU32 colour = at ? kSelected : kDim;
            const float left = end - canvas.Width(value, 17) - 20;
            canvas.Triangle(kRight - 19, y + 20, kRight - 28, y + 27, kRight - 28, y + 13, colour);
            canvas.Triangle(left, y + 20, left + 9, y + 13, left + 9, y + 27, colour);
        }
        y += kRowStep;
    };
    constexpr const char* kThemeNames[] = {"OFF", "ON", "MIXED"};
    const MusicMenu::Themes themes = menu.ThemesHere(entry);
    const bool at_themes = menu.InRows() && menu.AtRow() == MusicMenu::kThemesRow;
    canvas.Text(kFrom, 162, 20, kWhite, entry.name);
    if (entry.Everything()) {
        const int set = std::max(menu.SetInUse(), 0);
        row(MusicMenu::kMusicRow, "ONE SET FOR ALL", SetName(set), false, false);
        row(MusicMenu::kThemesRow, "CHARACTER THEMES ON STAGES", kThemeNames[size_t(themes)], true, !menu.ThemesAsUsual(entry));
        if (at_themes) {
            canvas.Text(kFrom, y + 20, 16, kDim, "For every stage at once, the old ones too. ON: a fighter's theme from CHARACTERS plays first. OFF: the stages keep their own music. "
                                                 "Against Q in the arcade mode his own song stays, until you turn them on for Q.", 0, kRight - kFrom);
            return;
        }
        canvas.Text(kFrom, y + 20, 16, kDim, "For all of 3rd Strike's stages, the character select and the main menu. The old stages keep their own songs.", 0, kRight - kFrom);
        canvas.Text(canvas.Badge(kFrom, y + 76, "A", kGreen), y + 76, 17, kText, "shows the sets.");
        return;
    }
    const SongList used = menu.InUse(entry);
    const Order order = menu.OrderHere(entry);
    const bool any = order == Order::kRandom, several = used.size() > 1, follows = entry.like >= 0 && !menu.Changed(entry), chosen = menu.Changed(entry);
    const std::string list = menu.ListOf(entry);
    const bool nothing = !any && !list.empty() && menu.PlayableIn(list).empty();  // a playlist without a song that's there: it's as if nothing was chosen
    const auto normal = menu.Normal(entry), next = menu.Upcoming(entry);
    const std::string who = Cased(entry.name);

    // "Alex, Ken" are at home there; the character select is nobody's.
    canvas.Text(kRight, 162, 16, kDim, theme ? "Character theme" : entry.who.empty() ? entry.about : entry.who, 1);
    row(MusicMenu::kMusicRow, "MUSIC", InUse(menu, entry, used), false, chosen);
    if (!theme || several) row(MusicMenu::kOrderRow, "ORDER", several || any ? kOrderNames[size_t(order)] : "ONE SONG", !theme && menu.InRandom() != 0, chosen);
    if (entry.Stage()) row(MusicMenu::kThemesRow, "CHARACTER THEMES HERE", kThemeNames[size_t(themes)], true, !menu.ThemesAsUsual(entry));
    constexpr const char* kSays[] = {"SHUFFLE: every song once, in a mixed order, before any comes again. A new song each match.",
                                     "IN ORDER: from the first to the last, then again. A new song each match.",
                                     "RANDOM: any song of the game but the short ones and those you never play. A new song each match.",
                                     "REPEAT ONE: always the first of them, every match."};
    const bool q = entry.Stage() && themes == MusicMenu::Themes::kOff && menu.ThemesAsUsual(entry);  // off without anybody having turned it off
    if (theme) Fit(canvas, kFrom, y + 14, 16, kText, "Plays when " + who + " is in the match, on any stage where themes are on.", kRight - kFrom);
    else if (at_themes) Fit(canvas, kFrom, y + 14, 16, kDim, q || (!menu.ThemesAsUsual(entry) && themes == MusicMenu::Themes::kOn) ? "Against Q in the arcade mode his own song stays, unless this is ON." : "ON: a fighter's theme from CHARACTERS plays here first. OFF: this stage keeps its own music.", kRight - kFrom);
    else Fit(canvas, kFrom, y + 14, 16, kDim, several || any ? kSays[size_t(order)] : "ONE SONG: the same each match. For more than one, open MUSIC.", kRight - kFrom);
    y += 32;

    SidePanel(canvas, kFrom, y, kRight, 640);
    canvas.Text(kIn, y + 24, 18, kWhite, "WHAT YOU'LL HEAR");
    if (menu.Playing()) {
        Bars(canvas, kEnd, y + 32, seconds);
        Fit(canvas, kEnd - 70, y + 24, 15, kChanged, "Playing now: " + menu.LabelOf(*menu.Playing()), 520, 1);
    } else {
        canvas.Text(kEnd, y + 24, 15, kDim, entry.Stage() ? "The first one that's set" : "Only you hear this", 1);
    }
    y += 44;
    int number = 0;
    // `note`: what's said where PLAYS would be, of one that only sometimes plays
    const auto box = [&](const std::string& name, const std::string& about, bool plays, const char* note = "") {
        const ImU32 colour = plays ? kChanged : *note ? kText : kDim;
        canvas.Box(kIn, y, kEnd, y + 50, IM_COL32(54, 54, 62, 255), IM_COL32(34, 34, 40, 255));
        if (plays) canvas.Frame(kIn, y, kEnd, y + 50, kChanged);
        canvas.Text(kIn + 24, y + 25, 24, colour, std::to_string(++number));
        canvas.Text(kIn + 60, y + 17, 18, colour, name);
        const float taken = plays ? 90 : *note ? canvas.Width(note, 15) + 40 : 0;
        Fit(canvas, kIn + 60, y + 37, 15, kDim, about, kEnd - kIn - 80 - taken);
        if (plays) canvas.Text(kEnd - 20, y + 25, 16, kChanged, "PLAYS", 1);
        else if (*note) canvas.Text(kEnd - 20, y + 25, 15, kChanged, note, 1);
        y += kBoxStep;
    };
    const std::string then = next ? ", next is " + menu.LabelOf(*next) : "";
    const std::string what = any ? std::to_string(menu.InRandom()) + " songs" + then : several ? std::to_string(used.size()) + " songs" + then : used.empty() ? "" : menu.LabelOf(used[0]);
    const bool yours = chosen && !nothing && !what.empty();
    const std::string none = nothing ? (menu.SongsIn(list).empty() ? "It has no songs" : "None of its songs is there") : theme ? "Not set" : "Nothing chosen";
    if (entry.Stage()) {
        const auto with = menu.WithTheme();
        const bool on = themes == MusicMenu::Themes::kOn;
        box("CHARACTER THEME", !on ? (q ? "Off here: Q keeps his own song" : "Off on this stage") : with.empty() ? "None set" : Names(with, 4, true), false, on && !with.empty() ? (with.size() < 2 ? "First, when its fighter is in the match" : menu.Theirs() ? "First. Both have one: theirs" : "First. Both have one: mine") : "");
    }
    if (theme) {
        box(!list.empty() ? menu.ListName(list) : entry.name + "'S THEME", yours ? what : none, yours);
        box("THE STAGE'S MUSIC", yours ? "When " + who + " isn't in the match, or themes are off on the stage" : "As if " + who + " had no theme", !yours);
    } else {
        box(yours && any ? "ANY SONG" : !list.empty() ? menu.ListName(list) : yours && !several ? "YOUR SONG" : "YOUR SONGS", yours ? what : none, yours);
        if (entry.like >= 0) box("THE SAME AS AKUMA'S", follows ? what : "Whatever his own stage has", !yours);
        else if (entry.old == kTrainingMusic) box("THE STAGE'S MUSIC", "As in a match there, with the character themes", !yours);
        else box(normal || entry.old.empty() || entry.Extra() ? "ITS NORMAL SONG" : "MEXICO'S SONG", normal ? menu.LabelOf(*normal) : entry.old.empty() || entry.Extra() ? "" : "Its own needs the music pack of its game", !yours);
    }

    // The songs themselves, in three columns, as many as there's room for. Under a fighter's, two lines about all themes.
    y += 14;
    const float bottom = theme ? 580 : 632;
    const size_t lines = size_t(std::clamp(int((bottom - y - 8) / 24) + 1, 1, 4)), listed = 3 * lines;
    if (theme) {
        const auto without = menu.WithoutThemes();
        Fit(canvas, kIn, 598, 15, kDim, menu.Theirs() ? "If both fighters have a theme you hear your opponent's; with two players on this PC, player 2's. SETUPS changes that."
                                                        : "If both fighters have a theme you hear your own fighter's; with two players on this PC, player 1's. SETUPS changes that.", kEnd - kIn);
        Fit(canvas, kIn, 620, 15, kDim, without.empty() ? "Themes are on for every stage." : "Themes are off for: " + Names(without, 5, false) + ". A stage's CHARACTER THEMES HERE turns them on.", kEnd - kIn);
    }
    if (any) {
        canvas.Text(kIn, y, 16, kDim, !list.empty() ? menu.ListName(list) + " stays for when you change the order again." : several ? "Your " + std::to_string(used.size()) + " songs here stay for when you change the order again." : "Songs you don't want to hear: open MUSIC and mark them as never play.");
    } else if (!several && !theme) {
        canvas.Text(kIn, y, 16, kDim, "Want something else, or more than one? MUSIC has every song.");
    } else if (!several && !yours) {
        canvas.Text(canvas.Badge(kIn, y + 4, "A", kGreen), y + 4, 16, kDim, "picks a song, several or a playlist for " + who + ".");
    }
    for (size_t i = 0; several && !any && i < std::min(used.size(), listed); ++i) {
        const float x = kIn + 266 * float(i / lines), at = y + 24 * float(i % lines);
        const bool more = i == listed - 1 && used.size() > listed, never = order == Order::kShuffle && menu.Never(used[i]);
        const ImU32 colour = more ? kDim : kSetColours[used[i].set];
        canvas.Box(x, at - 8, x + 6, at + 8, colour, colour);
        Fit(canvas, x + 18, at, 15, more || never ? kDim : next == used[i] ? kChanged : kText, more ? "and " + std::to_string(used.size() - i) + " more" : menu.LabelOf(used[i]) + (never ? " (never plays)" : ""), 236);
    }
}

void DrawAdvanced(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kEnd = 340;
    const auto& groups = menu.Groups();
    GroupTabs(canvas, menu, menu.InGroup());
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
        if (menu.Changed(entries[size_t(i)]) || !menu.ThemesAsUsual(entries[size_t(i)])) canvas.Box(kEnd - 18, y + 13, kEnd - 10, y + 21, kChanged, kChanged);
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

std::string Songs(size_t count) { return std::to_string(count) + (count == 1 ? " SONG" : " SONGS"); }

const char* AboutReady(const std::string& id)
{
    const auto found = std::ranges::find(ReadyMades(), std::string_view(id), [](const ReadyMade& ready) { return std::string_view(ready.id); });
    return found == ReadyMades().end() ? "" : found->about;
}

// Where a playlist is used, in a line
std::string UsedIn(const MusicMenu& menu, const std::string& id)
{
    const auto places = menu.UsedIn(id);
    std::string names;
    for (size_t i = 0; i < std::min(places.size(), size_t(3)); ++i) names += (i ? ", " : "") + Called(*places[i]);
    return places.empty() ? "Not used anywhere yet" : "Used in " + names + (places.size() > 3 ? " and " + std::to_string(places.size() - 3) + " more" : "");
}

// The playlists one below the other, the player's first. `lit`: the cursor is here, and not in the songs next to them
void DrawLists(Canvas& canvas, const MusicMenu& menu, float end, bool lit, const std::string& ticked, bool ticks)
{
    constexpr int kSeen = 10;
    constexpr float kHigh = 38, kStep = 42;
    const auto rows = menu.ListRows();
    const int count = int(rows.size()), own = count - int(ReadyMades().size()) - 1, first = std::clamp(menu.ListAt() - kSeen / 2, 0, std::max(0, count - kSeen));
    float y = 146;
    if (first > 0) canvas.Triangle((kLeft + end) / 2 - 8, y - 4, (kLeft + end) / 2, y - 11, (kLeft + end) / 2 + 8, y - 4, kDim);
    for (int i = first; i < std::min(count, first + kSeen); ++i) {
        if (i == first || i == own + 1) {
            if (i != first) y += 6;
            canvas.Text(kLeft, y + 10, 15, kDim, i <= own ? "YOURS" : "READY-MADE");
            y += 26;
        }
        const std::string& id = rows[size_t(i)];
        const bool at = i == menu.ListAt(), used = !id.empty() && id == ticked;
        const float in = kLeft + (ticks ? 54.0f : 18.0f);
        Panel(canvas, kLeft, y, end, y + kHigh, at && lit);
        if (at && !lit) {
            canvas.Box(kLeft, y, end, y + kHigh, IM_COL32(70, 66, 30, 255), IM_COL32(40, 38, 18, 255));
            canvas.Frame(kLeft, y, end, y + kHigh, IM_COL32(150, 136, 20, 255));
        }
        if (id.empty()) {
            canvas.Text(in, y + kHigh / 2, 17, menu.Full() ? kDim : at ? kSelected : kChanged, menu.Full() ? "30 IS THE MOST" : "+ NEW PLAYLIST");
        } else {
            const size_t songs = menu.PlayableIn(id).size();
            if (ticks) Tick(canvas, kLeft + 20, y + kHigh / 2, used);
            Fit(canvas, in, y + kHigh / 2, 17, at ? kSelected : used ? kChanged : songs ? kText : kDim, menu.ListName(id), end - in - 60);
            canvas.Text(end - 18, y + kHigh / 2, 16, kDim, std::to_string(songs), 1);
        }
        y += kStep;
    }
    if (first + kSeen < count) canvas.Triangle((kLeft + end) / 2 - 8, y + 2, (kLeft + end) / 2 + 8, y + 2, (kLeft + end) / 2, y + 9, kDim);
}

// Picking for a place, the tab with the playlists
void DrawPicker(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kRoom = kAsideEnd - 520;
    const auto& entry = menu.Here();
    const std::string id = menu.ListHere(), used = menu.OrderHere(entry) == Order::kRandom ? "" : menu.ListOf(entry);
    DrawLists(canvas, menu, 470, true, used, true);
    SidePanel(canvas, 500, kTop, kRight, kListBottom);
    const SongList songs = id.empty() ? menu.ToBegin() : menu.PlayableIn(id);
    Fit(canvas, 520, 176, 24, kWhite, id.empty() ? "NEW PLAYLIST" : menu.ListName(id), 420);
    if (menu.Playing()) Bars(canvas, kAsideEnd, 184, seconds);
    else if (!id.empty()) canvas.Text(kAsideEnd, 176, 17, kChanged, Songs(songs.size()), 1);
    Fit(canvas, 520, 206, 16, kDim, id.empty() ? (menu.Full() ? "30 playlists are the most. Delete one to make another." : songs.empty() ? "It's used here at once. You add its songs next, with START." : "Begins with the songs of this place, and is used here at once:") : menu.Yours(id) ? UsedIn(menu, id) : AboutReady(id), kRoom);
    constexpr size_t kListed = 28;
    for (size_t i = 0; i < std::min(songs.size(), kListed) && !(id.empty() && menu.Full()); ++i) {
        const float x = i < kListed / 2 ? 520 : 865, y = 242 + 24 * float(i % (kListed / 2));
        const bool more = i == kListed - 1 && songs.size() > kListed;
        const ImU32 colour = more ? kDim : kSetColours[songs[i].set];
        canvas.Box(x, y - 8, x + 6, y + 8, colour, colour);
        Fit(canvas, x + 18, y, 15, more ? kDim : kText, more ? "and " + std::to_string(songs.size() - i) + " more" : menu.LabelOf(songs[i]), 305);
    }
    if (menu.Asking()) {
        Fit(canvas, 520, 588, 17, kSelected, "PRESS AGAIN: YOUR " + Songs(menu.ToBegin().size()) + " HERE GO", kRoom);
        Fit(canvas, 520, 612, 16, kText, "To keep them, make a new playlist of them first. Nothing has changed yet.", kRoom);
    } else if (!id.empty() && songs.empty()) {
        Fit(canvas, 520, 612, 16, kText, id == "favourites" ? "Mark songs as favourites, and they're here." : menu.SongsIn(id).empty() && menu.Yours(id) ? "It has no songs yet." : "None of its songs is there.", kRoom);
    } else if (!id.empty()) {
        Fit(canvas, 520, 612, 16, kDim, std::string(id == used ? "It plays here. " : "") + (menu.Yours(id) ? "A change to it counts everywhere it's used." : ""), kRoom);
    }
}

// The playlists themselves
void DrawPlaylists(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kFrom = 440, kIn = kFrom + 20, kHigh = 34, kStep = 37;
    constexpr int kSeen = 11;
    const std::string id = menu.ListHere();
    DrawLists(canvas, menu, 410, !menu.InSongs(), "", false);
    if (id.empty()) {
        canvas.Text(kFrom, 156, 20, kWhite, "NEW PLAYLIST");
        canvas.Text(kFrom, 192, 17, kText, menu.Full() ? "30 playlists are the most. Delete one to make another." : "Songs that you like together, with a name. Use it on as many stages as you like: a change to it counts on all of them.", 0, kRight - kFrom);
        return;
    }
    const bool yours = menu.Yours(id);
    const SongList songs = menu.SongsIn(id);
    canvas.Text(kFrom, 156, 20, kWhite, menu.ListName(id));
    Fit(canvas, kRight, 156, 16, kDim, UsedIn(menu, id), kRight - kFrom - canvas.Width(menu.ListName(id), 20) - 30, 1);
    const int count = int(songs.size()), all = count + yours, first = std::clamp(menu.SongAt() - kSeen / 2, 0, std::max(0, all - kSeen));
    if (!all) canvas.Text(kFrom, 192, 17, kText, id == "favourites" ? "Mark songs as favourites while you pick songs for a stage, and they're here." : "None of its songs is there.", 0, kRight - kFrom);
    if (first > 0) canvas.Triangle(817, 170, 825, 163, 833, 170, kDim);
    if (first + kSeen < all) canvas.Triangle(817, 582, 833, 582, 825, 589, kDim);
    for (int i = first; i < std::min(all, first + kSeen); ++i) {
        const float y = 174 + kStep * float(i - first), middle = y + kHigh / 2;
        const bool at = menu.InSongs() && i == menu.SongAt();
        Panel(canvas, kFrom, y, kRight, y + kHigh, at);
        if (i == count) {
            canvas.Text(kIn, middle, 17, at ? kSelected : kChanged, "+ ADD SONGS");
            continue;
        }
        const SongRef& ref = songs[size_t(i)];
        const Picked* const song = menu.Known(ref);
        canvas.Text(kIn + 22, middle, 16, kDim, std::to_string(i + 1), 1);
        Fit(canvas, kIn + 42, middle, 17, !song ? kDim : at ? kSelected : kText, song ? song->name : menu.LabelOf(ref), 250);
        if (song) Fit(canvas, kIn + 310, middle, 15, kDim, (song->from.empty() ? "" : song->from + ", ") + SetLabel(ShownSet(ref)), 270);
        if (at && yours && i > 0) canvas.Triangle(1090, middle - 3, 1098, middle - 10, 1106, middle - 3, kSelected);
        if (at && yours && i < count - 1) canvas.Triangle(1090, middle + 3, 1106, middle + 3, 1098, middle + 10, kSelected);
        if (menu.Playing() == ref) Bars(canvas, kRight - 24, y + kHigh - 6, seconds);
        else if (song && !song->seconds.empty()) canvas.Text(kRight - 34, middle, 15, kDim, Length(song->seconds[0]), 1);
        canvas.Box(kRight - 20, y + 7, kRight - 12, y + kHigh - 7, kSetColours[ShownSet(ref)], kSetColours[ShownSet(ref)]);
    }
    Fit(canvas, kFrom, 610, 16, kDim, yours ? "A change here counts everywhere the playlist is used." : AboutReady(id), kRight - kFrom);
    canvas.Text(kFrom, 634, 16, kDim, yours ? "Only you hear this. It's saved straight away." : "Ready-made ones can't be changed, but you can copy one and change the copy.");
}

// "ARCADE NIGHT, WITH DEE and 2 more"
std::string Listed(const std::vector<std::string>& names, size_t most)
{
    std::string all;
    for (size_t i = 0; i < std::min(names.size(), most); ++i) all += (i ? ", " : "") + names[i];
    return names.size() > most ? all + " and " + std::to_string(names.size() - most) + " more" : all;
}

// The setups on the left, and on the right what's for all music
void DrawSetups(Canvas& canvas, const MusicMenu& menu)
{
    constexpr float kEnd = 560, kFrom = 600, kHigh = 42, kStep = 46, kRows = 130;
    constexpr int kSeen = 10;
    const MusicSetups& setups = menu.Setups();
    const int count = int(setups.setups.size()), rows = menu.SetupsFixed() ? count : count + 1;
    const int first = std::clamp(menu.SetupAt() - kSeen / 2, 0, std::max(0, rows - kSeen)), end = std::min(rows, first + kSeen);
    const bool left = !menu.InOptions();
    canvas.Text(kLeft, 108, 17, kDim, "MUSIC SETUPS");
    if (count > 1) canvas.Text(kEnd, 108, 15, kDim, std::to_string(count) + " OF " + std::to_string(kMostSetups), 1);
    for (int i = first; i < end; ++i) {
        const float y = kRows + kStep * float(i - first), middle = y + kHigh / 2;
        const bool at = i == menu.SetupAt();
        Panel(canvas, kLeft, y, kEnd, y + kHigh, at && left);
        if (at && !left) canvas.Frame(kLeft, y, kEnd, y + kHigh, IM_COL32(150, 136, 20, 255));  // where the cursor was
        if (i == count) {
            const bool full = menu.SetupsFull();
            canvas.Text(kLeft + 22, middle, 18, full ? kDim : at && left ? kSelected : kChanged, full ? "20 IS THE MOST" : "+ SAVE AS A NEW SETUP");
            continue;
        }
        const std::string& name = setups.setups[size_t(i)].name;
        const bool used = name == setups.current;
        Fit(canvas, kLeft + 22, middle, 19, at && left ? kSelected : used ? kChanged : kText, name, kEnd - kLeft - 44 - (used ? 80.0f : 0.0f));
        if (used) canvas.Text(kEnd - 20, middle, 15, kChanged, "IN USE", 1);
    }
    const float x = (kLeft + kEnd) / 2, bottom = kRows + kStep * float(end - first) - 4;
    if (first > 0) canvas.Triangle(x - 8, kRows - 4, x, kRows - 11, x + 8, kRows - 4, kDim);
    if (end < rows) canvas.Triangle(x - 8, bottom + 6, x + 8, bottom + 6, x, bottom + 13, kDim);
    const float note = bottom + 30;
    if (menu.NotSaved()) {
        canvas.Text(kLeft, note, 16, kRed, "That couldn't be saved, so nothing was changed. Is the disk full?", 0, kEnd - kLeft);
    } else if (menu.SetupsFixed()) {
        canvas.Text(kLeft, note, 16, kDim, "Your other setups can't be read by this version of the game, or their playlists can't. They're kept as they are in their file.", 0, kEnd - kLeft);
    } else {
        canvas.Text(kLeft, note, 16, kDim, "A setup remembers what plays where. Every change in the music menu belongs to the one in use. Playlists and favourites are shared by all of them.", 0,
                    kEnd - kLeft);
    }

    float y = 108;
    // `value`: at its right end; with `sides` between two arrows
    const auto row = [&](MusicMenu::Option which, const char* heading, const std::string& name, const std::string& value, bool sides, ImU32 colour) {
        const bool at = !left && menu.OptionAt() == which;
        canvas.Text(kFrom, y, 17, kDim, heading);
        y += 22;
        Panel(canvas, kFrom, y, kRight, y + kHigh, at);
        const float to = kRight - (sides ? 40.0f : 20.0f);
        Fit(canvas, kFrom + 22, y + kHigh / 2, 18, at ? kSelected : kText, name, to - kFrom - 44 - canvas.Width(value, 17));
        canvas.Text(to, y + kHigh / 2, 17, colour, value, 1);
        if (sides) {
            const ImU32 arrow = at ? kSelected : kDim;
            const float from = to - canvas.Width(value, 17) - 20;
            canvas.Triangle(kRight - 19, y + kHigh / 2, kRight - 28, y + kHigh / 2 + 7, kRight - 28, y + kHigh / 2 - 7, arrow);
            canvas.Triangle(from, y + kHigh / 2, from + 9, y + kHigh / 2 - 7, from + 9, y + kHigh / 2 + 7, arrow);
        }
        y += kHigh + 24;
    };
    const bool asks = menu.Asking() && !left && menu.OptionAt() == MusicMenu::kResetOption;
    const size_t lists = menu.ListRows().size() - ReadyMades().size() - 1;
    row(MusicMenu::kListsOption, "PLAYLISTS", "MAKE AND CHANGE PLAYLISTS", std::to_string(lists), false, kText);
    y += 10;
    row(MusicMenu::kBothOption, "WHEN BOTH FIGHTERS HAVE A THEME", "PLAY", menu.Theirs() ? "THEIRS" : "MINE", true, menu.Theirs() ? kChanged : kText);
    canvas.Text(kFrom, y - 4, 16, kDim, menu.Theirs() ? "THEIRS: you hear your opponent's theme, and your own fighter's when only yours has one. Two players on this PC: player 2's."
                                                       : "MINE: you hear your own fighter's theme, and your opponent's when only theirs has one. Two players on this PC: player 1's.", 0, kRight - kFrom);
    y += 66;
    row(MusicMenu::kResetOption, "START AGAIN", asks ? "PRESS AGAIN TO RESET " + setups.current : "RESET ALL MUSIC", asks ? "" : "ASKS FIRST", false, kDim);
    canvas.Text(kFrom, y - 4, 16, asks ? kText : kDim, asks ? "Every place, theme and order of " + setups.current + " goes back to the game's own music. Nothing has changed yet."
                                                              : "Only the setup in use goes back to normal. Resetting keeps your playlists, favourites and other setups.", 0, kRight - kFrom);
}

// What Y offers for a setup, on top of the page
void DrawSetupDoings(Canvas& canvas, const MusicMenu& menu)
{
    constexpr float kFrom = 380, kEnd = 900, kStep = 52;
    constexpr const char* kNames[] = {"CHANGE THE NAME", "MAKE A COPY", "DELETE"};
    const MusicSetups& setups = menu.Setups();
    const std::string& name = setups.setups[size_t(menu.SetupAt())].name;
    const bool used = name == setups.current, only = setups.setups.size() < 2;
    const float bottom = 290 + kStep * 3 + 70;
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(0, 0, 0, 170), IM_COL32(0, 0, 0, 170));
    canvas.Box(kFrom, 220, kEnd, bottom, IM_COL32(34, 34, 40, 255), IM_COL32(16, 16, 20, 255));
    canvas.Frame(kFrom, 220, kEnd, bottom, IM_COL32(120, 120, 120, 255));
    Fit(canvas, kFrom + 20, 254, 22, kWhite, name, kEnd - kFrom - 40 - (used ? 80.0f : 0.0f));
    if (used) canvas.Text(kEnd - 20, 254, 15, kChanged, "IN USE", 1);
    for (int i = 0; i < 3; ++i) {
        const float y = 286 + kStep * float(i);
        const auto doing = MusicMenu::SetupDo(i);
        const bool at = i == menu.SetupDoAt(), off = (doing == MusicMenu::SetupDo::kCopy && menu.SetupsFull()) || (doing == MusicMenu::SetupDo::kDelete && only);
        Panel(canvas, kFrom + 20, y, kEnd - 20, y + 44, at);
        canvas.Text(kFrom + 42, y + 22, 18, off ? kDim : at ? kSelected : kText, menu.Asking() && doing == MusicMenu::SetupDo::kDelete ? "PRESS AGAIN TO DELETE IT" : kNames[i]);
    }
    const auto doing = MusicMenu::SetupDo(menu.SetupDoAt());
    const std::string says = doing == MusicMenu::SetupDo::kName ? "Only its name changes."
                             : doing == MusicMenu::SetupDo::kCopy ? (menu.SetupsFull() ? "20 setups are the most." : "A new one with the same music, for you to change. This one stays in use.")
                             : only ? "It's your only one, so it stays. RESET ALL MUSIC starts it again."
                             : used ? "It's the one in use: " + menu.UsedAfter(name) + " is used then. Playlists and favourites stay."
                                    : "Only this setup goes. Playlists and favourites stay.";
    Fit(canvas, kFrom + 22, bottom - 38, 16, menu.Asking() ? kText : kDim, says, kEnd - kFrom - 44);
}

// What START offers for a playlist, on top of the page
void DrawDoings(Canvas& canvas, const MusicMenu& menu)
{
    constexpr float kFrom = 400, kEnd = 880, kStep = 52;
    const auto doings = menu.Doings();
    const std::string id = menu.ListHere();
    const float bottom = 290 + kStep * float(doings.size()) + 70;
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(0, 0, 0, 170), IM_COL32(0, 0, 0, 170));
    canvas.Box(kFrom, 220, kEnd, bottom, IM_COL32(34, 34, 40, 255), IM_COL32(16, 16, 20, 255));
    canvas.Frame(kFrom, 220, kEnd, bottom, IM_COL32(120, 120, 120, 255));
    Fit(canvas, kFrom + 20, 254, 22, kWhite, menu.ListName(id), kEnd - kFrom - 40);
    for (size_t i = 0; i < doings.size(); ++i) {
        const float y = 286 + kStep * float(i);
        const bool at = int(i) == menu.DoAt(), off = (doings[i] == MusicMenu::Do::kUseIn && menu.PlayableIn(id).empty()) || (doings[i] == MusicMenu::Do::kCopy && menu.Full());
        constexpr const char* kNames[] = {"USE IT ON STAGES...", "CHANGE THE NAME", "MAKE A COPY", "DELETE"};
        Panel(canvas, kFrom + 20, y, kEnd - 20, y + 44, at);
        const bool sure = menu.Asking() && doings[i] == MusicMenu::Do::kDelete;
        canvas.Text(kFrom + 42, y + 22, 18, off ? kDim : at ? kSelected : kText, sure ? "PRESS AGAIN TO DELETE IT" : kNames[size_t(doings[i])]);
    }
    const auto doing = doings[size_t(menu.DoAt())];
    const size_t used = menu.UsedIn(id).size();
    const std::string says = doing == MusicMenu::Do::kUseIn ? (menu.PlayableIn(id).empty() ? (menu.SongsIn(id).empty() ? "It has no songs yet." : "None of its songs is there.") : "One stage, several or all of them at once.")
                             : doing == MusicMenu::Do::kName ? "It stays where it's used."
                             : doing == MusicMenu::Do::kCopy ? (menu.Full() ? "30 playlists are the most." : "A new one with the same songs, for you to change.")
                             : used ? "It's taken off the " + (used == 1 ? "place" : std::to_string(used) + " places") + " that it's used in."
                                    : "It isn't used anywhere.";
    // Other setups have it too: their places go back to normal with it.
    const auto others = doing == MusicMenu::Do::kDelete ? menu.SetupsWith(id) : std::vector<std::string>();
    Fit(canvas, kFrom + 22, bottom - (others.empty() ? 38.0f : 50.0f), 16, kDim, says, kEnd - kFrom - 44);
    if (!others.empty()) Fit(canvas, kFrom + 22, bottom - 26, 16, kSelected, "Also used in " + Listed(others, 2) + ": back to normal there too.", kEnd - kFrom - 44);
}

void DrawNaming(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    constexpr float kKey = 64, kGap = 8, kWide = 10 * kKey + 9 * kGap, kFrom = 640 - kWide / 2;
    canvas.Box(kFrom, 150, kFrom + kWide, 214, IM_COL32(30, 30, 36, 255), IM_COL32(14, 14, 18, 255));
    canvas.Frame(kFrom, 150, kFrom + kWide, 214, menu.Taken() ? kRed : kSelected);
    const bool empty = menu.Typed().empty();
    // Twenty wide letters are smaller, so that they end before the count does begin
    const std::string count = std::to_string(menu.Typed().size()) + " of " + std::to_string(kNameLength);
    const std::string& shown = empty ? menu.Suggested() : menu.Typed();
    const float size = 30 * std::min(1.0f, (kWide - 64 - canvas.Width(count, 16)) / std::max(1.0f, canvas.Width(shown, 30)));
    canvas.Text(kFrom + 24, 182, size, empty ? IM_COL32(80, 80, 86, 255) : kWhite, shown);
    // The width is that of the words with a mark after them, so that a space at the end shows.
    const float at = kFrom + 26 + (empty ? 0 : canvas.Width(menu.Typed() + "I", size) - canvas.Width("I", size));
    if (std::fmod(seconds, 1.0) < 0.6 && menu.Typed().size() < kNameLength) canvas.Box(at, 164, at + 3, 200, kSelected, kSelected);
    canvas.Text(kFrom + kWide - 20, 182, 16, kDim, count, 1);
    if (menu.Taken()) canvas.Text(kFrom, 238, 17, kRed, "There's one with this name already.");
    else if (empty) canvas.Text(kFrom, 238, 16, kDim, "With nothing typed it's called " + menu.Suggested() + ".");
    for (int row = 0; row < MusicMenu::kKeyRows; ++row)
        for (int column = 0; column < MusicMenu::kKeysInRow; ++column) {
            const float x = kFrom + (kKey + kGap) * float(column), y = 268 + (kKey + kGap) * float(row);
            const bool lit = row == menu.KeyRow() && column == menu.KeyColumn();
            canvas.Box(x, y, x + kKey, y + kKey, lit ? kSelected : IM_COL32(54, 54, 62, 255), lit ? IM_COL32(0xA8, 0x96, 0, 255) : IM_COL32(26, 26, 30, 255));
            canvas.Frame(x, y, x + kKey, y + kKey, IM_COL32(80, 80, 80, 255));
            const std::string key(1, MusicMenu::kKeys[row][column]);
            if (lit) canvas.Plain(x + kKey / 2, y + kKey / 2, 26, IM_COL32(20, 20, 20, 255), key, 0.5f);
            else canvas.Text(x + kKey / 2, y + kKey / 2, 26, kText, key, 0.5f);
        }
}

void DrawSongs(Canvas& canvas, const MusicMenu& menu, double seconds)
{
    // Songs for a playlist can't be playlists.
    const std::string& picking = menu.Picking();
    const auto tab = [&](int i) { return i >= MusicMenu::kPlaylists && !picking.empty() ? i + 1 : i; };
    Tabs(canvas, 112, [&](int i) { return std::string(kTabNames[tab(i)]); }, MusicMenu::kTabs - !picking.empty(), menu.AtTab() - (!picking.empty() && menu.AtTab() > MusicMenu::kPlaylists));
    if (menu.AtTab() == MusicMenu::kPlaylists) return DrawPicker(canvas, menu, seconds);
    const auto& entry = menu.Here();
    const auto used = picking.empty() ? menu.InUse(entry) : menu.SongsIn(picking);
    const auto normal = picking.empty() ? menu.Normal(entry) : std::nullopt;
    const Order order = picking.empty() ? menu.OrderHere(entry) : Order::kShuffle;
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
        canvas.Text(kLeft + 466, middle, 15, kSetColours[ShownSet(song.ref)], SetLabel(ShownSet(song.ref)));
        if (menu.Favourite(song.ref)) Heart(canvas, kLeft + 622, middle);
        if (never) Cross(canvas, kLeft + 622, middle);
        if (menu.Playing() == song.ref) Bars(canvas, kListEnd - 24, y + kListHigh - 7, seconds);
        else if (!song.seconds.empty()) canvas.Text(kListEnd - 34, middle, 16, kDim, Length(song.seconds[0]), 1);
        canvas.Box(kListEnd - 20, y + 8, kListEnd - 12, y + 29, kSetColours[ShownSet(song.ref)], kSetColours[ShownSet(song.ref)]);
    }

    SidePanel(canvas, kAside, kTop, kRight, kListBottom);
    constexpr float kRoom = kAsideEnd - kAsideIn;
    if (!rows.empty()) {
        const Picked& song = rows[size_t(menu.RowAt())];
        Fit(canvas, kAsideIn, 176, 24, kWhite, Capitals(song.name), kRoom);
        canvas.Text(kAsideIn, 202, 16, kSetColours[ShownSet(song.ref)], SetName(ShownSet(song.ref)));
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
        line("In", menu.ListsWith(song.ref));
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
    if (!picking.empty()) {
        Fit(canvas, kAsideIn, 474, 18, kWhite, menu.ListName(picking), 190);
        canvas.Text(kAsideEnd, 474, 16, kChanged, Songs(used.size()), 1);
        if (used.empty()) canvas.Text(kAsideIn, 506, 16, kText, "Nothing in it yet.");
        // The newest ones: that's where a song goes
        else Listed(canvas, 504, menu, used.size() > 5 ? SongList(used.end() - 5, used.end()) : used, 5);
        return;
    }
    const std::string list = menu.ListOf(entry);
    canvas.Text(kAsideIn, 474, 18, kWhite, entry.Theme() ? "THE THEME" : "PLAYS HERE");
    if (menu.AskedWith() == colours::Presses::kY) {
        canvas.Text(kAsideIn, 506, 17, kSelected, "PRESS AGAIN: SONGS OF ITS OWN", 0, kRoom);
        canvas.Text(kAsideIn, 536, 16, kText, std::string(entry.Theme() ? "This theme" : "This place") + " then has the songs of " + menu.ListName(list) + " with this change. The playlist itself stays as it is.", 0, kRoom);
        return;
    }
    if (menu.Asking()) {
        canvas.Text(kAsideIn, 506, 17, kSelected, "PRESS AGAIN: ONLY THIS ONE STAYS", 0, kRoom);
        canvas.Text(kAsideIn, 556, 16, kText, "Your " + std::to_string(used.size()) + " songs here would go.", 0, kRoom);
        canvas.Text(kAsideIn, 580, 16, kText, "Nothing has changed yet.");
        return;
    }
    if (!list.empty() && !any) Fit(canvas, kAsideEnd, 474, 16, kChanged, menu.ListName(list), 200, 1);
    else if (used.size() > 1 && !any) Fit(canvas, kAsideEnd, 474, 16, kChanged, std::to_string(used.size()) + " SONGS, " + kShortOrders[size_t(order)], 200, 1);
    if (any) {
        canvas.Text(kAsideEnd, 474, 16, kChanged, "RANDOM", 1);
        canvas.Text(kAsideIn, 506, 16, kText, "Any song but the short ones and those you never play. Add one, and only what you pick plays.", 0, kRoom);
    } else if (used.empty()) {
        canvas.Text(kAsideIn, 502, 16, kText, entry.Theme() ? "Not set yet" : Nothing(entry));
    } else {
        Listed(canvas, 504, menu, used, 5);
    }
    const bool ticked = !rows.empty() && std::ranges::find(used, rows[size_t(menu.RowAt())].ref) != used.end();
    if (used.size() < 2 && !any && !ticked) canvas.Text(canvas.Badge(kAsideIn, 580, "Y", kYellow), 580, 16, kDim, "adds a song: more than one can play.");
}

void DrawCopy(Canvas& canvas, const MusicMenu& menu)
{
    GroupTabs(canvas, menu, menu.CopyGroup());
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
    const std::string list = menu.CopyList().empty() ? menu.ListOf(here) : menu.CopyList();
    const auto used = menu.CopyList().empty() ? menu.InUse(here) : menu.PlayableIn(list);
    const Order order = menu.CopyList().empty() ? menu.OrderHere(here) : Order::kShuffle;
    const bool any = order == Order::kRandom;
    Fit(canvas, kAsideIn, 174, 17, kDim, menu.CopyList().empty() ? "FROM " + Called(here) : "PLAYLIST", kRoom);
    Fit(canvas, kAsideIn, 204, 22, kWhite, any ? "ANY SONG" : !list.empty() ? menu.ListName(list) : used.size() > 1 ? std::to_string(used.size()) + " SONGS" : "ONE SONG", 215);
    if (!menu.CopyList().empty()) canvas.Text(kAsideEnd, 204, 16, kChanged, Songs(used.size()), 1);
    else if (any || used.size() > 1) canvas.Text(kAsideEnd, 204, 16, kChanged, kShortOrders[size_t(order)], 1);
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
        Fit(canvas, kAsideIn, y, 16, more ? kDim : kText, more ? "and " + std::to_string(replaced.size() - i) + " more" : Called(*replaced[i]), 190);
        if (!more) Fit(canvas, kAsideEnd, y, 15, kDim, InUse(menu, *replaced[i], menu.InUse(*replaced[i])), 140, 1);
    }
    if (menu.Asking()) canvas.Text(canvas.Badge(kAsideIn, 600, "RT", kGrey), 600, 17, kSelected, menu.CopyList().empty() ? "PRESS AGAIN TO COPY" : "PRESS AGAIN TO USE IT THERE");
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
        const bool order = menu.InRows() && menu.AtRow() == MusicMenu::kOrderRow, themes = menu.InRows() && menu.AtRow() == MusicMenu::kThemesRow, theme = here.Theme();
        prompts.push_back({"A", kGreen, themes ? (menu.ThemesHere(here) == MusicMenu::Themes::kOn ? "TURN OFF" : "TURN ON") : everything ? "CHOOSE A SET" : !menu.Advanced() ? "ALL SONGS"
                                        : order ? "NEXT ORDER" : menu.InRows() || theme ? "CHOOSE SONGS" : "CHANGE"});
        if (!everything && (!menu.InUse(here).empty() || any)) prompts.push_back({"X", kBlue, playing ? "STOP" : "LISTEN"});
        if ((!menu.Advanced() || theme) && menu.CanOrder(here)) prompts.push_back({"LT", kGrey, "CHANGE ORDER"});
        if (menu.Asking()) prompts.push_back({"Y", kYellow, everything ? "PRESS AGAIN: ALL PLACES, OLD STAGES TOO" : "PRESS AGAIN: YOUR SONGS HERE GO", kSelected});
        else if (menu.Changed(here) || !menu.ThemesAsUsual(here))
            prompts.push_back({"Y", kYellow, everything ? "ALL BACK TO NORMAL" : theme ? "TAKE THE THEME AWAY" : menu.Advanced() ? "RESET THIS PLACE" : "BACK TO NORMAL"});
        if (menu.Advanced() && !everything && (!menu.InUse(here).empty() || any)) prompts.push_back({"RT", kGrey, "COPY TO..."});
        prompts.push_back({"START", kGrey, "SETUPS"});
        prompts.push_back({"B", kRed, menu.InRows() ? "BACK" : "DONE"});
    } else if (menu.Shown() == Page::kSetups) {
        canvas.Text(kLeft, 56, 38, kWhite, "SETUPS AND OPTIONS");
        DrawSetups(canvas, menu);
        const MusicSetups& setups = menu.Setups();
        const bool fresh = menu.SetupAt() >= int(setups.setups.size());
        if (menu.SetupDoAt() >= 0) {
            DrawSetupDoings(canvas, menu);
            prompts.push_back({"A", kGreen, menu.Asking() ? "PRESS AGAIN" : "CHOOSE", menu.Asking() ? kSelected : kText});
            prompts.push_back({"B", kRed, menu.Asking() ? "NO" : "BACK"});
        } else if (menu.InOptions()) {
            constexpr const char* kDoes[] = {"OPEN", "CHANGE", "RESET"};
            prompts.push_back({"A", kGreen, menu.Asking() ? "PRESS AGAIN" : kDoes[menu.OptionAt()], menu.Asking() ? kSelected : kText});
            prompts.push_back({"B", kRed, menu.Asking() ? "NO" : "BACK"});
        } else {
            if (fresh && !menu.SetupsFull()) prompts.push_back({"A", kGreen, "NAME IT"});
            if (!fresh && !menu.SetupsFixed() && setups.setups[size_t(menu.SetupAt())].name != setups.current) prompts.push_back({"A", kGreen, "USE THIS SETUP"});
            if (!fresh && !menu.SetupsFixed()) prompts.push_back({"Y", kYellow, "NAME, COPY, DELETE"});
            prompts.push_back({"B", kRed, "BACK"});
        }
    } else if (menu.Shown() == Page::kLists) {
        canvas.Text(kLeft, 56, 38, kWhite, "PLAYLISTS");
        const std::string id = menu.ListHere();
        const SongList in = menu.SongsIn(id);
        const bool yours = menu.Yours(id), song = menu.InSongs() && menu.SongAt() < int(in.size());
        const SongRef ref = song ? in[size_t(menu.SongAt())] : SongRef{};
        DrawPlaylists(canvas, menu, seconds);
        if (menu.DoAt() >= 0) {
            DrawDoings(canvas, menu);
            prompts.push_back({"A", kGreen, menu.Asking() ? "PRESS AGAIN" : "CHOOSE", menu.Asking() ? kSelected : kText});
            prompts.push_back({"B", kRed, menu.Asking() ? "NO" : "BACK"});
        } else {
            if (id.empty() && !menu.Full()) prompts.push_back({"A", kGreen, "MAKE ONE"});
            if (menu.InSongs() && !song) prompts.push_back({"A", kGreen, "ADD SONGS"});
            if (!menu.InSongs() && !id.empty() && (yours || !menu.SongsIn(id).empty())) prompts.push_back({"A", kGreen, yours ? "CHANGE" : "ITS SONGS"});
            if (playing && (!song || menu.Playing() == ref)) prompts.push_back({"X", kBlue, "STOP"});
            else if ((song && menu.Known(ref)) || (!menu.InSongs() && !menu.PlayableIn(id).empty())) prompts.push_back({"X", kBlue, "LISTEN"});
            if (song && yours) prompts.push_back({"Y", kYellow, "TAKE OUT"});
            if (song && yours && menu.SongAt() > 0) prompts.push_back({"LT", kGrey, "UP"});
            if (song && yours && menu.SongAt() + 1 < int(in.size())) prompts.push_back({"RT", kGrey, "DOWN"});
            if (!id.empty()) prompts.push_back({"START", kGrey, yours ? "USE, NAME, COPY, DELETE" : "USE, COPY"});
            prompts.push_back({"B", kRed, "BACK"});
        }
    } else if (menu.Shown() == Page::kNaming) {
        using NameFor = MusicMenu::NameFor;
        Fit(canvas, kLeft, 56, 34, kWhite, menu.Renaming() ? "A NEW NAME FOR " + menu.Suggested() : menu.NamedNow() == NameFor::kNewSetup ? "NAME THE NEW SETUP"
                                           : menu.NamedNow() == NameFor::kSetupCopy ? "NAME THE COPY OF " + menu.SetupNamed() : "NAME THE PLAYLIST", kRight - kLeft);
        DrawNaming(canvas, menu, seconds);
        prompts = {{"A", kGreen, "TYPE"}, {"X", kBlue, "ERASE"}, {"Y", kYellow, "SPACE"}, {"START", kGrey, "DONE"}, {"B", kRed, "CANCEL"}};
    } else if (menu.Shown() == Page::kSongs && menu.AtTab() == MusicMenu::kPlaylists) {
        Fit(canvas, kLeft, 56, 34, kWhite, "MUSIC FOR " + Called(here), kRight - kLeft);
        DrawSongs(canvas, menu, seconds);
        const std::string id = menu.ListHere();
        const bool used = !id.empty() && menu.ListOf(here) == id, any = menu.OrderHere(here) == Order::kRandom;
        if (id.empty()) {
            if (!menu.Full()) prompts.push_back({"A", kGreen, "NAME IT"});
        } else if ((!used || any) && !menu.PlayableIn(id).empty()) {
            prompts.push_back({"A", kGreen, menu.Asking() ? "PRESS AGAIN" : "USE IT HERE", menu.Asking() ? kSelected : kText});
        }
        if (used) prompts.push_back({"Y", kYellow, "NOT HERE ANY MORE"});
        if (playing || !menu.PlayableIn(id).empty()) prompts.push_back({"X", kBlue, playing ? "STOP" : "LISTEN"});
        prompts.push_back({"START", kGrey, "CHANGE PLAYLISTS"});
        prompts.push_back({"B", kRed, "BACK"});
    } else if (menu.Shown() == Page::kSongs) {
        constexpr const char* kSorted[] = {"SORTED BY NAME", "SORTED BY PLACE", "SORTED BY LENGTH"};
        const std::string sorted = kSorted[size_t(menu.SortNow())];
        const float words = kRight - canvas.Width(sorted, 16), badge = KeysShown() ? canvas.Width(KeyName("BACK"), 15) + 14 : canvas.Width(ButtonName("BACK"), 14) + 12;
        const float left = words - std::max(28.0f, badge) - 10;
        canvas.Text(words, 56, 16, kText, sorted);
        canvas.Badge(left, 56, "BACK", kGrey);
        Fit(canvas, kLeft, 56, 34, kWhite, "SONGS FOR " + (menu.Picking().empty() ? Called(here) : menu.ListName(menu.Picking())), left - kLeft - 20);
        DrawSongs(canvas, menu, seconds);
        const bool picking = !menu.Picking().empty();
        const auto used = picking ? menu.SongsIn(menu.Picking()) : menu.InUse(here);
        if (!menu.Rows().empty()) {
            const SongRef ref = menu.Rows()[size_t(menu.RowAt())].ref;
            const bool ticked = (picking || menu.OrderHere(here) != Order::kRandom) && std::ranges::find(used, ref) != used.end();
            const auto one = [&](const char* name, ImU32 colour, uint32_t button, const char* what) {
                const bool again = menu.AskedWith() == button;
                prompts.push_back({name, colour, again ? "PRESS AGAIN" : what, again ? kSelected : kText});
            };
            one("A", kGreen, colours::Presses::kA, !picking ? "PLAY ONLY THIS" : ticked ? "TAKE OUT" : "ADD");
            if (!picking && (!ticked || used.size() > 1 || menu.Changed(here))) one("Y", kYellow, colours::Presses::kY, ticked ? "TAKE OUT" : "ADD");
            prompts.push_back({"X", kBlue, menu.Playing() == ref ? "STOP" : "LISTEN"});
            prompts.push_back({"LT", kGrey, menu.Favourite(ref) ? "NOT A FAVOURITE" : "FAVOURITE"});
            prompts.push_back({"RT", kGrey, menu.Never(ref) ? "MAY PLAY AGAIN" : "NEVER PLAY"});
        }
        prompts.push_back({"B", kRed, "BACK"});
        constexpr const char* kJumps[] = {"NEXT LETTER", "NEXT PLACE", "TEN ON"};
        if (!menu.Rows().empty()) prompts.push_back({"", kGrey, kJumps[size_t(menu.SortNow())]});
    } else if (menu.Shown() == Page::kCopy) {
        Fit(canvas, kLeft, 56, 34, kWhite, menu.CopyList().empty() ? "COPY THE MUSIC OF " + Called(here) : "WHERE " + menu.ListName(menu.CopyList()) + " PLAYS", kRight - kLeft);
        DrawCopy(canvas, menu);
        const auto targets = menu.Targets();
        if (!targets.empty()) {
            prompts.push_back({"A", kGreen, menu.Ticked(*targets[size_t(menu.CopyAt())]) ? "UNTICK" : "TICK"});
            prompts.push_back({"X", kBlue, std::ranges::all_of(targets, [&](const auto* entry) { return menu.Ticked(*entry); }) ? "NONE OF THESE" : "ALL OF THESE"});
        }
        if (menu.Ticks()) prompts.push_back({"RT", kGrey, menu.Asking() ? "PRESS AGAIN" : menu.CopyList().empty() ? "COPY" : "USE IT THERE", menu.Asking() ? kSelected : kText});
        prompts.push_back({"B", kRed, menu.Asking() ? "NO" : "BACK"});
    } else if (menu.Shown() == Page::kSets) {
        canvas.Text(kLeft, 56, 38, kWhite, "MUSIC: " + here.name);
        DrawSets(canvas, menu, seconds);
        prompts.push_back(menu.Asking() ? Prompt{"A", kGreen, "PRESS AGAIN: YOUR CHOICE IN SOME PLACES GOES", kSelected} : Prompt{"A", kGreen, "USE THIS"});
        prompts.push_back({"X", kBlue, playing && menu.Playing()->set == menu.Set() ? "STOP" : "LISTEN"});
        prompts.push_back({"B", kRed, "BACK"});
    }
    Prompts(canvas, prompts);
}

}  // namespace sf3tsoereborn::menu
