// The colour menu without the game: parts, moving, sliders, undo, copy and paste, saving; reading a picture; the menu row's file.
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

#include "colours/colour_editor.h"
#include "colours/effects.h"
#include "colours/gis.h"
#include "colours/life_bars.h"
#include "colours/menu_row.h"
#include "colours/part_names.h"
#include "colours/tints.h"

using namespace sf3tsoereborn::colours;
using P = Presses;

static int failed = 0;
#define CHECK(x) ((x) ? void() : (void)(++failed, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

static FighterFiles Files()
{
    FighterFiles files;
    for (const int row : {0, 1, 2, 3, 4, 5, 6, 20}) {
        Look look{row, "", "", {}, nullptr, true, false, {}, -1, false};
        for (int i = 1; i < kColours; ++i) look.original[size_t(i)] = {uint8_t(31 - i % 16), uint8_t(31 - i % 16), uint8_t(31 - i % 16)};
        files.looks.push_back(std::move(look));
    }
    files.looks.back().original[1] = {31, 31, 31};
    files.changes[1][5] = {1, 2, 3};
    files.changes[20][5] = {1, 2, 3};
    return files;
}

// The chart: each has a name of its own, whites and blacks at the ends of the greys, and what was picked is found again.
static void Chart()
{
    std::set<std::string> names;
    for (int tint = 0; tint < kTints; ++tint) CHECK(names.insert(TintName(tint)).second);
    CHECK(TintName(TintAt(kGreyRow, 0)) == "WHITE" && TintName(TintAt(kGreyRow, kTintColumns - 1)) == "BLACK" && TintSample(TintAt(kGreyRow, 0)) == (Colour{31, 31, 31}));
    for (int column = 0; column < kTintColumns; ++column) {
        const Colour grey = TintSample(TintAt(kGreyRow, column));
        CHECK(grey.red == grey.green && grey.green == grey.blue && (column == 0 || grey.red < TintSample(TintAt(kGreyRow, column - 1)).red));
    }
    std::vector<Colour> shades;
    for (int i = 0; i < 14; ++i) shades.push_back({uint8_t(30 - 2 * i), uint8_t(28 - 2 * i), uint8_t(27 - 2 * i)});
    CHECK(!FindTones(shades, shades, false) && !FindTones({}, {}, false));
    std::vector<Colour> dark;
    for (int i = 0; i < 8; ++i) dark.push_back({uint8_t(12 - i), uint8_t(11 - i), uint8_t(12 - i)});
    for (const auto& part : {shades, dark})
        for (const bool glows : {false, true})
            for (int light = 0; light < kTints; light += 7)
                for (int shadow = 0; shadow < kTints; shadow += 31) {
                    const auto dyed = TwoTone(part, light, shadow, glows);
                    const auto found = FindTones(part, dyed, glows);
                    CHECK(found && TwoTone(part, found->first, found->second, glows) == dyed);  // near black some look the same
                }
    auto mixed = TwoTone(shades, TintAt(kBrightRow, 0), TintAt(kBrightRow, 16), false);
    mixed[0].green = 25;
    CHECK(!FindTones(shades, mixed, false));

    // The suits
    std::array<Colour, kColours> plain{};
    for (int i = 1; i < kColours; ++i) plain[size_t(i)] = shades[size_t(i) % shades.size()];
    for (const Gi& gi : kGis) {
        for (const int tint : {gi.top, gi.top_shadow, gi.trousers, gi.trousers_shadow}) CHECK(tint >= 0 && tint < kTints);
        const auto worn = InGi(plain, plain, gi);
        CHECK(worn != plain && worn[16] == plain[16] && worn[17] == plain[17] && std::equal(worn.begin() + 32, worn.end(), plain.begin() + 32));
    }
    CHECK(TintName(kGis[0].top) == "BRIGHT RED" && TintName(kGis[0].top_shadow) == "DEEP RED" && TintName(kGis[5].top) == "WHITE");
}

// The two sliders: nothing at 0, never turned around, and found again from the colours alone.
static void Sliders()
{
    std::vector<Colour> shades;
    for (int i = 0; i < 14; ++i) shades.push_back({uint8_t(30 - 2 * i), uint8_t(24 - i), uint8_t(18 - i)});
    CHECK(Adjusted({9, 20, 3}, {}) == (Colour{9, 20, 3}));
    const Colour grey = Adjusted({30, 10, 4}, {0, -kMostAdjust}), strong = Adjusted({22, 14, 10}, {0, 6});
    CHECK(std::abs(grey.red - grey.green) <= 1 && std::abs(grey.green - grey.blue) <= 1 && strong.red > 22 && strong.blue < 10);
    CHECK(Adjusted({0, 0, 0}, {kMostAdjust, kMostAdjust}) == (Colour{0, 0, 0}));  // outlines stay black
    for (int by = -kMostAdjust; by < kMostAdjust; ++by) {
        CHECK(Brightness(Adjusted({16, 12, 8}, {by, 0})) <= Brightness(Adjusted({16, 12, 8}, {by + 1, 0})));
        for (int light = 0; light < 31; ++light) {
            const auto a = uint8_t(light), b = uint8_t(light + 1);
            CHECK(Brightness(Adjusted({a, a, a}, {by, 0})) <= Brightness(Adjusted({b, b, b}, {by, 0})));
        }
    }
    for (const Dye dye : {Dye{}, Dye{-1, -1, {3, 0}}, Dye{-1, -1, {-4, 5}}, Dye{75, 75, {0, 0}}, Dye{75, 75, {-3, 4}}, Dye{90, 130, {2, -3}}, Dye{TintAt(kGreyRow, 3), TintAt(kGreyRow, 3), {1, 0}}}) {
        const auto dyed = Dyed(shades, dye, false);
        const auto found = FindDye(shades, dyed, false);
        CHECK(found && Dyed(shades, *found, false) == dyed);
    }
    auto odd = shades;
    odd[3] = {0, 31, 0};
    CHECK(!FindDye(shades, odd, false));
}

