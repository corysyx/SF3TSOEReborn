#include "combos/combo_editor_draw.h"

#include <algorithm>
#include <array>
#include <string>

#include <imgui.h>

#include "colours/fighters.h"
#include "lobby/canvas.h"

namespace sf3tsoereborn::combos {
namespace {

using namespace lobby;  // the canvas and the game's colours

constexpr ImU32 kBlack = IM_COL32(0, 0, 0, 255), kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255);
constexpr ImU32 kGood = IM_COL32(90, 215, 90, 255), kWrong = IM_COL32(235, 75, 60, 255), kFrame = IM_COL32(80, 80, 80, 255);
constexpr ImU32 kLever = IM_COL32(60, 60, 68, 255);

void Panel(Canvas& canvas, float x, float y, float right, float bottom, bool lit = false)
{
    canvas.Box(x, y, right, bottom, IM_COL32(44, 44, 52, 255), IM_COL32(18, 18, 22, 255));
    canvas.Frame(x, y, right, bottom, lit ? kSelected : kFrame);
}

// An arrow for a direction on a number pad, in a dark square.
void Arrow(Canvas& canvas, float x, float y, float size, char pad)
{
    const float half = size / 2;
    float r = half * 0.62f;
    canvas.Box(x - half, y - half, x + half, y + half, kLever, kLever);
    const int place = pad - '1';
    if (pad == '5' || place < 0 || place > 8) return canvas.Box(x - 3, y - 3, x + 3, y + 3, kWhite, kWhite);
    float dx = float(place % 3 - 1), dy = float(1 - place / 3);
    if (dx != 0 && dy != 0) dx *= 0.71f, dy *= 0.71f;
    r *= 1.15f;
    // `along` the arrow from the middle, and `aside` of it
    const auto triangle = [&](float along1, float aside1, float along2, float aside2, float along3, float aside3) {
        const auto px = [&](float along, float aside) { return x + r * (dx * along - dy * aside); };
        const auto py = [&](float along, float aside) { return y + r * (dy * along + dx * aside); };
        canvas.Triangle(px(along1, aside1), py(along1, aside1), px(along2, aside2), py(along2, aside2), px(along3, aside3), py(along3, aside3), kWhite);
    };
    triangle(1, 0, 0, 0.85f, 0, -0.85f);
    triangle(0, 0.28f, -1, 0.28f, -1, -0.28f);
    triangle(0, 0.28f, -1, -0.28f, 0, -0.28f);
}

// A move as you'd put it in: arrows, then buttons. Gives the width; draws only when `draw`.
float Input(Canvas& canvas, float x, float y, float size, const Move& move, bool draw = true)
{
    const float start = x, step = size + 3;
    const auto word = [&](const std::string& text, ImU32 colour) {
        if (draw) canvas.Text(x, y, size * 0.8f, colour, text);
        x += canvas.Width(text, size * 0.8f) + 7;
    };
    const auto arrow = [&](char pad) {
        if (draw) Arrow(canvas, x + size / 2, y, size, pad);
        x += step;
    };
    if (move.in_air) word("AIR", kChanged);
    switch (move.motion) {
    case Motion::kStand: case Motion::kJumping: case Motion::kMash: break;
    case Motion::kChargeForward: word("HOLD", kDim), arrow('4'), arrow('6'); break;
    case Motion::kChargeUp: word("HOLD", kDim), arrow('2'), arrow('8'); break;
    case Motion::kSpin: word("360", kWhite); break;
    case Motion::kTwoSpins: word("720", kWhite); break;
    case Motion::kDash: arrow('6'), arrow('6'); break;
    default:
        if (move.motion != Motion::kDemon)
            for (const char pad : DirectionsOf(move.motion)) arrow(pad);
    }
    static constexpr std::array<const char*, size_t(Button::kCount)> kNames{"LP", "MP", "HP", "LK", "MK", "HK", "PP", "KK", "LP+LK", "MP+MK", ""};
    std::string name = move.motion == Motion::kDemon ? "LP LP > LK HP" : kNames[size_t(move.button)];
    if (move.motion == Motion::kMash) name += " x5";
    if (!name.empty()) {
        const bool kick = move.button >= Button::kLK && move.button != Button::kPP && move.button <= Button::kKK;
        const bool both = move.button == Button::kThrow || move.button == Button::kOverhead || move.motion == Motion::kDemon;
        const float width = canvas.Width(name, size * 0.8f) + 12;
        const ImU32 colour = both ? kGrey : kick ? kRed : kBlue;
        if (draw) {
            canvas.Box(x, y - size / 2, x + width, y + size / 2, colour, colour);
            canvas.Text(x + 6, y, size * 0.8f, both ? kBlack : kWhite, name);
        }
        x += width;
    }
    return x - start;
}

void DrawFighter(Canvas& canvas, float x, float y, float right, float bottom, const Editor& editor)
{
    const colours::Picture* const picture = editor.Picture();
    if (!picture) return canvas.Text((x + right) / 2, (y + bottom) / 2, 20, kDim, "NO PICTURE", 0.5f);
    const float size = std::min({3.0f, (right - x - 16) / float(picture->width), (bottom - y - 24) / float(picture->height)});
    const float left = (x + right - size * float(picture->width)) / 2, top = bottom - 12 - size * float(picture->height);
    for (const auto& run : picture->runs) {
        const colours::Colour c = editor.Colours()[run.colour];
        canvas.Dots(left, top, size, run.x, run.y, run.width, IM_COL32(colours::ToFull(c.red), colours::ToFull(c.green), colours::ToFull(c.blue), 255));
    }
}

void DrawPick(Canvas& canvas, const Editor& editor)
{
    canvas.Text(640, 104, 20, kDim, "Pick a fighter, then one of four combos", 0.5f);
    Panel(canvas, 90, 130, 330, 590);
    for (int i = colours::kFirstFighter; i < kFighters; ++i) {
        const float y = 148 + 23.5f * float(i - colours::kFirstFighter);
        const bool selected = i == editor.Fighter();
        if (selected) {
            canvas.Box(90, y - 12, 330, y + 12, kBlack, kBlack);
            canvas.Triangle(92, y - 12, 100, y, 92, y + 12, kSelected);
        }
        canvas.Text(112, y, 21, selected ? kSelected : kText, colours::EntryName(i));
    }
    Panel(canvas, 350, 130, 590, 590);
    DrawFighter(canvas, 350, 130, 590, 590, editor);
    for (size_t i = 0; i < kCombos; ++i) {
        const float y = 130 + 117 * float(i);
        const bool lit = i == editor.ComboAt();
        Panel(canvas, 610, y, 1190, y + 109, lit);
        const Combo& combo = editor.Combos()[i];
        canvas.Text(626, y + 19, 20, lit ? kSelected : kText, "COMBO " + std::to_string(i + 1));
        canvas.Text(1176, y + 19, 17, combo.empty() ? kDim : kChanged, combo.empty() ? "EMPTY" : std::to_string(combo.size()) + (combo.size() == 1 ? " MOVE" : " MOVES"), 1);
        float x = 626, line = y + 52;
        for (size_t step = 0; step < combo.size(); ++step) {
            const float width = Input(canvas, 0, 0, 20, combo[step].move, false) + (step + 1 < combo.size() ? 22.0f : 0.0f);
            if (x + width > 1180) x = 626, line += 32;
            const float end = x + Input(canvas, x, line, 20, combo[step].move);
            if (step + 1 < combo.size()) canvas.Triangle(end + 7, line - 6, end + 14, line, end + 7, line + 6, kDim);
            x += width;
        }
    }
    float x = canvas.Button(90, 640, "A", kGreen, "OPEN");
    x = canvas.Button(x, 640, "B", kRed, "MAIN MENU");
    canvas.Text(x, 640, 18, kDim, "In a fight: click the right stick (R3) to play it, the left stick (L3) for the next one.");
    if (*editor.Notice()) canvas.Text(1190, 676, 20, kWrong, editor.Notice(), 1);
}

constexpr float kCard = 262, kGap = 18, kLeft = 90, kHigh = 150;

void DrawSteps(Canvas& canvas, const Editor& editor)
{
    const Combo& combo = editor.Current();
    canvas.Text(640, 104, 22, kSelected, std::string(colours::EntryName(editor.Fighter())) + "   COMBO " + std::to_string(editor.ComboAt() + 1), 0.5f);
    const size_t places = std::min(combo.size() + 1, kMostSteps);
    for (size_t i = 0; i < places; ++i) {
        const float x = kLeft + (kCard + kGap) * float(i % 4), y = 150 + (kHigh + 26) * float(i / 4), right = x + kCard;
        const bool lit = i == editor.StepAt();
        Panel(canvas, x, y, right, y + kHigh, lit);
        if (i == combo.size()) {
            canvas.Text((x + right) / 2, y + 62, 40, lit ? kSelected : kDim, "+", 0.5f);
            canvas.Text((x + right) / 2, y + 104, 18, lit ? kSelected : kDim, combo.empty() ? "FIRST MOVE" : "NEXT MOVE", 0.5f);
            continue;
        }
        const Step& step = combo[i];
        canvas.Text(x + 14, y + 22, 18, kDim, std::to_string(i + 1));
        const std::string name = NameOf(editor.Fighter(), step.move);
        const float size = std::min(21.0f, 21.0f * (kCard - 28) / std::max(1.0f, canvas.Width(name, 21)));
        canvas.Text(x + 14, y + 50, size, lit ? kSelected : kText, name);
        const float width = Input(canvas, 0, 0, 24, step.move, false);
        const float dots = std::min(24.0f, 24.0f * (kCard - 28) / width);
        Input(canvas, x + 14, y + 86, dots, step.move);
        if (i > 0 || step.wait)
            canvas.Text(x + 14, y + 126, 17, step.wait ? kChanged : kDim, step.wait ? "WAITS " + std::to_string(step.wait) + (step.wait == 1 ? " FRAME" : " FRAMES") : "AS SOON AS IT CAN");
        if (i + 1 < combo.size() && i % 4 != 3) canvas.Triangle(right + 4, y + 66, right + 14, y + 75, right + 4, y + 84, kText);
    }
    canvas.Text(kLeft, 532, 18, kDim, "Each move comes out the moment the game takes it. Make one wait if the combo needs it later.", 0, 1100);
    const bool on_move = editor.StepAt() < combo.size();
    float x = canvas.Button(kLeft, 600, "A", kGreen, on_move ? "CHANGE MOVE" : "PICK A MOVE");
    x = canvas.Button(x, 600, "X", kBlue, "PUT ONE IN AFTER", on_move && combo.size() < kMostSteps ? kText : kDim);
    x = canvas.Button(x, 600, "Y", kYellow, "TAKE OUT", on_move ? kText : kDim);
    canvas.Button(x, 600, "B", kRed, "SAVE AND GO BACK");
    x = canvas.Button(kLeft, 642, "LB", kGrey, "");
    x = canvas.Button(x - 22, 642, "RB", kGrey, "MOVE IT ALONG", on_move ? kText : kDim);
    x = canvas.Button(x, 642, "LT", kGrey, "");
    canvas.Button(x - 22, 642, "RT", kGrey, "LESS OR MORE WAIT", on_move ? kText : kDim);
}

void DrawMoves(Canvas& canvas, const Editor& editor)
{
    canvas.Text(640, 104, 22, kSelected, std::string(colours::EntryName(editor.Fighter())) + "   MOVE " + std::to_string(editor.StepAt() + 1), 0.5f);
    const auto& rows = MovesOf(editor.Fighter());
    const float step = std::min(24.0f, 470.0f / float(rows.size() + 4));
    Panel(canvas, 90, 126, 690, 622);
    float y = 126 + step * 0.75f;
    auto kind = MoveRow::Kind::kOther;
    for (size_t i = 0; i < rows.size(); ++i, y += step) {
        const MoveRow& row = rows[i];
        if (i == 0 || row.kind != kind) {
            constexpr const char* kTitles[] = {"PUNCHES AND KICKS", "SPECIAL MOVES", "SUPER ARTS (THE ONE YOU PICKED)", "OTHERS"};
            canvas.Text(106, y, step * 0.72f, kDim, kTitles[size_t(row.kind)]);
            y += step;
            kind = row.kind;
        }
        const bool lit = i == editor.RowAt();
        if (lit) {
            canvas.Box(91, y - step / 2, 689, y + step / 2, kBlack, kBlack);
            canvas.Triangle(92, y - step / 2, 100, y, 92, y + step / 2, kSelected);
        }
        canvas.Text(122, y, step * 0.86f, lit ? kSelected : kText, std::string(row.name));
        if (row.buttons.size() < 2) continue;
        constexpr const char* kNames[] = {"LP", "MP", "HP", "LK", "MK", "HK", "EX", "EX"};
        const float across = 44, first = 676 - across * float(row.buttons.size());
        for (size_t b = 0; b < row.buttons.size(); ++b) {
            const bool on = lit && b == editor.ButtonAt();
            canvas.Text(first + across * (float(b) + 0.5f), y, step * 0.76f, on ? kSelected : lit ? kText : kDim, kNames[size_t(row.buttons[b])], 0.5f);
            if (on) canvas.Frame(first + across * float(b) + 1, y - step / 2 + 1, first + across * float(b + 1) - 1, y + step / 2 - 1, kSelected);
        }
    }
    const Move move = editor.Picked();
    Panel(canvas, 720, 126, 1190, 622);
    DrawFighter(canvas, 720, 126, 1190, 450, editor);
    canvas.Text(955, 488, 26, kSelected, NameOf(editor.Fighter(), move), 0.5f);
    Input(canvas, 955 - Input(canvas, 0, 0, 28, move, false) / 2, 534, 28, move);
    if (move.in_air) canvas.Text(955, 580, 17, kDim, editor.StepAt() == 0 ? "He jumps in with it." : "He has to be in the air by then.", 0.5f);
    else if (IsCharge(move.motion)) canvas.Text(955, 580, 17, kDim, "He holds back or down through the moves before it.", 0.5f);
    float x = canvas.Button(90, 660, "A", kGreen, "PICK THIS");
    canvas.Button(x, 660, "B", kRed, "BACK");
}

}  // namespace

