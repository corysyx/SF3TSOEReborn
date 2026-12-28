#include "colours/colour_editor_draw.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include <imgui.h>

#include "colours/colour_editor.h"
#include "colours/fighters.h"
#include "colours/projectiles.h"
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

void DrawPick(Canvas& canvas, const Editor& editor)
{
    canvas.Text(640, 104, 20, kDim, "Pick a fighter, then what to colour", 0.5f);
    Panel(canvas, 90, 130, 370, 632);
    constexpr float kStep = 23;
    for (int i = kFirstFighter; i < kEntries; ++i) {
        const float y = 146 + kStep * float(i - kFirstFighter) + (i >= kHitSparks ? 10.0f : 0.0f);
        const bool selected = i == editor.Fighter();
        if (selected) {
            canvas.Box(90, y - 12, 370, y + 12, kBlack, kBlack);
            canvas.Box(80, y - 12, 92, y + 12, kSelected, IM_COL32(0x90, 0x80, 0, 255));
            canvas.Triangle(92, y - 12, 100, y, 92, y + 12, kSelected);
        }
        canvas.Text(112, y, 21, selected ? kSelected : kText, EntryName(i));
    }

    const Look& look = editor.Current();
    Panel(canvas, 410, 130, 790, 560);
    DrawFighter(canvas, 410, 130, 790, 560, look, editor.Own());
    canvas.Text(600, 592, 24, kSelected, look.button.empty() ? look.what : look.button + "   " + look.what, 0.5f);
    canvas.Triangle(426, 581, 410, 592, 426, 603, kWhite);
    canvas.Triangle(774, 581, 790, 592, 774, 603, kWhite);
    canvas.Text(600, 620, 18, editor.HasOwn() ? kChanged : kDim, editor.HasOwn() ? "YOUR COLOURS" : "ORIGINAL COLOURS", 0.5f);
    if (look.like >= 0) canvas.Text(600, 542, 20, kChanged, "LOOKS LIKE  " + ProjectileLooks()[size_t(look.like)].FullName(), 0.5f);

    const bool fighter = editor.Fighter() < kHitSparks;
    canvas.Text(830, 147, 20, kDim, fighter ? "BUTTONS" : EntryName(editor.Fighter()));
    constexpr float kLine = 22.5f;
    float line = 172;
    bool effects = false;
    for (int i = 0; i < int(editor.Looks().size()); ++i, line += kLine) {
        const Look& each = editor.Looks()[size_t(i)];
        if (fighter && each.IsEffect() && !effects) {
            effects = true;
            canvas.Text(830, line + 6, 20, kDim, "PROJECTILES AND EFFECTS");
            line += 30;
        }
        const bool own = editor.HasOwn(each) || each.like >= 0;
        const ImU32 colour = i == editor.LookAt() ? kSelected : kText;
        canvas.Text(830, line, 19, colour, each.button.empty() ? each.what : each.button);
        if (!each.button.empty()) canvas.Text(930, line, 19, colour, each.what);
        canvas.Text(1190, line, 17, own ? kChanged : kDim, own ? "YOURS" : "ORIGINAL", 1);
    }

    float x = canvas.Button(90, 676, "A", kGreen, editor.CanLookLike() ? "COLOURS" : "EDIT");
    if (editor.CanLookLike()) x = canvas.Button(x, 676, "Y", kYellow, "CHANGE THE PROJECTILE");
    x = canvas.Button(x, 676, "B", kRed, "MAIN MENU");

    if (!fighter) {
        canvas.Text(830, 430, 18, kDim, editor.Fighter() == kLifeBars ? "Only on your screen. They change the next time you start the game."
                                                                        : "Only on your screen. They change in the next fight.", 0, 360);
        return;
    }
    canvas.Button(x, 676, "X", kBlue, editor.ShowsOther() ? "THE OTHER PLAYER'S COLOURS ONLINE:  ON" : "THE OTHER PLAYER'S COLOURS ONLINE:  OFF",
                  editor.ShowsOther() ? kText : kChanged);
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
    constexpr float kChart = 190, kWide = 42.5f, kHigh = 30;
    const bool chart = editor.SliderAt() == Editor::kTint;
    canvas.Text(kLeft, 172, 18, chart ? kSelected : kDim, "TINTS");
    canvas.Text(kEnd, 172, 20, chart ? kSelected : kText, editor.SliderText(Editor::kTint), 1);
    for (int i = 0; i < kTints; ++i) {
        const float x = kLeft + kWide * float(i % kTintColumns), y = kChart + kHigh * float(i / kTintColumns);
        if (i == editor.Tint()) canvas.Box(x - 2, y - 2, x + kWide - 2, y + kHigh - 2, chart ? kSelected : kText, chart ? kSelected : kText);
        const ImU32 colour = Full(TintSample(i));
        canvas.Box(x + 1, y + 1, x + kWide - 5, y + kHigh - 5, colour, colour);
    }

    constexpr const char* kNames[] = {"", "RED", "GREEN", "BLUE", "SHADE"};
    constexpr ImU32 kBars[] = {0, IM_COL32(210, 60, 50, 255), IM_COL32(70, 180, 70, 255), IM_COL32(70, 120, 230, 255), kText};
    for (int i = Editor::kRed; i < Editor::kSliders_; ++i) {
        const float y = 376 + 42 * float(i - 1);
        const bool at = i == editor.SliderAt();
        if (at) {
            canvas.Box(kLeft - 8, y - 18, kEnd + 8, y + 18, kBlack, kBlack);
            canvas.Triangle(kLeft - 8, y - 12, kLeft, y, kLeft - 8, y + 12, kSelected);
        }
        canvas.Text(kLeft + 10, y, 21, at ? kSelected : kText, kNames[i]);
        constexpr float kFrom = 816, kTo = 1092;
        canvas.Box(kFrom, y - 5, kTo, y + 5, IM_COL32(60, 60, 60, 255), IM_COL32(40, 40, 40, 255));
        const float place = kFrom + (kTo - kFrom) * editor.SliderPlace(i);
        canvas.Box(place - 5, y - 12, place + 5, y + 12, kBars[i], kBars[i]);
        canvas.Text(kEnd, y, 21, at ? kSelected : kText, editor.SliderText(i), 1);
    }
    canvas.Text(kLeft, 548, 18, kDim, chart ? "Pick a colour for the whole part. Go down for small changes."
                                            : "Go up for the ready-made colours.", 0, 510);
}

void DrawEdit(Canvas& canvas, const Editor& editor, double seconds)
{
    const Look& look = editor.Current();
    const std::string name = std::string(EntryName(editor.Fighter())) + "   " +
                             (look.button.empty() ? look.what : look.button + "   " + look.what);
    canvas.Text(640, 104, 22, kSelected, name, 0.5f);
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
    canvas.Text(640, 104, 22, kSelected, std::string(EntryName(editor.Fighter())) + "   " + look.what, 0.5f);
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
        const float x = 60 + 292 * float((i + 1) % Editor::kLikeColumns), y = 134 + 166 * float((i + 1) / Editor::kLikeColumns), right = x + 280, bottom = y + 154;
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
    if (editor.On() == Editor::Screen::kPick) return DrawPick(canvas, editor);
    DrawEdit(canvas, editor, seconds);
    if (editor.On() == Editor::Screen::kLeave) DrawLeave(canvas, editor);
}

}  // namespace sf3tsoereborn::colours