// Three rows of looks, the packs' kept apart from the original ones; Gill has two.
static void Looks()
{
    FighterFiles files;
    for (int i = 0; i < kLooks; ++i) {
        Look look;
        look.row = RowOfLook(i), look.there = i / kLooksEach != 1;  // without the first pack
        for (int c = 1; c < kColours; ++c) look.original[size_t(c)] = {uint8_t(i), uint8_t(31 - c / 2), 9};
        files.looks.push_back(look);
    }
    Editor e(3);
    e.Loaded(files);
    const auto press = [&](uint32_t b) { return e.Press(b, b); };
    press(P::kA), press(P::kRight), press(P::kRight), press(P::kDown);
    CHECK(e.Button() == 16 && e.Row() == RowOfLook(16) && IsPackRow(e.Row()) && !e.Current().IsEffect() && !e.HasOwnLook(16));
    press(P::kDown);
    CHECK(e.Button() == 23 && IsCustom(e.Button()) && !e.HasOwnLook(23));
    press(P::kDown);
    CHECK(e.Button() == 2);
    press(P::kUp), press(P::kUp), press(P::kLeft), press(P::kLeft), press(P::kLeft);
    CHECK(e.Button() == 20);
    // The second step: a button for each slider, and the same one back to the chart
    press(P::kA), press(P::kA), press(P::kA);
    CHECK(e.On() == Editor::Screen::kColour && e.OnAdjust() == 0);
    press(P::kLB);
    CHECK(e.OnAdjust() == 1);
    press(P::kLeft), press(P::kLeft), press(P::kUp), press(P::kDown), press(P::kRB), press(P::kRight);
    CHECK(e.OnAdjust() == 2 && e.PieceAdjust() == (Adjust{-2, 1}) && e.Unsaved() && e.PieceTones() == (Editor::Tones{-1, -1}));
    press(P::kRT);
    CHECK(e.OnAdjust() == 2 && !e.OnShadow());
    press(P::kRB);
    CHECK(e.OnAdjust() == 0);
    press(P::kLB), press(P::kLB);
    CHECK(e.OnAdjust() == 0);
    press(P::kRight);
    CHECK(e.PieceTones().light >= 0 && e.PieceAdjust() == (Adjust{-2, 1}));  // another colour, just as dark
    const Palette made = e.Own();
    CHECK(press(P::kStart) == Editor::Wish::kNothing && e.On() == Editor::Screen::kPieces && e.Own() == made);
    CHECK(press(P::kStart) == Editor::Wish::kSave && e.AllChanges().contains(RowOfLook(20)) && !e.AllChanges().contains(6));
    e.Saved(true);
    CHECK(e.On() == Editor::Screen::kPick);
    press(P::kA), press(P::kA);
    CHECK(e.Own() == made && e.PieceTones().light >= 0);  // what was made is there again, and so is how
    press(P::kX);
    CHECK(e.Own() == e.Original() && e.PieceAdjust() == Adjust{} && e.On() == Editor::Screen::kColour);
    press(P::kA);
    // A pack's whole look on an original button is that look, also when nothing of it was changed.
    press(P::kB), press(P::kDown), press(P::kA);
    Editor c(3);
    c.Loaded(files);
    for (const uint32_t b : {P::kA, P::kDown, P::kBack, P::kDown, P::kRight}) c.Press(b, b);
    CHECK(c.Button() == 22 && !c.HasOwnLook(22) && c.Press(P::kStart, P::kStart) == Editor::Wish::kSaveLook && c.Own() == files.looks[14].original && c.HasOwnLook(22) && c.AllChanges().contains(RowOfLook(22)));

    Editor gill(0);
    for (size_t i = 2; i < size_t(kPacks * kLooksEach); ++i) files.looks[i].there = false;
    gill.Loaded(files);
    gill.Press(P::kA, 0);
    gill.Press(P::kRight, 0);
    CHECK(gill.Button() == 1);
    gill.Press(P::kRight, 0);
    CHECK(gill.Button() == 0);
    gill.Press(P::kDown, 0);
    CHECK(gill.Button() == 21);
    gill.Press(P::kLeft, 0);
    CHECK(gill.Button() == 27);
    gill.Press(P::kDown, 0);
    CHECK(gill.Button() == 1);
}

