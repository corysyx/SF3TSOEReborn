#include "colours/colour_editor_draw.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include <imgui.h>

#include "colours/colour_editor.h"
#include "colours/fighters.h"
#include "colours/gis.h"
#include "colours/pick_look_draw.h"
#include "colours/projectiles.h"
#include "colours/throws.h"
#include "colours/tints.h"
#include "lobby/canvas.h"

namespace sf3tsoereborn::colours {
namespace {

using namespace lobby;  // the canvas and the game's colours

constexpr ImU32 kBlack = IM_COL32(0, 0, 0, 255), kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255);

ImU32 Full(Colour c) { return IM_COL32(ToFull(c.red), ToFull(c.green), ToFull(c.blue), 255); }

void Panel(Canvas& canvas, float x, float y, float right, float bottom, bool lit = false)
{
    canvas.Box(x, y, right, bottom, IM_COL32(44, 44, 52, 255), IM_COL32(18, 18, 22, 255));
    canvas.Frame(x, y, right, bottom, lit ? kSelected : IM_COL32(80, 80, 80, 255));
}

// The fighter, standing at the bottom of the box, or an effect in the middle. `flash`: these boxes go towards white, by `amount` 0 to 1.
void DrawFighter(Canvas& canvas, float x, float y, float right, float bottom, const Look& look, const Palette& palette,
                 Part flash = {0, -1, ""}, float amount = 0)
{
    const Picture* const picture = look.picture.get();
    if (!picture) return canvas.Text((x + right) / 2, (y + bottom) / 2, 20, kDim, "NO PICTURE", 0.5f);
    const float size = std::min({look.stands ? 3.0f : 5.0f, (right - x - 16) / float(picture->width), (bottom - y - 24) / float(picture->height)});
    const float left = (x + right - size * float(picture->width)) / 2, high = size * float(picture->height);
    const float top = look.stands ? bottom - 12 - high : (y + bottom - high) / 2;
    std::array<ImU32, kColours> colours;
    for (int i = 0; i < kColours; ++i) {
        ImVec4 c = ImGui::ColorConvertU32ToFloat4(Full(palette[size_t(i)]));
        if (i >= flash.first && i <= flash.last) {
            c.x += (1 - c.x) * amount, c.y += (1 - c.y) * amount, c.z += (1 - c.z) * amount;
        }
        colours[size_t(i)] = ImGui::ColorConvertFloat4ToU32(c);
    }
    for (const Picture::Run& run : picture->runs) canvas.Dots(left, top, size, run.x, run.y, run.width, colours[run.colour]);
}

// A projectile that looks like another one, as big as it will be, over the fighter's own for comparison.
void DrawSizes(Canvas& canvas, const Editor& editor)
{
    const Look& look = editor.Current();
    if (!look.picture || !look.normal->picture) return;
    const Picture &ours = *look.picture, &own = *look.normal->picture;
    const float part = float(editor.Size()) / 100;
    constexpr float kWide = 340, kTall = 220, kLow = 130;
    const float dot = std::min({3.0f, kWide / (float(ours.width) * kBiggest / 100), kTall / (float(ours.height) * kBiggest / 100),
                                kWide / float(own.width), kLow / float(own.height)});
    const auto draw = [&](const Picture& picture, const Palette& colours, float middle, float size) {
        const float left = 1030 - size * float(picture.width) / 2, top = middle - size * float(picture.height) / 2;
        for (const Picture::Run& run : picture.runs) canvas.Dots(left, top, size, run.x, run.y, run.width, Full(colours[run.colour]));
    };
    canvas.Text(1030, 152, 20, kChanged, ProjectileLooks()[size_t(look.like)].FullName(), 0.5f);
    draw(ours, editor.Own(), 280, dot * part);
    canvas.Text(1030, 402, 24, kSelected, "SIZE  " + std::to_string(editor.Size()) + (editor.HasSize() ? "%" : "%   FITS BY ITSELF"), 0.5f);
    draw(own, look.normal->original, 478, dot);
    canvas.Text(1030, 544, 16, kDim, "THE NORMAL ONE, TO COMPARE", 0.5f);
}

// Whose, on which button, and what of it: over every screen that changes something.
std::string Title(const Editor& editor)
{
    const Look& look = editor.Current();
    std::string title = std::string(EntryName(editor.Fighter()));
    const bool shared = look.IsEffect() && look.thrown < 0;
    if (editor.Fighter() < kHitSparks && !shared) title += std::string("   >   ") + LookName(editor.Fighter(), editor.Button());
    if (look.IsEffect() || editor.Fighter() >= kHitSparks) title += "   >   " + look.what;
    return title + (shared && editor.Fighter() < kHitSparks ? "   (ALL LOOKS)" : "");
}

void DrawPick(Canvas& canvas, const Editor& editor)
{
    using Step = Editor::Step;
    const Step step_now = editor.PickStep();
    const bool on_list = editor.OnList(), on_fighters = step_now == Step::kFighter, fighter = editor.Fighter() < kHitSparks;
    canvas.Text(640, 104, 22, kSelected,
                on_fighters ? "1   PICK A FIGHTER" : step_now == Step::kButton ? "2   PICK THE LOOK TO CHANGE" : fighter ? "3   PICK WHAT TO CHANGE" : "2   PICK WHAT TO CHANGE", 0.5f);
    Panel(canvas, 60, 130, 320, 632, on_fighters);
    constexpr float kStep = 22;
    for (int i = kFirstFighter; i < kEntries; ++i) {
        const float y = 146 + kStep * float(i - kFirstFighter) + (i >= kHitSparks ? 10.0f : 0.0f);
        const bool selected = i == editor.Fighter();
        if (selected) {
            canvas.Box(61, y - 12, 319, y + 12, kBlack, kBlack);
            if (on_fighters) canvas.Triangle(62, y - 12, 70, y, 62, y + 12, kSelected);
        }
        canvas.Text(82, y, 21, selected ? kSelected : kText, EntryName(i));
    }

    // What he has, the projectiles first
    Panel(canvas, 340, 130, 820, 632, !on_fighters);
    if (fighter && !on_list) {  // each is a whole look: a row for the original ones, for each colour pack, and for the custom ones
        const Look& first = editor.Looks()[0];
        std::vector<Palette> palettes(kLooks);
        for (int i = 0; i < kLooks; ++i) {
            if (!editor.HasLook(i)) continue;
            palettes[size_t(i)] = editor.Looks()[size_t(i)].original;
            if (const auto changed = editor.AllChanges().find(RowOfLook(i)); changed != editor.AllChanges().end())
                for (const auto& [number, colour] : changed->second) palettes[size_t(i)][size_t(number)] = colour;
        }
        const auto shown = first.picture ? ShownColours(*first.picture, palettes) : std::array<int, 3>{1, 2, 3};
        bool any = false;
        int row = 0;
        for (int pack = 0; pack < kLookRows; ++pack) {
            if (!editor.HasLook(pack * kLooksEach)) continue;
            const float top = 174 + 119 * float(row++);
            canvas.Text(358, top - 17, 17, !on_fighters && editor.Button() / kLooksEach == pack ? kSelected : kDim,
                        pack == 0 ? "ORIGINAL" : pack == kCustomPack ? "CUSTOM: MAKE YOUR OWN" : "COLOUR " + std::string(PackName(pack)));
            for (int column = 0; column < LooksOf(editor.Fighter(), pack); ++column) {
                const int number = pack * kLooksEach + column;
                const float left = 358 + 64.5f * float(column);
                const bool at = number == editor.Button() && !on_fighters, own = editor.HasOwnLook(number);
                if (at) canvas.Box(left - 6, top - 6, left + 63, top + 64, kBlack, kBlack), canvas.Box(left - 4, top - 4, left + 61, top + 62, kSelected, kSelected);
                if (pack == kCustomPack && !own) DrawEmpty(canvas, left, top, left + 57, top + 58, 0);
                else DrawChip(canvas, left, top, left + 57, top + 58, palettes[size_t(number)], shown, own && pack != kCustomPack);
                const std::string_view button = kPicked[size_t(column)].button;
                canvas.Text(left + 28, top + 76, 15, at ? kSelected : kText,
                            pack == kCustomPack ? std::to_string(column + 1) : editor.Fighter() == kGill ? ButtonOf(kGill, number) : button.contains('+') ? "ALL 3" : menu::ButtonName(kPicked[size_t(column)].button), 0.5f);
                any |= own && pack != kCustomPack;
            }
        }
        if (editor.Fighter() == kGill) canvas.Text(358, 430, 18, kDim, "The colour packs have no looks for Gill.", 0, 440);
        else if (row == 2) canvas.Text(358, 430, 18, kDim, "Colour packs add 7 more looks each. Close the game and run Install-DLC.bat to add yours.", 0, 440);
        if (any) {
            const std::string yours = "CHANGED BY YOU";
            const float left = 804 - canvas.Width(yours, 15) - 22;
            canvas.Triangle(left, 151, left + 14, 151, left + 14, 165, kChanged);
            canvas.Text(804, 158, 15, kChanged, yours, 1);
        }
    }
    const auto kind = [](const Look& look) { return look.thrown >= 0 ? 1 : look.IsEffect() ? 2 : 0; };
    constexpr const char* kKinds[] = {"OUTFIT", "PROJECTILES", "OTHER EFFECTS, THE SAME FOR ALL LOOKS"};
    const float from = fighter ? 196.0f : 134.0f;
    if (fighter && on_list) {
        canvas.Text(580, 146, 15, kDim, "YOU ARE CHANGING ONLY", 0.5f);
        canvas.Text(580, 172, 25, kSelected, LookName(editor.Fighter(), editor.Button()), 0.5f);
    }
    int kinds = 0, last = -1;
    for (const int place : editor.Order())
        if (fighter && kind(editor.Looks()[size_t(place)]) != last) last = kind(editor.Looks()[size_t(place)]), ++kinds;
    const float step = std::min(27.0f, (622.0f - from) / (float(editor.Order().size()) + 1.15f * float(kinds)));
    float y = from + step * 0.6f;
    last = -1;
    if (on_list || !fighter) for (const int place : editor.Order()) {
        const Look& each = editor.Looks()[size_t(place)];
        if (fighter && kind(each) != last) {
            if (last >= 0) y += step * 0.15f;
            last = kind(each);
            canvas.Text(356, y, 16, kDim, kKinds[last]);
            y += step;
        }
        const bool at = on_list && place == editor.LookAt(), own = editor.HasOwn(each);
        const ImU32 colour = at ? kSelected : kText;
        if (at) {
            canvas.Box(341, y - step / 2, 819, y + step / 2, kBlack, kBlack);
            canvas.Triangle(342, y - 11, 350, y, 342, y + 11, kSelected);
        }
        canvas.Text(366, y, 19, colour, each.IsEffect() || !fighter ? each.what : "OUTFIT COLOURS");
        const bool itself = each.like >= 0 && AllThrown()[size_t(each.thrown)].looks == each.like;
        const std::string mark = each.like >= 0 && !itself ? ProjectileLooks()[size_t(each.like)].FullName() : own ? "YOURS" : "";
        canvas.Text(806, y, 16, kChanged, mark, 1);
        y += step;
    }

    const Look& look = editor.Current();
    Panel(canvas, 840, 130, 1220, 560);
    if (look.like >= 0 && look.normal) DrawSizes(canvas, editor);
    else DrawFighter(canvas, 840, 130, 1220, 560, look, editor.Own());
    canvas.Text(1030, 584, 22, kSelected, look.IsEffect() || !fighter ? look.what : LookName(editor.Fighter(), editor.Button()), 0.5f);
    canvas.Text(1030, 612, 18, editor.HasOwn() ? kChanged : kDim, editor.HasOwn() ? "YOUR COLOURS" : IsCustom(editor.Button()) && !look.IsEffect() && fighter ? "EMPTY: STARTS FROM THESE" : "ORIGINAL COLOURS", 0.5f);

    const bool projectile = on_list && editor.CanLookLike();
    float x = canvas.Button(60, 660, "A", kGreen, !on_list ? "NEXT" : projectile ? "WHICH PROJECTILE" : "CHANGE THE COLOURS", kSelected);
    if (on_list && editor.CanWearGi()) x = canvas.Button(x, 660, "Y", kYellow, "READY-MADE GI");
    if (step_now == Step::kButton) {
        x = canvas.Button(x, 660, "BACK", kGrey, "COPY THIS WHOLE LOOK");
        if (editor.HasCopy()) canvas.Button(x, 660, "START", kGrey, "PASTE IT HERE", kSelected);
    }
    if (projectile) {
        x = canvas.Button(x, 660, "Y", kYellow, "ITS COLOURS");
        x = canvas.Button(x, 660, "RT", kGrey, "THROW IT");
        if (look.like >= 0) {
            x = canvas.Button(x, 660, "LB", kGrey, "SMALLER");
            canvas.Button(x, 660, "RB", kGrey, "BIGGER");
        }
    }
    if (!editor.Notice().empty()) canvas.Text(1220, 694, 18, kChanged, editor.Notice(), 1);
    x = canvas.Button(60, 694, "B", kRed, on_fighters ? "MAIN MENU" : on_list && fighter ? "ANOTHER LOOK" : "ANOTHER FIGHTER");
    if (fighter)
        canvas.Button(x, 694, "X", kBlue, editor.ShowsOther() ? "THEIR COLOURS ONLINE:  ON" : "THEIR COLOURS ONLINE:  OFF",
                      editor.ShowsOther() ? kText : kChanged);
    else
        canvas.Text(1220, 694, 18, kDim, editor.Fighter() == kLifeBars ? "Only on your screen, the next time you start the game." : "Only on your screen, in the next fight.", 1);
}

// Ready-made suits, and how he looks in them.
void DrawGis(Canvas& canvas, const Editor& editor)
{
    const Look& look = editor.Current();
    canvas.Text(640, 104, 22, kSelected, Title(editor) + "   >   READY-MADE GI", 0.5f);
    Panel(canvas, 760, 130, 1220, 632);
    DrawFighter(canvas, 760, 130, 1220, 632, look, editor.Own());
    for (int i = 0; i < int(std::size(kGis)); ++i) {
        const bool at = i == editor.GiAt();
        const float x = 60 + 344 * float(i % Editor::kGiColumns), y = 130 + 63 * float(i / Editor::kGiColumns), right = x + 332, bottom = y + 55;
        Panel(canvas, x, y, right, bottom, at);
        const auto block = [&](float left, int light, int shadow) {
            const ImU32 a = Full(TintSample(light)), b = Full(TintSample(shadow));
            canvas.Box(left, y + 8, left + 34, y + 30, a, a);
            canvas.Box(left, y + 30, left + 34, bottom - 8, b, b);
        };
        block(x + 10, kGis[i].top, kGis[i].top_shadow);
        block(x + 48, kGis[i].trousers, kGis[i].trousers_shadow);
        canvas.Text(x + 96, (y + bottom) / 2, 20, at ? kSelected : kText, kGis[i].name);
    }
    canvas.Text(60, 654, 18, kDim, "Only the gi changes. His skin, hair, belt and gloves stay as they are.");
    const float x = canvas.Button(60, 690, "A", kGreen, "USE THIS ONE", kSelected);
    canvas.Button(x, 690, "B", kRed, "BACK");
}

// All ready-made colours: the hues from light to dark, and a little apart from them the greys, the browns, and the whites and blacks.
void DrawChart(Canvas& canvas, float x, float y, float right, float bottom, int picked, ImU32 frame)
{
    constexpr float kApart = 8, kBetween = 1.5f;
    const float wide = (right - x) / kTintColumns, high = (bottom - y - kApart) / kTintRows;
    const auto place = [&](int tint) {
        const int row = tint / kTintColumns;
        return ImVec2(x + wide * float(tint % kTintColumns), y + high * float(row) + (row >= kGreyRow ? kApart : 0));
    };
    for (int i = 0; i < kTints; ++i) {
        const ImVec2 at = place(i);
        const ImU32 colour = Full(TintSample(i));
        canvas.Box(at.x, at.y, at.x + wide - kBetween, at.y + high - kBetween, colour, colour);
    }
    if (picked < 0) return;
    // Bigger than the others and with a black edge, so that it shows on every colour
    const ImVec2 at = place(picked);
    const ImU32 colour = Full(TintSample(picked));
    canvas.Box(at.x - 6, at.y - 6, at.x + wide + 4.5f, at.y + high + 4.5f, kBlack, kBlack);
    canvas.Box(at.x - 4, at.y - 4, at.x + wide + 2.5f, at.y + high + 2.5f, frame, frame);
    canvas.Box(at.x - 1.5f, at.y - 1.5f, at.x + wide, at.y + high, colour, colour);
}

// The part, its colour, and what that looks like, all on one screen.
void DrawPieces(Canvas& canvas, const Editor& editor, double seconds)
{
    const Look& look = editor.Current();
    canvas.Text(640, 104, 22, kSelected, Title(editor), 0.5f);
    Panel(canvas, 60, 130, 460, 632);
    // The part blinks when it's picked, so that it's clear what it is.
    const double since = editor.PieceFor(seconds);
    const float amount = since < 1.2 ? 0.45f - 0.45f * float(std::cos(since * 15.7)) : 0;
    const auto& pieces = editor.Pieces();
    const Piece& piece = pieces[size_t(editor.PieceAt())];
    Palette shown = editor.Comparing() ? editor.Original() : editor.Own();
    if (amount > 0)
        for (const int i : piece.colours) {
            Colour& c = shown[size_t(i)];
            const auto lighter = [&](uint8_t part) { return uint8_t(float(part) + float(31 - part) * amount); };
            c = {lighter(c.red), lighter(c.green), lighter(c.blue)};
        }
    DrawFighter(canvas, 60, 130, 460, 632, look, shown);

    canvas.Text(490, 144, 18, kDim, "1   WHAT TO COLOUR");
    constexpr int kAcross = 3;
    const int lines = (int(pieces.size()) + kAcross - 1) / kAcross;
    const float high = std::min(46.0f, 150.0f / float(std::max(lines, 1)));
    for (int i = 0; i < int(pieces.size()); ++i) {
        const float x = 490 + 244 * float(i % kAcross), y = 162 + high * float(i / kAcross);
        const bool at = i == editor.PieceAt();
        canvas.Box(x, y, x + 236, y + high - 6, at ? kBlack : IM_COL32(44, 44, 52, 255), at ? kBlack : IM_COL32(24, 24, 30, 255));
        canvas.Frame(x, y, x + 236, y + high - 6, at ? kSelected : IM_COL32(80, 80, 80, 255));
        const float middle = y + (high - 6) / 2;
        // Its lightest, middle and darkest colour
        std::vector<Colour> shades;
        for (const int c : pieces[size_t(i)].colours) shades.push_back(editor.Own()[size_t(c)]);
        std::ranges::sort(shades, {}, [](Colour c) { return -Brightness(c); });
        for (int k = 0; k < 3; ++k) {
            const ImU32 colour = Full(shades[(shades.size() - 1) * size_t(k) / 2]);
            canvas.Box(x + 8 + 11 * float(k), middle - 9, x + 19 + 11 * float(k), middle + 9, colour, colour);
        }
        canvas.Text(x + 50, middle, pieces[size_t(i)].name.size() > 13 ? 16.0f : 19.0f, at ? kSelected : kText, pieces[size_t(i)].name);
    }

    // The middle one of the part's shades, before the sliders
    const auto shades_of = [&](int which) {
        std::vector<Colour> shades;
        for (const int c : pieces[size_t(which)].colours) shades.push_back(editor.Original()[size_t(c)]);
        const Editor::Tones& dye = editor.PieceTones();
        if (dye.light >= 0) shades = TwoTone(shades, dye.light, dye.shadow, look.glows);
        std::ranges::sort(shades, {}, [](Colour c) { return -Brightness(c); });
        return shades[shades.size() / 3];
    };
    const Editor::Tones& tones = editor.PieceTones();
    const auto name = [](int tint) { return tint == -1 ? std::string("ORIGINAL") : tint < 0 ? "YOUR OWN" : TintName(tint); };
    // Right under the parts, so that few parts leave more room for the colours
    constexpr float kLow = 556, kChartLeft = 582, kChartRight = 1220;
    const float top = std::clamp(162 + high * float(lines) + 48, 288.0f, 360.0f), head = top - 22;
    canvas.Text(490, head, 18, kDim, editor.OnShadow() ? "2   THE SHADOWS" : "2   ITS COLOUR");
    canvas.Text(1220, head, 20, kSelected, tones.light == tones.shadow ? name(tones.light) : name(tones.light) + ",  SHADOWS " + name(tones.shadow), 1);
    const bool original = editor.ChartColumn() == 0;
    canvas.Box(490, top, 570, kLow, original ? kBlack : IM_COL32(44, 44, 52, 255), original ? kBlack : IM_COL32(24, 24, 30, 255));
    canvas.Frame(490, top, 570, kLow, original ? kSelected : IM_COL32(80, 80, 80, 255));
    canvas.Text(530, (top + kLow) / 2, 15, original ? kSelected : kText, editor.OnShadow() ? "THE SAME" : "ORIGINAL", 0.5f);
    DrawChart(canvas, kChartLeft, top, kChartRight, kLow, original ? -1 : TintAt(editor.ChartRow(), editor.ChartColumn() - 1), kSelected);

    // What the sliders do shows on them: the part's own middle colour, from the one end to the other
    const auto place = shades_of(editor.PieceAt());
    for (int which = 1; which <= 2; ++which) {
        const float y = kLow + 23 + 32 * float(which - 1);
        const bool at = editor.OnAdjust() == which;
        const Adjust now = editor.PieceAdjust();
        const int value = which == 1 ? now.brightness : now.saturation;
        if (at) {
            canvas.Box(490, y - 15, 1220, y + 15, kBlack, kBlack);
            canvas.Triangle(490, y - 11, 498, y, 490, y + 11, kSelected);
        }
        canvas.Text(506, y, 19, at ? kSelected : kText, which == 1 ? "BRIGHTNESS" : "SATURATION");
        constexpr float kFrom = 660, kTo = 1148;
        constexpr int kStops = 2 * kMostAdjust;
        const auto stop = [&](int i) { return Full(Adjusted(place, which == 1 ? Adjust{i - kMostAdjust, now.saturation} : Adjust{now.brightness, i - kMostAdjust})); };
        for (int i = 0; i <= kStops; ++i) {
            const float left = kFrom + (kTo - kFrom) * float(i) / (kStops + 1), right = kFrom + (kTo - kFrom) * float(i + 1) / (kStops + 1);
            canvas.Box(left, y - 8, right, y + 8, stop(i), stop(i));
        }
        const float handle = kFrom + (kTo - kFrom) * (float(value + kMostAdjust) + 0.5f) / (kStops + 1);
        canvas.Box(handle - 8, y - 14, handle + 8, y + 14, kBlack, kBlack);
        canvas.Box(handle - 6, y - 12, handle + 6, y + 12, at ? kSelected : kWhite, at ? kSelected : kWhite);
        canvas.Text(1210, y, 19, at ? kSelected : value ? kChanged : kDim, (value > 0 ? "+" : "") + std::to_string(value), 1);
    }

    float x = canvas.Button(60, 660, "LB", kGrey, "", kText);
    x = canvas.Button(x - 28, 660, "RB", kGrey, "WHAT TO COLOUR", kSelected);
    const std::string arrows = editor.OnAdjust() ? "LEFT, RIGHT   CHANGE IT      UP   THE COLOURS" : "ARROWS   ITS COLOUR,  DOWN TO THE SLIDERS";
    canvas.Text(x, 660, 18, kText, arrows);
    canvas.Button(x + canvas.Width(arrows, 18) + 26, 660, "RT", kGrey, editor.OnShadow() ? "BACK TO ONE COLOUR FOR ALL" : "TWO TONE: THE SHADOWS", kSelected);
    x = canvas.Button(60, 694, "A", kGreen, "SAVE", editor.Unsaved() ? kSelected : kText);
    x = canvas.Button(x, 694, "B", kRed, "BACK");
    x = canvas.Button(x, 694, "X", kBlue, "ALL ORIGINAL");
    canvas.Button(x, 694, "Y", kYellow, "EVERY SINGLE SHADE");
    if (!editor.Notice().empty()) canvas.Text(1220, 660, 20, kChanged, editor.Notice(), 1);
}

constexpr float kLeft = 716, kEnd = 1224;  // the right half of the screen

void DrawTitle(Canvas& canvas, const Editor& editor)
{
    const Part selected = editor.Selected();
    canvas.Text(kLeft, 142, 18, kDim, !editor.WholePart() ? "ONE COLOUR" : *selected.name ? selected.name : "WHOLE PART");
    const std::string number = selected.first == selected.last ? std::to_string(selected.first)
                                                                : std::to_string(selected.first) + " - " + std::to_string(selected.last);
    canvas.Text(kEnd, 142, 18, kText, number, 1);
}

void DrawBoxes(Canvas& canvas, const Editor& editor)
{
    constexpr float kTop = 164, kStep = 32, kSize = 28;
    const Part selected = editor.Selected();
    const Palette& shown = editor.Comparing() ? editor.Original() : editor.Own();
    uint32_t dots = 0;
    int next = 0;
    for (int i = 1; i < kColours; ++i) {
        if (!editor.Current().Has(i)) continue;
        const int place = editor.Current().only_shown ? next++ : i;  // without gaps when only some are shown
        const float x = kLeft + kStep * float(place % 16), y = kTop + kStep * float(place / 16);
        if (i >= selected.first && i <= selected.last) {
            canvas.Box(x - 2, y - 2, x + kSize + 2, y + kSize + 2, kSelected, kSelected);
            if (editor.Drawing()) dots += editor.Drawing()->dots[size_t(i)];
        }
        canvas.Box(x + 1, y + 1, x + kSize - 1, y + kSize - 1, kBlack, kBlack);
        canvas.Box(x + 2, y + 2, x + kSize - 2, y + kSize - 2, Full(shown[size_t(i)]), Full(shown[size_t(i)]));
        // A mark on boxes that aren't the game's own any more
        if (editor.Own()[size_t(i)] != editor.Original()[size_t(i)])
            canvas.Triangle(x + kSize - 10, y + 2, x + kSize - 2, y + 2, x + kSize - 2, y + 10, kChanged);
    }
    canvas.Text(kLeft, 330, 18, kDim, dots ? "The part you're on blinks. Press A to change it."
                                           : "This part isn't in this picture. It shows at other times.", 0, 510);
}

void DrawSliders(Canvas& canvas, const Editor& editor)
{
    const bool chart = editor.SliderAt() == Editor::kTint;
    canvas.Text(kLeft, 172, 18, chart ? kSelected : kDim, "READY-MADE COLOURS");
    canvas.Text(kEnd, 172, 20, chart ? kSelected : kText, editor.SliderText(Editor::kTint), 1);
    DrawChart(canvas, kLeft, 190, kEnd, 352, editor.Tint(), chart ? kSelected : kText);

    constexpr const char* kNames[] = {"", "RED", "GREEN", "BLUE", "BRIGHTNESS", "SATURATION"};
    constexpr ImU32 kBars[] = {0, IM_COL32(210, 60, 50, 255), IM_COL32(70, 180, 70, 255), IM_COL32(70, 120, 230, 255), kText, kYellow};
    for (int i = Editor::kRed; i < Editor::kSliders_; ++i) {
        const float y = 374 + 36 * float(i - 1);
        const bool at = i == editor.SliderAt();
        if (at) {
            canvas.Box(kLeft - 8, y - 18, kEnd + 8, y + 17, kBlack, kBlack);
            canvas.Triangle(kLeft - 8, y - 12, kLeft, y, kLeft - 8, y + 12, kSelected);
        }
        canvas.Text(kLeft + 10, y, 21, at ? kSelected : kText, kNames[i]);
        constexpr float kFrom = 872, kTo = 1140;
        canvas.Box(kFrom, y - 5, kTo, y + 5, IM_COL32(60, 60, 60, 255), IM_COL32(40, 40, 40, 255));
        const float place = kFrom + (kTo - kFrom) * editor.SliderPlace(i);
        canvas.Box(place - 5, y - 12, place + 5, y + 12, kBars[i], kBars[i]);
        canvas.Text(kEnd, y, 21, at ? kSelected : kText, editor.SliderText(i), 1);
    }
    canvas.Text(kLeft, 552, 18, kDim, chart ? "Pick a colour for the whole part. Go down for small changes."
                                            : "Go up for the ready-made colours.", 0, 510);
}

void DrawEdit(Canvas& canvas, const Editor& editor, double seconds)
{
    const Look& look = editor.Current();
    canvas.Text(640, 104, 22, kSelected, Title(editor), 0.5f);
    const bool sliders = editor.On() == Editor::Screen::kSliders;
    constexpr float kTop = 130, kBottom = 560;
    Panel(canvas, 50, kTop, 360, kBottom);
    Panel(canvas, 380, kTop, 690, kBottom, true);
    DrawFighter(canvas, 50, kTop, 360, kBottom, look, editor.Original());
    // While picking a box, it blinks on the fighter. While changing it, you see just the colours.
    const bool blinks = editor.On() == Editor::Screen::kBoxes && !editor.Comparing();
    const float amount = blinks ? 0.4f + 0.4f * float(std::sin(seconds * 7)) : 0;
    DrawFighter(canvas, 380, kTop, 690, kBottom, look, editor.Comparing() ? editor.Original() : editor.Own(),
                editor.Selected(), amount);
    canvas.Text(205, 582, 20, kDim, "ORIGINAL", 0.5f);
    canvas.Text(535, 582, 20, editor.Comparing() ? kDim : kChanged,
                editor.Comparing() ? "ORIGINAL" : editor.Unsaved() ? "YOURS (NOT SAVED)" : "YOURS", 0.5f);
    DrawTitle(canvas, editor);
    if (sliders) DrawSliders(canvas, editor);
    else DrawBoxes(canvas, editor);
    if (!editor.Notice().empty()) canvas.Text(1228, 612, 20, kChanged, editor.Notice(), 1);

    float x = canvas.Button(50, 644, "A", kGreen, sliders ? "DONE" : "CHANGE");
    x = canvas.Button(x, 644, "B", kRed, "BACK");
    x = canvas.Button(x, 644, "X", kBlue, "COPY");
    x = canvas.Button(x, 644, "Y", kYellow, "PASTE", editor.CanPaste() ? kText : kDim);
    x = canvas.Button(x, 644, "LB", kGrey, "UNDO", editor.CanUndo() ? kText : kDim);
    canvas.Button(x, 644, "RB", kGrey, "HOLD TO COMPARE");
    x = canvas.Button(50, 682, "START", kGrey, "SAVE", editor.Unsaved() ? kSelected : kText);
    x = canvas.Button(x, 682, "BACK", kGrey, "ORIGINAL COLOURS");
    if (!sliders) canvas.Button(x, 682, "RT", kGrey, editor.WholePart() ? "ONE COLOUR AT A TIME" : "WHOLE PART");
}

void DrawLikes(Canvas& canvas, const Editor& editor)
{
    const Look& look = editor.Current();
    const Look& normal = look.normal ? *look.normal : look;
    canvas.Text(640, 104, 22, kSelected, Title(editor), 0.5f);
    const auto looks = ProjectileLooks();
    const auto draw = [&](float x, float y, float right, float bottom, const Picture* picture, const Palette& colours) {
        if (!picture) return;
        const float size = std::min({3.0f, (right - x) / float(picture->width), (bottom - y) / float(picture->height)});
        const float left = (x + right - size * float(picture->width)) / 2, top = (y + bottom - size * float(picture->height)) / 2;
        for (const Picture::Run& run : picture->runs) canvas.Dots(left, top, size, run.x, run.y, run.width, Full(colours[run.colour]));
    };
    const auto& choices = editor.Choices();
    for (int i = -1; i < int(choices.size()); ++i) {
        const bool at = i == editor.LikeAt(), now = i == look.like;
        const float x = 60 + 234.5f * float((i + 1) % Editor::kLikeColumns), y = 134 + 166 * float((i + 1) / Editor::kLikeColumns), right = x + 222, bottom = y + 154;
        Panel(canvas, x, y, right, bottom, at);
        if (at) canvas.Frame(x - 1, y - 1, right + 1, bottom + 1, kSelected), canvas.Frame(x - 2, y - 2, right + 2, bottom + 2, kSelected);
        draw(x + 14, y + 8, right - 14, y + 104, i < 0 ? normal.picture.get() : choices[size_t(i)].picture.get(), i < 0 ? normal.original : choices[size_t(i)].colours);
        const std::string name = i < 0 ? "ORIGINAL" : looks[size_t(i)].FullName();
        canvas.Text((x + right) / 2, y + 124, 21, at ? kSelected : kText, name, 0.5f);
        if (now) canvas.Text((x + right) / 2, y + 143, 15, kChanged, "NOW", 0.5f);
    }
    canvas.Text(60, 646, 18, kDim, "Only how it looks. Speed, hits and damage stay the same. It changes in the next fight.");
    const float x = canvas.Button(60, 684, "A", kGreen, "USE THIS ONE");
    canvas.Button(x, 684, "B", kRed, "BACK");
}

// The fighter throws the projectile at someone, again and again.
void DrawTry(Canvas& canvas, const Editor& editor, double seconds)
{
    constexpr float kFloor = 560, kHim = 300, kOther = 1020;
    constexpr int kSpeed = 4, kReach = 64, kHigh = 64, kHurtFor = 34, kRest = 40, kJump = 55;  // of the game's dots, and frames
    const Look& look = editor.Current();
    const TryOut& out = editor.Trying();
    const bool down = FliesDown(look.thrown);
    const float kDot = down ? 2.2f : 3.0f;  // room for a jump
    const Throw how = ThrowOf(editor.Fighter(), down);
    canvas.Text(640, 104, 22, kSelected, Title(editor), 0.5f);
    canvas.Box(60, 130, 1220, 640, IM_COL32(52, 56, 78, 255), IM_COL32(26, 28, 40, 255));
    canvas.Box(60, kFloor - 14, 1220, 640, IM_COL32(74, 66, 60, 255), IM_COL32(38, 34, 32, 255));
    for (const float x : {kHim, kOther}) canvas.Box(x - 110, kFloor - 2, x + 110, kFloor + 14, IM_COL32(0, 0, 0, 110), IM_COL32(0, 0, 0, 40));

    // By its point, as the game places it. Pictures look to the left.
    const auto draw = [&](const Picture& picture, const Palette& colours, float x, float y, float size, bool turned) {
        for (const Picture::Run& run : picture.runs) {
            const int from = picture.left + run.x, at = turned ? -(from + run.width) : from;
            canvas.Dots(x + size * float(at), y + size * float(picture.top + run.y), size, 0, 0, run.width, Full(colours[run.colour]));
        }
    };
    int leaves = 0, thrown = 0;
    for (int i = 0; i < int(how.poses.size()); ++i) {
        if (i < how.leaves) leaves += how.poses[size_t(i)].frames;
        thrown += how.poses[size_t(i)].frames;
    }
    const float size = kDot * float(editor.Size()) / 100, from = kHim + kDot * (down ? 72 : kReach), to = kOther - kDot * 24;
    const int hits = leaves + int((to - from) / (kDot * kSpeed));
    const int frame = int(editor.TryingFor(seconds) * 60) % (std::max(hits + kHurtFor, thrown) + kRest);

    size_t pose = 0;
    for (int left = frame; pose < how.poses.size() && left >= how.poses[pose].frames; ++pose) left -= how.poses[pose].frames;
    draw(out.poses[std::min(pose, out.poses.size() - 1)], out.fighter, kHim, kFloor - (down && pose < how.poses.size() ? kDot * kJump : 0), kDot, true);
    const int after = frame - hits;
    const bool hurt = after >= 0 && after < kHurtFor;
    draw(hurt ? out.hurt : out.stands, out.target, kOther + (hurt ? float(std::min(after, 12)) * 2 : 0.0f), kFloor, kDot, false);
    const float high = kFloor - kDot * kHigh;  // where it hits; from the air it comes from further up
    const float starts = down ? kFloor - kDot * (kJump + 48) : high;
    if (frame >= leaves && after < 0) {
        draw(out.flies[size_t(frame / 2) % out.flies.size()], editor.Own(), from + kDot * kSpeed * float(frame - leaves), starts + (high - starts) * float(frame - leaves) / float(hits - leaves), size, true);
    } else if (after >= 0) {
        int left = after;
        for (size_t i = 0; i < std::size(kBurst) && left >= 0; left -= kBurst[i++].frames)
            if (left < kBurst[i].frames) draw(out.burst[i], out.sparks, to + kDot * 10, high, kDot * 0.8f, true);
    }
    if (look.like >= 0)
        canvas.Text(640, 156, 20, kChanged, ProjectileLooks()[size_t(look.like)].FullName() + "   " + std::to_string(editor.Size()) + "%", 0.5f);
    canvas.Frame(60, 130, 1220, 640, IM_COL32(80, 80, 80, 255));

    float x = canvas.Button(60, 680, "B", kRed, "BACK");
    x = canvas.Button(x, 680, "A", kGreen, "ANOTHER PROJECTILE");
    x = canvas.Button(x, 680, "Y", kYellow, "ITS COLOURS");
    if (look.like < 0) return;
    x = canvas.Button(x, 680, "LB", kGrey, "SMALLER");
    canvas.Button(x, 680, "RB", kGrey, "BIGGER");
}

void DrawLeave(Canvas& canvas, const Editor& editor)
{
    canvas.Box(-2000, -2000, 3280, 2720, IM_COL32(0, 0, 0, 170), IM_COL32(0, 0, 0, 170));
    Panel(canvas, 440, 250, 840, 470, true);
    canvas.Text(640, 284, 24, kText, "SAVE YOUR COLOURS?", 0.5f);
    for (int i = 0; i < int(Editor::kLeaving.size()); ++i) {
        const float y = 336 + 42 * float(i);
        const bool at = i == editor.LeavingAt();
        if (at) canvas.Box(441, y - 19, 839, y + 19, kBlack, kBlack);
        canvas.Text(640, y, 24, at ? kSelected : kText, Editor::kLeaving[size_t(i)], 0.5f);
    }
}

}  // namespace

void Draw(ImDrawList& list, const ImVec2& window, const Editor& editor, const Fonts& fonts, double seconds)
{
    if (window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    canvas.Box(-3000, -3000, 4280, 3720, IM_COL32(26, 26, 32, 255), IM_COL32(4, 4, 6, 255));
    canvas.Text(640, 62, 38, kText, "COLOUR & PROJECTILE EDIT", 0.5f);
    if (editor.On() == Editor::Screen::kLikes) return DrawLikes(canvas, editor);
    if (editor.On() == Editor::Screen::kTry) return DrawTry(canvas, editor, seconds);
    if (editor.On() == Editor::Screen::kGi) return DrawGis(canvas, editor);
    if (editor.On() == Editor::Screen::kPieces) return DrawPieces(canvas, editor, seconds);
    if (editor.On() == Editor::Screen::kPick) return DrawPick(canvas, editor);
    if (editor.On() == Editor::Screen::kLeave) {
        DrawPieces(canvas, editor, seconds);
        return DrawLeave(canvas, editor);
    }
    DrawEdit(canvas, editor, seconds);
}

}  // namespace sf3tsoereborn::colours