void Draw(ImDrawList& list, const ImVec2& window, const Editor& editor, const Fonts& fonts)
{
    if (window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    canvas.Box(-3000, -3000, 4280, 3720, IM_COL32(26, 26, 32, 255), IM_COL32(4, 4, 6, 255));
    canvas.Text(640, 62, 38, kText, "COMBO EDIT", 0.5f);
    if (editor.On() == Editor::Screen::kPick) DrawPick(canvas, editor);
    else if (editor.On() == Editor::Screen::kSteps) DrawSteps(canvas, editor);
    else DrawMoves(canvas, editor);
}

void DrawStrip(ImDrawList& list, const ImVec2& window, const Strip& strip, const Fonts& fonts)
{
    if (window.x < 1 || window.y < 1 || strip.combo.empty()) return;
    Canvas canvas(list, window, fonts);
    constexpr float kSize = 18, kY = 566;
    float width = 0;
    for (const Step& step : strip.combo) width += Input(canvas, 0, 0, kSize, step.move, false) + 24;
    width = std::max(width, 420.0f);
    const float left = 640 - width / 2 - 14, right = 640 + width / 2 + 14;
    canvas.Box(left, kY - 46, right, kY + 22, IM_COL32(0, 0, 0, 190), IM_COL32(0, 0, 0, 190));
    using enum Player::Result;
    const std::string wrong = "MOVE " + std::to_string(strip.wrong + 1);
    std::string says = strip.of > 1 ? "R3 PLAY   L3 NEXT" : "R3 PLAY";
    ImU32 colour = kDim;
    if (strip.playing) says = "PLAYING", colour = kSelected;
    else if (strip.result == kLinks) says = "IT LINKS", colour = kGood;
    else if (strip.result == kDropped) says = "DROPPED AT " + wrong, colour = kWrong;
    else if (strip.result == kNotOut) says = wrong + " DIDN'T COME OUT", colour = kWrong;
    else if (strip.result == kBlocked) says = "BLOCKED", colour = kWrong;
    canvas.Text(left + 14, kY - 28, 18, kText, "COMBO " + std::to_string(strip.number + 1));
    canvas.Text(right - 14, kY - 28, 18, colour, says, 1);
    float x = left + 14;
    const bool ended = !strip.playing && strip.result != kNone && strip.result != kStopped;
    for (size_t i = 0; i < strip.combo.size(); ++i) {
        const float end = x + Input(canvas, x, kY, kSize, strip.combo[i].move);
        const bool good = strip.playing ? i < strip.at : ended && (strip.result == kLinks || (strip.result != kBlocked && i < strip.wrong));
        const bool bad = ended && strip.result != kLinks && i == strip.wrong;
        const ImU32 under = bad ? kWrong : good ? kGood : strip.playing && i == strip.at ? kSelected : 0;
        if (under) canvas.Box(x, kY + 12, end, kY + 15, under, under);
        if (i + 1 < strip.combo.size()) canvas.Triangle(end + 8, kY - 5, end + 14, kY, end + 8, kY + 5, kDim);
        x = end + 24;
    }
}

}  // namespace sf3tsoereborn::combos