// The two steps: what every button does in each.
static void Steps()
{
    using Screen = Editor::Screen;
    using Wish = Editor::Wish;
    const auto fresh = [] {
        Editor e(2);
        e.Loaded(Files());
        for (int i = 0; i < 3; ++i) e.Press(P::kA, 0);
        return e;
    };
    Editor e = fresh();
    const auto press = [&](uint32_t b) { return e.Press(b, b); };
    const Palette plain = e.Own();
    // Parts are in two columns: every direction, and around the edges
    CHECK(e.On() == Screen::kPieces && e.Pieces().size() == 8 && e.PieceAt() == 0);
    press(P::kRight), CHECK(e.PieceAt() == 1);
    press(P::kDown), CHECK(e.PieceAt() == 3);
    press(P::kLeft), CHECK(e.PieceAt() == 2);
    press(P::kUp), press(P::kUp), CHECK(e.PieceAt() == 6);
    press(P::kDown), CHECK(e.PieceAt() == 0);
    for (const uint32_t b : {P::kLB, P::kRB, P::kLT, P::kRT, P::kBack}) CHECK(press(b) == Wish::kNothing && e.On() == Screen::kPieces && e.PieceAt() == 0 && e.Own() == plain);
    // Nothing changed: Start and B only go, and All Original has nothing to ask
    press(P::kX), CHECK(e.On() == Screen::kPieces && !e.Notice().empty());
    CHECK(press(P::kStart) == Wish::kNothing && e.On() == Screen::kPick);
    press(P::kA), press(P::kB), CHECK(e.On() == Screen::kPick);
    // B takes back only this part, from anywhere in its step
    press(P::kA), press(P::kRight), press(P::kA), press(P::kRight), press(P::kA);
    const Palette top = e.Own();
    CHECK(top != plain && e.On() == Screen::kPieces && e.PieceAt() == 1);
    for (const uint32_t slider : {uint32_t(0), uint32_t(P::kLB), uint32_t(P::kRB)}) {
        press(P::kDown), press(P::kA), press(P::kRight), press(slider), press(P::kRight), press(P::kRight);
        CHECK(e.Own() != top && e.PieceAt() == 3 && e.Before() == top);
        press(P::kB);
        CHECK(e.On() == Screen::kPieces && e.Own() == top && e.PieceAt() == 3);
        press(P::kUp);
    }
    // Which parts were changed. The whole suit is, once both of its parts are.
    const auto place = [&](const char* name) { return int(std::ranges::find(e.Pieces(), std::string(name), &Piece::name) - e.Pieces().begin()); };
    CHECK(e.Differs(place("TOP"), plain) && !e.Differs(place("TROUSERS"), plain) && !e.Differs(place("WHOLE SUIT"), plain) && e.NotSaved() == (std::vector<std::string>{"TOP"}));
    press(P::kLeft), press(P::kDown), press(P::kA), press(P::kRight), press(P::kStart);
    CHECK(e.Differs(place("WHOLE SUIT"), plain) && e.NotSaved() == (std::vector<std::string>{"WHOLE SUIT"}));
    // Up and down stop at the edges of the chart, left and right go around; nothing there changes the part or the slider
    press(P::kA);
    for (int i = 0; i < 40; ++i) press(P::kDown);
    CHECK(e.ChartRow() == kTintRows - 1 && e.OnAdjust() == 0 && e.PieceAt() == 2);
    for (int i = 0; i < 40; ++i) press(P::kUp);
    CHECK(e.ChartRow() == 0);
    for (int i = 0; i <= kTintColumns; ++i) press(P::kRight);
    CHECK(e.ChartRow() == 0 && e.ChartColumn() == 1);
    for (const uint32_t b : {P::kY, P::kLT, P::kBack}) press(b), CHECK(e.On() == Screen::kColour);
    press(P::kLB);
    for (int i = 0; i < 30; ++i) press(P::kRight);
    CHECK(e.PieceAdjust().brightness == kMostAdjust);
    for (int i = 0; i < 50; ++i) press(P::kLeft);
    CHECK(e.PieceAdjust() == (Adjust{-kMostAdjust, 0}));
    press(P::kX);  // only this part, and both sliders
    CHECK(e.PieceAdjust() == Adjust{} && !e.Differs(2, plain) && e.Differs(1, plain));
    press(P::kA);
    // Leaving asks, and so does putting all of them back
    press(P::kB), CHECK(e.On() == Screen::kLeave);
    press(P::kB), CHECK(e.On() == Screen::kPieces && e.Unsaved());
    press(P::kX), CHECK(e.On() == Screen::kReset);
    press(P::kA), CHECK(e.On() == Screen::kPieces && e.Unsaved());  // the first answer keeps them
    press(P::kX), press(P::kB), CHECK(e.On() == Screen::kPieces && e.Unsaved());
    press(P::kX), press(P::kDown), press(P::kA), CHECK(e.On() == Screen::kPieces && e.Own() == plain && !e.Unsaved());
    // Out without saving
    press(P::kA), press(P::kRight), press(P::kA), press(P::kB), press(P::kDown);
    CHECK(press(P::kA) == Wish::kNothing && e.On() == Screen::kPick && e.Own() == plain);
    // When it can't be saved, nothing is lost
    press(P::kA), press(P::kA), press(P::kRight), press(P::kA);
    CHECK(press(P::kStart) == Wish::kSave);
    e.Saved(false);
    CHECK(e.On() == Screen::kPieces && e.Unsaved());

    // Any buttons in any order: always on a real part and a real colour
    e = fresh();
    uint32_t seed = 7;
    for (int i = 0; i < 200000; ++i) {
        seed = seed * 1103515245 + 12345;
        const Wish wish = press(1u << (seed >> 16) % 14);
        if (wish == Wish::kLoad) e.Loaded(Files());
        if (wish == Wish::kClose) e = fresh();
        if (wish == Wish::kSave || wish == Wish::kSaveLook) e.Saved(seed & 1 << 30);
        if (e.On() != Screen::kPieces && e.On() != Screen::kColour && e.On() != Screen::kReset && e.On() != Screen::kLeave) continue;
        CHECK(e.PieceAt() >= 0 && (e.Pieces().empty() || e.PieceAt() < int(e.Pieces().size())) && e.ChartRow() >= 0 && e.ChartRow() < kTintRows && e.ChartColumn() >= 0 && e.ChartColumn() <= kTintColumns);
    }
}

