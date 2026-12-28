#include "skills/skill_editor_draw.h"

#include <algorithm>
#include <string>

#include <imgui.h>

#include "colours/fighters.h"
#include "lobby/canvas.h"

namespace sf3tsoereborn::skills {
namespace {

using namespace lobby;  // the canvas and the game's colours

constexpr ImU32 kBlack = IM_COL32(0, 0, 0, 255), kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255);
constexpr ImU32 kElements[] = {IM_COL32(0x80, 0x80, 0x80, 255), IM_COL32(255, 140, 30, 255), IM_COL32(150, 170, 255, 255), IM_COL32(110, 220, 255, 255)};

void Panel(Canvas& canvas, float x, float y, float right, float bottom, bool lit = false)
{
    canvas.Box(x, y, right, bottom, IM_COL32(44, 44, 52, 255), IM_COL32(18, 18, 22, 255));
    canvas.Frame(x, y, right, bottom, lit ? kSelected : IM_COL32(80, 80, 80, 255));
}

void DrawFighter(Canvas& canvas, float middle, float bottom, float size, const colours::Picture& picture, const colours::Palette& palette, int alpha = 255)
{
    const float left = middle - size * float(picture.width) / 2, top = bottom - size * float(picture.height);
    for (const auto& run : picture.runs) {
        const colours::Colour c = palette[run.colour];
        canvas.Dots(left, top, size, run.x, run.y, run.width, IM_COL32(colours::ToFull(c.red), colours::ToFull(c.green), colours::ToFull(c.blue), alpha));
    }
}

}  // namespace

void Draw(ImDrawList& list, const ImVec2& window, const Editor& editor, const Fonts& fonts, double seconds)
{
    if (window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    canvas.Box(-3000, -3000, 4280, 3720, IM_COL32(26, 26, 32, 255), IM_COL32(4, 4, 6, 255));
    canvas.Text(640, 62, 38, kText, "SKILL EDIT", 0.5f);
    canvas.Text(640, 104, 20, kDim, "Pick a fighter, then what his moves are made of", 0.5f);

    Panel(canvas, 60, 130, 290, 600, !editor.OnSkills());
    for (int i = colours::kFirstFighter; i < kFighters; ++i) {
        const float y = 148 + 24 * float(i - colours::kFirstFighter);
        const bool selected = i == editor.Fighter();
        if (selected) {
            canvas.Box(61, y - 12, 289, y + 12, kBlack, kBlack);
            canvas.Triangle(62, y - 12, 70, y, 62, y + 12, kSelected);
        }
        canvas.Text(82, y, 21, selected ? kSelected : kText, colours::EntryName(i));
    }

    const auto& skills = SkillsOf(editor.Fighter());
    Panel(canvas, 310, 130, 820, 600, editor.OnSkills());
    const float step = std::min(36.0f, 440.0f / float(skills.size() + 2));
    float y = 130 + step * 0.72f;
    for (size_t i = 0; i < skills.size(); ++i, y += step) {
        const Skill& skill = skills[i];
        if (i == 0 || skill.super != skills[i - 1].super) {
            canvas.Text(326, y, 17, kDim, skill.super ? "SUPER ARTS" : "SPECIAL MOVES");
            y += step;
        }
        const bool lit = editor.OnSkills() && i == editor.RowAt();
        const Element element = editor.Of(skill);
        if (lit) canvas.Box(311, y - step / 2 + 1, 819, y + step / 2 - 1, kBlack, kBlack);
        canvas.Text(342, y, 22, lit ? kSelected : kText, skill.name);
        canvas.Text(722, y, 22, element == Element::kNone && lit ? kText : kElements[size_t(element)], NameOf(element), 0.5f);
        if (lit) {
            canvas.Triangle(642, y - 9, 632, y, 642, y + 9, kSelected);
            canvas.Triangle(802, y - 9, 812, y, 802, y + 9, kSelected);
        }
    }

    // The fighter with the trail that the picked move gives him, and what the other one looks like when it hits.
    Panel(canvas, 840, 130, 1220, 600);
    const Element element = editor.Of(skills[std::min(editor.RowAt(), skills.size() - 1)]);
    const int frame = int(seconds * 60);
    if (const colours::Picture* const picture = editor.Picture()) {
        const float size = std::min({2.2f, 150.0f / float(picture->width), 400.0f / float(picture->height)});
        const colours::Palette painted = Painted(editor.Colours(), element, frame);
        if (element != Element::kNone)
            for (int i = 3; i > 0; --i) DrawFighter(canvas, 965 - 11 * float(i), 552, size, *picture, painted, 190 - 45 * i);
        DrawFighter(canvas, 965, 552, size, *picture, editor.Colours());
        DrawFighter(canvas, 1130, 552, size, *picture, painted);
    }
    canvas.Text(945, 576, 17, kDim, "WHILE HE DOES IT", 0.5f);
    canvas.Text(1130, 576, 17, kDim, "WHOEVER IT HITS", 0.5f);

    canvas.Text(60, 626, 18, kDim, "Only how it looks: moves and damage stay the same. In every fight on this PC, not online yet.", 0, 1100);
    float x = 60;
    if (editor.OnSkills()) {
        x = canvas.Button(x, 668, "A", kGreen, "CHANGE");
        x = canvas.Button(x, 668, "X", kBlue, "ALL LIKE THIS ONE");
        x = canvas.Button(x, 668, "Y", kYellow, "ALL NORMAL");
        x = canvas.Button(x, 668, "B", kRed, "BACK");
    } else {
        x = canvas.Button(x, 668, "A", kGreen, "HIS MOVES");
        x = canvas.Button(x, 668, "B", kRed, "MAIN MENU");
    }
    if (*editor.Notice()) canvas.Text(1220, 668, 20, kChanged, editor.Notice(), 1);
}

}  // namespace sf3tsoereborn::skills