// Every fighter's parts have names of their own, and no colour is in two of them unless one part holds the other.
static void Names()
{
    for (int fighter = kFirstFighter; fighter < kFighters; ++fighter) {
        const auto parts = NamedParts(fighter);
        CHECK(!parts.empty() || fighter == 0 || fighter == 2 || fighter == 11 || fighter == 12 || fighter == 14);
        Editor e(fighter);
        e.Loaded(Files());
        for (int i = 0; i < 3; ++i) e.Press(P::kA, 0);
        std::set<std::string> names;
        for (const Piece& piece : e.Pieces()) {
            CHECK(names.insert(piece.name).second && !piece.colours.empty() && piece.name.size() <= 20);
            CHECK(fighter == 0 || !piece.name.starts_with("PART "));
            const std::set<int> own(piece.colours.begin(), piece.colours.end());
            CHECK(own.size() == piece.colours.size() && *own.begin() >= 1 && *own.rbegin() < kColours);
            for (const Piece& other : e.Pieces()) {
                const std::set<int> theirs(other.colours.begin(), other.colours.end());
                std::vector<int> both;
                std::ranges::set_intersection(own, theirs, std::back_inserter(both));
                CHECK(both.empty() || both.size() == own.size() || both.size() == theirs.size());
            }
        }
    }
}

int main()
{
    Chart();
    Sliders();
    Looks();
    Steps();
    Names();
    const auto parts = FindParts(Files().looks[0].original);
    CHECK(parts.size() == 4 && parts[0].first == 1 && parts[0].last == 15 && parts[3].last == 63);
    for (int fighter : {2, 11, 12, 14}) {  // by hand: all boxes, each once
        int next = 1;
        for (const Part part : FindParts({}, fighter)) CHECK(part.first == next && part.last >= part.first), next = part.last + 1;
        CHECK(next == 64);
    }

    Editor e(2);
    e.Loaded(Files());
    const auto press = [&](uint32_t b, uint32_t held = 0) { return e.Press(b, b | held); };
    // A fighter, then a button, then his list. Nothing changes the button there.
    CHECK(!e.HasOwn() && !e.OnList());
    press(P::kA);
    CHECK(e.PickStep() == Editor::Step::kButton && e.Button() == 0 && !e.HasOwnLook(0) && e.HasOwnLook(1));
    press(P::kRight);
    CHECK(e.Button() == 1 && e.HasOwn() && e.Own()[5] == (Colour{1, 2, 3}));
    press(P::kLeft), press(P::kA);
    CHECK(e.OnList() && e.Order() == (std::vector<int>{0, 7}));
    for (const uint32_t b : {P::kRight, P::kLeft, P::kBack, P::kStart}) CHECK(press(b) == Editor::Wish::kNothing && e.Button() == 0 && !e.HasCopy());
    // The easy screen: a part, and its colour, which shows right away.
    press(P::kA);
    CHECK(e.On() == Editor::Screen::kPieces && e.Pieces().size() == 8 && e.Pieces()[0].name == "WHOLE SUIT");
    CHECK(std::ranges::count(e.Pieces()[3].colours, kBelt) == 0 && e.Pieces()[4].colours[0] == kBlack && e.Pieces()[5].colours[0] == kBelt);
    press(P::kA);
    CHECK(press(P::kRT) == Editor::Wish::kNothing && !e.OnShadow());  // no shadows without a colour
    press(P::kRight);
    CHECK(e.PieceTones() == (Editor::Tones{TintAt(kBrightRow, 0), TintAt(kBrightRow, 0)}) && e.Own()[2].red > e.Own()[2].green && e.Own()[20].red > e.Own()[20].green && e.Own()[34] == e.Original()[34]);
    CHECK(e.Own()[16] == e.Original()[16]);
    press(P::kRT);
    for (int i = 0; i < 16; ++i) press(P::kRight);
    CHECK(e.OnShadow() && e.PieceTones() == (Editor::Tones{TintAt(kBrightRow, 0), TintAt(kBrightRow, 16)}) && e.Own()[15].blue > e.Own()[15].red && e.Own()[2].red > e.Own()[2].blue);
    press(P::kA), press(P::kA);  // back on it, both tones are found again
    CHECK(e.PieceTones() == (Editor::Tones{TintAt(kBrightRow, 0), TintAt(kBrightRow, 16)}) && !e.OnShadow() && e.ChartColumn() == 1);
    press(P::kLeft);
    CHECK(e.PieceTones() == (Editor::Tones{-1, -1}) && !e.Unsaved());
    // His hair and his belt share their black in the game. Coloured hair leaves the belt black.
    press(P::kA), press(P::kDown), press(P::kDown), press(P::kA), press(P::kRight), press(P::kA);
    CHECK(press(P::kStart) == Editor::Wish::kSave && e.AllChanges().at(0).contains(kBlack) && e.AllChanges().at(0).at(kBelt) == e.Original()[kBelt]);
    e.Saved(true);
    CHECK(e.On() == Editor::Screen::kPick && e.OnList() && e.HasOwn());
    // Copied to another button, and put back
    press(P::kB), press(P::kBack);
    CHECK(e.HasCopy());
    press(P::kRight), press(P::kRight);
    CHECK(press(P::kStart) == Editor::Wish::kSaveLook && e.AllChanges().at(2) == e.AllChanges().at(0));
    press(P::kLeft), press(P::kLeft), press(P::kA);
    press(P::kA), press(P::kX), press(P::kDown), press(P::kA);
    CHECK(!e.HasOwn() || e.Own() == e.Original());
    press(P::kStart);
    e.Saved(true);
    CHECK(!e.AllChanges().contains(0));
    // A ready-made suit leaves his skin alone.
    press(P::kY);
    CHECK(e.On() == Editor::Screen::kGi && e.Own()[2] != e.Original()[2] && e.Own()[34] == e.Original()[34] && e.Own()[17] == e.Original()[17]);
    press(P::kLeft);
    CHECK(e.GiAt() == int(std::size(kGis)) - 1);
    press(P::kB);
    CHECK(e.On() == Editor::Screen::kPick && !e.Unsaved());
    // Every single shade, from the first part
    press(P::kA), press(P::kY);
    CHECK(e.On() == Editor::Screen::kBoxes && e.Selected().first == 2 && e.Selected().last == 15);
    // A tint changes the whole part, keeps light and dark in order, and one undo takes all of it back.
    press(P::kA);
    CHECK(e.Tint() == -1 && !e.Unsaved());
    for (int i = 0; i < 11; ++i) press(P::kRight);  // the first press goes into the chart
    for (int i = 0; i < kBrightRow; ++i) press(P::kDown);
    CHECK(e.SliderText(Editor::kTint) == "BRIGHT GREEN");
    CHECK(e.Own()[2].green > e.Own()[2].red && Brightness(e.Own()[2]) > Brightness(e.Own()[15]) && e.Own()[34] == e.Original()[34]);
    CHECK(e.Unsaved() && e.CanUndo());
    press(P::kRB);
    CHECK(e.Comparing());
    press(0);
    CHECK(!e.Comparing());
    press(P::kLB);
    CHECK(!e.Unsaved() && !e.CanUndo() && e.Tint() == -1);
    // The chart: around the sides, and down out of it to the sliders and back.
    press(P::kLeft);
    press(P::kLeft);
    CHECK(e.Tint() == kTintColumns - 1);
    for (int i = 0; i < kTintRows; ++i) press(P::kDown);
    CHECK(e.SliderAt() == Editor::kRed && e.SliderText(Editor::kTint) == "PINK BLACK");
    press(P::kUp);
    CHECK(e.SliderAt() == Editor::kTint && e.SliderText(Editor::kTint) == "PINK BLACK");
    press(P::kLB);
    CHECK(!e.Unsaved());
    // There and back on a slider loses nothing.
    press(P::kDown);
    for (int i = 0; i < 40; ++i) press(P::kRight);
    for (int i = 0; i < 31; ++i) press(P::kLeft);
    CHECK(!e.Unsaved());
    // One box: the numbers stop at 0 and 31.
    press(P::kB);
    press(P::kRT);
    CHECK(e.Selected().first == e.Selected().last);
    press(P::kA);
    press(P::kDown);
    for (int i = 0; i < 40; ++i) press(P::kRight);
    CHECK(e.Own()[2].red == 31 && e.SliderText(Editor::kRed) == "31");
    for (int i = 0; i < 40; ++i) press(P::kLeft);
    CHECK(e.Own()[2].red == 0);
    // Copy, move, paste, back to the original
    press(P::kX);
    press(P::kB);
    press(P::kRight);
    press(P::kY);
    CHECK(e.Own()[3] == e.Own()[2]);
    press(P::kBack);
    CHECK(e.Own()[3] == e.Original()[3]);
    // Leaving asks; Save keeps only what's different, and leaves the other buttons' colours.
    press(P::kB);
    CHECK(e.On() == Editor::Screen::kPieces);
    press(P::kB);
    CHECK(e.On() == Editor::Screen::kLeave);
    press(P::kB);
    CHECK(e.On() == Editor::Screen::kPieces);
    press(P::kB);
    CHECK(press(P::kA) == Editor::Wish::kSave);
    CHECK(e.AllChanges().at(0).size() == 1 && e.AllChanges().at(1).size() == 1);
    e.Saved(true);
    CHECK(e.On() == Editor::Screen::kPick && e.HasOwn() && !e.Unsaved());
    // The suit goes over to Ken, and nothing else of Ryu's.
    press(P::kB), press(P::kBack), press(P::kB);
    CHECK(e.PickStep() == Editor::Step::kFighter);
    for (int i = 0; i < 30 && e.Fighter() != 11; ++i) CHECK(press(P::kDown) == Editor::Wish::kLoad);
    e.Loaded(Files());
    press(P::kA);
    CHECK(e.HasCopy() && press(P::kStart) == Editor::Wish::kSaveLook);
    for (const auto& [number, colour] : e.AllChanges().at(0)) CHECK((number >= 2 && number <= 15) || (number >= 18 && number <= 31));
    press(P::kB);
    for (int i = 0; i < 30 && e.Fighter() != 2; ++i) press(P::kUp);
    e.Loaded(Files());
    CHECK(press(P::kDown) == Editor::Wish::kLoad && e.Fighter() == 3);
    CHECK(press(P::kB) == Editor::Wish::kClose);

    // Every tint has a name of its own, keeps the order of light and dark, and WHITE and BLACK are what they say.
    std::vector<std::string> names;
    for (int tint = 0; tint < kTints; ++tint) {
        names.push_back(TintName(tint));
        int last = 32;
        for (int light = 31; light >= 0; --light) {
            const auto part = uint8_t(light);
            const int now = Brightness(Tinted({part, part, part}, tint));
            CHECK(now <= last);
            last = now;
        }
    }
    std::ranges::sort(names);
    CHECK(std::ranges::adjacent_find(names) == names.end());
    CHECK(Tinted({31, 0, 0}, TintAt(kGreyRow, 0)).red == Tinted({31, 0, 0}, TintAt(kGreyRow, 0)).green);
    CHECK(Brightness(Tinted({31, 31, 31}, TintAt(kGreyRow, kTintColumns - 1))) < 14);

    // A black part can still be given any colour.
    const Colour black[] = {{0, 0, 0}, {6, 6, 6}, {8, 8, 8}};
    CHECK(TintedPart(black, TintAt(kBrightRow, 0), false)[0].red > 8 && TintedPart(black, TintAt(kBrightRow, 0), false)[2].red > TintedPart(black, TintAt(kBrightRow, 0), false)[0].red);

    // Effects come after the buttons, start on the part that shows, and stay white in the middle.
    Editor h(2);
    FighterFiles files = Files();
    auto shown = std::make_shared<Picture>();
    shown->dots[40] = 9;
    files.looks.back().picture = shown;
    files.looks.back().stands = false;
    files.looks.back().glows = true;
    h.Loaded(files);
    h.Press(P::kA, 0);
    h.Press(P::kA, 0);
    h.Press(P::kUp, 0);
    CHECK(h.Row() == 20 && h.Current().IsEffect() && h.HasOwn() && h.Own()[5] == (Colour{1, 2, 3}));
    h.Press(P::kA, 0);
    CHECK(h.Pieces()[0].name == "EVERYTHING");
    h.Press(P::kY, 0);
    CHECK(h.Selected().first <= 40 && h.Selected().last >= 40);
    CHECK(Tinted({31, 31, 31}, TintAt(kDeepRow, 0), true) == (Colour{31, 31, 31}) && Tinted({31, 31, 31}, TintAt(kDeepRow, 0)) != (Colour{31, 31, 31}));
    h.Press(P::kB, 0);
    h.Loaded(Files());
    CHECK(h.Row() == 0);  // another fighter has other effects
    // Two effects in one row: each has its own colours of it, and a change also goes to the other row that it has.
    FighterFiles shares = Files();
    auto low = std::make_shared<Picture>(), high = std::make_shared<Picture>();
    for (size_t i = 3; i <= 9; ++i) low->dots[i] = 1;
    high->dots[40] = high->dots[41] = 1;
    shares.changes.clear();
    shares.looks.back() = {20, "", "LOW", shares.looks.back().original, low, false, true, {}, 21, true};
    shares.looks.push_back({20, "", "HIGH", shares.looks.back().original, high, false, true, {}, -1, true});
    Editor two_effects(2);
    two_effects.Loaded(shares);
    two_effects.Press(P::kA, 0);
    two_effects.Press(P::kA, 0);
    two_effects.Press(P::kUp, 0);
    two_effects.Press(P::kUp, 0);
    CHECK(two_effects.Current().what == "LOW" && two_effects.Parts().size() == 1 && two_effects.Parts()[0].first == 3 && two_effects.Parts()[0].last == 9);
    two_effects.Press(P::kA, 0);
    two_effects.Press(P::kY, 0);
    two_effects.Press(P::kRT, 0);
    for (int i = 0; i < 50; ++i) two_effects.Press(P::kRight, 0), CHECK(two_effects.Box() >= 3 && two_effects.Box() <= 9);
    two_effects.Press(P::kRT, 0);
    two_effects.Press(P::kA, 0);
    two_effects.Press(P::kRight, 0);
    CHECK(two_effects.Press(P::kStart, 0) == Editor::Wish::kSave);
    CHECK(two_effects.AllChanges().at(20) == two_effects.AllChanges().at(21) && !two_effects.AllChanges().at(20).contains(40));
    CHECK(two_effects.HasOwn(two_effects.Looks()[7]) && !two_effects.HasOwn(two_effects.Looks()[8]));
    for (int fighter = kFirstFighter; fighter < kFighters; ++fighter) {
        std::vector<std::string> names;
        Changes all;
        for (const Effect& effect : EffectsOf(fighter)) {
            CHECK(effect.row == kNoRow || (effect.row >= kFirstEffect && effect.row < kEndEffects) || (effect.row >= kFirstShared && effect.row < kEndShared));
            names.push_back(effect.name);
            if (effect.row != kNoRow) all[effect.row][1] = {1, 2, 3};
        }
        CHECK(names.size() >= 6 && names.size() <= 12);  // what the screen has room for
        std::ranges::sort(names);
        CHECK(std::ranges::adjacent_find(names) == names.end());
        CHECK(FromText(ToText(all)) == all);
    }

    // The switch for the other player's colours
    Editor g(2, false);
    g.Loaded(Files());
    CHECK(!g.ShowsOther() && press(0) == Editor::Wish::kNothing);
    CHECK(g.Press(P::kX, P::kX) == Editor::Wish::kNothing && !g.ShowsOther());  // X was it before
    CHECK(g.Press(P::kBack, P::kBack) == Editor::Wish::kNothing && !g.ShowsOther());
    CHECK(g.Press(P::kBackTap, 0) == Editor::Wish::kSaveShow && g.ShowsOther() && g.Press(P::kBackTap, 0) == Editor::Wish::kSaveShow && !g.ShowsOther());
    g.SetShowsOther(true);  // in the Esc menu, over this one: the next tap goes on from there
    CHECK(g.ShowsOther() && g.Press(P::kBackTap, 0) == Editor::Wish::kSaveShow && !g.ShowsOther());
    // On the next page Back copies a look, and letting go of it does nothing more.
    g.Press(P::kA, 0);
    CHECK(g.Press(P::kBack, P::kBack) == Editor::Wish::kNothing && g.HasCopy() && g.Press(P::kBackTap, 0) == Editor::Wish::kNothing);
    CHECK(!g.ShowsOther() && !g.Notice().empty());
    {
        // What counts as Back alone
        P presses;
        const P::Time now{};
        constexpr uint16_t kStart = 0x10, kBack = 0x20, kA = 0x1000;
        const auto tapped = [&](std::initializer_list<int> held) {
            bool any = false;
            for (const int buttons : held) presses.Read({uint16_t(buttons), 0, 0, 0, 0}, now), any |= presses.BackTapped();
            return any;
        };
        CHECK(tapped({kBack, kBack, 0}) && !tapped({0, 0}));
        CHECK(!tapped({kBack, kBack | kStart, kBack, 0}) && !tapped({kStart, kBack | kStart, kBack, 0}) && !tapped({kBack, kBack | kA, 0}) && !tapped({kA, 0}));
        presses.Read({kBack, 0, 0, 0, 0}, now);  // then Start: the Esc menu has the controller until everything is let go
        presses.Forget();
        CHECK(!tapped({0, 0}) && tapped({kBack, 0}));
    }

    // Boxes: from any box, any direction ends on a real box.
    Editor f(3);
    f.Loaded(Files());
    f.Press(P::kA, 0);
    f.Press(P::kA, 0);
    f.Press(P::kA, 0);
    f.Press(P::kY, 0);
    f.Press(P::kRT, 0);
    for (int i = 0; i < 4000; ++i) {
        f.Press(1u << (i * 7 % 13 % 4), 0);
        CHECK(f.Box() >= 1 && f.Box() < kColours);
    }

    // A held direction repeats; a button doesn't.
    P presses;
    const P::Time start{};
    int moves = 0, others = 0;
    for (int ms = 0; ms < 1000; ms += 16) {
        const uint32_t now = presses.Read({0x1001, 0, 0, 0, 0}, start + std::chrono::milliseconds(ms));
        moves += (now & P::kUp) != 0, others += (now & P::kA) != 0;
    }
    CHECK(moves > 6 && others == 1);

    // One picture with one 8 by 8 square: 63 dots of colour 5 by "again", then one of colour 9.
    std::vector<uint8_t> file{4, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0x24, 5, 0x80, 60, 9};
    const auto picture = ReadPicture(file, 0);
    CHECK(picture && picture->width == 8 && picture->height == 8 && picture->dots[5] == 63 && picture->dots[9] == 1);
    CHECK(!ReadPicture(file, 1));
    for (size_t size = 0; size < file.size(); ++size) CHECK(!ReadPicture(std::span(file).first(size), 0));
    uint32_t seed = 1;
    for (int i = 0; i < 20000; ++i) {  // damaged files: nothing may be read outside
        auto broken = file;
        for (int k = 0; k < 3; ++k) seed = seed * 1103515245 + 12345, broken[(seed >> 8) % broken.size()] = uint8_t(seed >> 20);
        (void)ReadPicture(broken, 0);
    }

    // The life bars' picture: made up here, all in grey, with one solid colour for each bar.
    std::vector<uint8_t> bars(128 + 1232 * 1280);
    const std::string head = "DDS ", kind = "DXT5";
    std::ranges::copy(head, bars.begin());
    bars[13] = 5, bars[16] = 0xD0, bars[17] = 4;
    std::ranges::copy(kind, bars.begin() + 84);
    for (size_t at = 128; at < bars.size(); at += 16) bars[at] = bars[at + 1] = 255, bars[at + 8] = bars[at + 10] = 0x10, bars[at + 9] = bars[at + 11] = 0x84;
    const auto read = ReadLifeBars(bars);
    CHECK(read && read->colours[1] == (Colour{16, 16, 16}) && read->picture.dots[1] > 0 && read->picture.width > 100);
    CHECK(PaintLifeBars(bars, {}) == bars);
    std::map<int, Colour> red;
    for (int i = 1; i <= kBarShades; ++i) red[i] = {31, 0, 0};
    const auto painted = PaintLifeBars(bars, red);
    const auto after = painted ? ReadLifeBars(*painted) : std::nullopt;
    CHECK(after && after->colours[1] == (Colour{31, 0, 0}) && after->colours[1 + kBarShades] == (Colour{16, 16, 16}));
    CHECK(!ReadLifeBars(std::span(bars).first(bars.size() - 1)) && !PaintLifeBars({}, red));
    const Picture two[] = {*picture, *picture};
    CHECK(Stack(two).height == 24 && Stack(two).dots[5] == 126);

    // After the fighters come the hit sparks and the life bars, and then it starts over.
    Editor last(kLifeBars);
    last.Loaded(Files());
    CHECK(last.Press(P::kX, 0) == Editor::Wish::kNothing);
    CHECK(last.Press(P::kDown, 0) == Editor::Wish::kLoad && last.Fighter() == kFirstFighter);
    CHECK(last.Press(P::kUp, 0) == Editor::Wish::kLoad && last.Fighter() == kLifeBars);

    // A small Flash file with a menu like the game's: a list, then init(), pop, end.
    const std::string list = "mmArrXBOX", init = "init";
    std::vector<uint8_t> code{0x96, uint8_t(list.size() + 2), 0, 0};
    code.insert(code.end(), list.begin(), list.end());
    code.insert(code.end(), {0, 0x17, 0x96, uint8_t(init.size() + 7), 0, 7, 0, 0, 0, 0, 0});
    code.insert(code.end(), init.begin(), init.end());
    code.insert(code.end(), {0, 0x3D, 0x17, 0});
    std::vector<uint8_t> flash{'G', 'F', 'X', 8, 0, 0, 0, 0, 0x08, 0, 0, 0, 0, 0, 0x3F, 0x03, uint8_t(code.size()), 0, 0, 0};
    flash.erase(flash.begin() + 13);  // the picture's size takes two bytes here, then speed and frames
    flash.insert(flash.begin() + 13, uint8_t(0));
    flash.insert(flash.end(), code.begin(), code.end());
    flash.insert(flash.end(), {0, 0});
    flash[4] = uint8_t(flash.size());
    const auto row = AddMenuRow(flash);
    CHECK(row && row->size() > flash.size() + 300 && ((*row)[4] | (*row)[5] << 8) == int(row->size()));
    if (row) CHECK(std::ranges::search(*row, std::string("COLOUR & PROJECTILE"), {}, {}, [](char c) { return uint8_t(c); }).size() == 19);
    for (const std::string text : {"MOVE EDIT", "MoveEdit", "ColourEdit"})
        if (row) CHECK(!std::ranges::search(*row, text, {}, {}, [](char c) { return uint8_t(c); }).empty());
    CHECK(!AddMenuRow(std::span(flash).first(20)) && !AddMenuRowToZip(flash));

    std::puts(failed ? "FAILED" : "ok");
    return failed != 0;
}
