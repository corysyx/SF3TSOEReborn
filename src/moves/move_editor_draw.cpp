#include "moves/move_editor_draw.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "colours/fighters.h"
#include "lobby/canvas.h"
#include "moves/move_editor.h"
#include "moves/new_moves.h"
#include "moves/plates.h"

namespace sf3tsoereborn::moves {
namespace {

using namespace lobby;  // the canvas and the game's colours
using Screen = MoveEditor::Screen;

constexpr ImU32 kBlack = IM_COL32(0, 0, 0, 255), kGreen = IM_COL32(70, 170, 60, 255), kBlue = IM_COL32(60, 110, 210, 255), kOff = IM_COL32(225, 80, 80, 255);
constexpr float kTop = 130, kBottom = 632;

void Panel(Canvas& canvas, float x, float y, float right, float bottom, bool lit = false)
{
    canvas.Box(x, y, right, bottom, IM_COL32(44, 44, 52, 255), IM_COL32(18, 18, 22, 255));
    canvas.Frame(x, y, right, bottom, lit ? kSelected : IM_COL32(80, 80, 80, 255));
}

void Bar(Canvas& canvas, float x, float right, float y, float high)
{
    const float half = std::min(high * 0.4f, 14.0f);
    canvas.Box(x + 1, y - high / 2, right - 1, y + high / 2, kBlack, kBlack);
    canvas.Triangle(x + 2, y - half, x + 2 + half * 0.7f, y, x + 2, y + half, kSelected);
}

// An arrow as on a stick, `angle` clockwise from the right
void Arrow(Canvas& canvas, float x, float y, float angle, ImU32 colour)
{
    const float a = angle * 3.14159265f / 180, c = std::cos(a), s = std::sin(a);
    const auto at = [&](float along, float across) { return ImVec2{x + c * along - s * across, y + s * along + c * across}; };
    const auto triangle = [&](ImVec2 p, ImVec2 q, ImVec2 r) { canvas.Triangle(p.x, p.y, q.x, q.y, r.x, r.y, colour); };
    triangle(at(8, 0), at(0, 7), at(0, -7));
    triangle(at(0.5f, 2.3f), at(-8, 2.3f), at(-8, -2.3f));
    triangle(at(0.5f, 2.3f), at(-8, -2.3f), at(0.5f, -2.3f));
}

// How a move is done: arrows and words
constexpr struct { const char* word; float angle; } kArrows[] = {{"f", 0}, {"df", 45}, {"d", 90}, {"db", 135}, {"b", 180}, {"u", 270}};
constexpr float kArrow = 19, kWord = 17;
const float* AngleOf(const std::string& word)
{
    const auto found = std::ranges::find_if(kArrows, [&](const auto& each) { return word == each.word; });
    return found == std::end(kArrows) ? nullptr : &found->angle;
}
std::vector<std::pair<std::string, float>> PartsOf(const Canvas& canvas, const char* motion)  // each with its width
{
    std::vector<std::pair<std::string, float>> parts;
    std::istringstream in(motion);
    for (std::string word; in >> word;) parts.emplace_back(word, AngleOf(word) ? kArrow : canvas.Width(word, kWord) + 10);
    return parts;
}
float MotionWidth(const Canvas& canvas, const char* motion)
{
    float width = 0;
    for (const auto& [word, wide] : PartsOf(canvas, motion)) width += wide;
    return width;
}
void Motion(Canvas& canvas, float right, float y, const char* motion, ImU32 colour)  // ending at `right`
{
    float x = right - MotionWidth(canvas, motion);
    for (const auto& [word, wide] : PartsOf(canvas, motion)) {
        if (const float* const angle = AngleOf(word)) Arrow(canvas, x + wide / 2, y, *angle, colour);
        else canvas.Text(x + wide / 2, y, kWord, colour, word, 0.5f);
        x += wide;
    }
}

void DrawFighters(Canvas& canvas, const MoveEditor& editor, bool lit)
{
    constexpr float kStep = 24.4f;
    Panel(canvas, 60, kTop, 320, kBottom, lit);
    for (int i = 0; i < kFighterCount; ++i) {
        const float y = 149 + kStep * float(i);
        const bool at = i == editor.Fighter();
        if (at && lit) Bar(canvas, 60, 320, y, 25);
        else if (at) canvas.Box(61, y - 12.5f, 319, y + 12.5f, kBlack, kBlack);
        canvas.Text(82, y, 21, at ? kSelected : kText, colours::kRoster[size_t(i)].name);
        const auto made = std::ranges::count_if(editor.All()[size_t(i)], &Custom::used);
        if (made) canvas.Text(306, y, 15, kChanged, std::to_string(made), 1);
    }
}

// The fighter in his panel: standing, or doing the move over and over
void DrawDoing(Canvas& canvas, const MoveEditor& editor, const Drawn& drawn, double seconds)
{
    constexpr float kLeft = 840, kRight = 1220, kEnd = 560, kFoot = 540;
    Panel(canvas, kLeft, kTop, kRight, kEnd);
    const Move* const move = editor.Shown();
    const std::vector<Shot> shots = move ? ShotsOf(editor.Fighter(), editor.Now(), *move) : std::vector<Shot>{};
    int number = drawn.stands;
    float size = 2.7f;
    if (!shots.empty()) {
        constexpr int kWait = 30;  // on the last one
        int all = kWait;
        size = 2.1f;
        for (const Shot& shot : shots) all += shot.time;
        int now = int(std::fmod(seconds * 60, double(all)));
        number = shots.back().picture;
        for (const Shot& shot : shots) {
            if (now < shot.time) {
                number = shot.picture;
                break;
            }
            now -= shot.time;
        }
    }
    const colours::Picture* const picture = drawn.picture ? drawn.picture(number) : nullptr;
    if (!picture) return canvas.Text((kLeft + kRight) / 2, (kTop + kEnd) / 2, 20, kDim, "NO PICTURE", 0.5f);
    std::array<ImU32, 64> colours;
    for (size_t i = 0; i < colours.size(); ++i) {
        const auto c = drawn.colours[i];
        colours[i] = IM_COL32(colours::ToFull(c.red), colours::ToFull(c.green), colours::ToFull(c.blue), 255);
    }
    // As in the game: from the point between his feet. What would stick out of the panel stays out of it.
    const float left = (kLeft + kRight) / 2 + size * float(picture->left), top = kFoot + size * float(picture->top);
    const int first = int(std::ceil((kLeft + 2 - left) / size)), last = int(std::floor((kRight - 2 - left) / size));
    const int highest = int(std::ceil((kTop + 2 - top) / size)), lowest = int(std::floor((kEnd - 2 - top) / size));
    for (const colours::Picture::Run& run : picture->runs) {
        const int from = std::max(int(run.x), first), to = std::min(int(run.x) + int(run.width), last);
        if (int(run.y) >= highest && int(run.y) < lowest && to > from) canvas.Dots(left, top, size, from, run.y, to - from, colours[run.colour]);
    }
}

std::string Said(const Changed& changed)
{
    std::string text;
    if (changed.added) text += std::to_string(changed.added) + " ADDED";
    if (changed.off) text += (text.empty() ? "" : "   ") + std::to_string(changed.off) + " TAKEN OFF";
    if (const int other = changed.motions + changed.versions) text += (text.empty() ? "" : "   ") + std::to_string(other) + " CHANGED";
    return text.empty() ? "NOTHING CHANGED" : text;
}

void Notice(Canvas& canvas, const MoveEditor& editor)
{
    if (!editor.Notice().empty()) canvas.Text(1220, 694, 18, kChanged, editor.Notice(), 1);
}

void DrawSlots(Canvas& canvas, const MoveEditor& editor)
{
    const bool on = editor.On() == Screen::kSlots;
    DrawFighters(canvas, editor, !on);
    Panel(canvas, 340, kTop, 820, kBottom, on);
    canvas.Text(410, 172, 24, kDim, "ORIGINAL");
    canvas.Text(804, 172, 16, kDim, "ALWAYS THERE", 1);
    for (int i = 0; i < kSlots; ++i) {
        const float y = 252 + 80 * float(i);
        const Custom& each = editor.At(i);
        const bool at = on && i == editor.Slot();
        if (at) Bar(canvas, 340, 820, y, 64);
        canvas.Text(372, y, 20, kDim, std::to_string(i + 1));
        canvas.Text(410, y, 27, at ? kSelected : each.used ? kText : kDim, NameOf(each, i));
        const int count = CountOf(editor.Fighter(), each);
        canvas.Text(804, y, 17, each.used ? kChanged : kDim, each.used ? std::to_string(count) + (count == 1 ? " MOVE" : " MOVES") : "EMPTY", 1);
    }
    const Custom& now = editor.At(editor.Slot());
    canvas.Text(1030, 584, 22, kSelected, on ? editor.Title() : colours::kRoster[size_t(editor.Fighter())].name, 0.5f);
    if (on) canvas.Text(1030, 612, 18, now.used ? kChanged : kDim, now.used ? Said(ChangesOf(editor.Fighter(), now)) : "EMPTY", 0.5f);

    float x = canvas.Button(60, 660, "A", kGreen, !on ? "NEXT" : now.used ? "CHANGE ITS MOVES" : "MAKE ONE", kSelected);
    if (on && now.used) {
        x = canvas.Button(x, 660, "Y", kYellow, "RENAME");
        x = canvas.Button(x, 660, "BACK", kGrey, "COPY");
    }
    if (on && !now.used && editor.HasCopy()) canvas.Button(x, 660, "START", kGrey, "PASTE IT HERE");
    x = canvas.Button(60, 694, "B", kRed, on ? "ANOTHER FIGHTER" : "MAIN MENU");
    if (on && now.used) canvas.Button(x, 694, "X", kBlue, editor.AsksToEmpty() ? "PRESS AGAIN TO EMPTY IT" : "EMPTY IT", editor.AsksToEmpty() ? kOff : kText);
}

std::string OwnerName(const MoveEditor& editor, const Move& move)
{
    const int owner = OwnerOf(editor.Fighter(), editor.Now(), move);
    return owner ? std::string(colours::kRoster[size_t(owner)].name) + "'S" : "";
}

void DrawMoves(Canvas& canvas, const MoveEditor& editor)
{
    Panel(canvas, 60, kTop, 820, kBottom, true);
    const auto rows = editor.Rows();
    constexpr const char* kKinds[] = {"SPECIAL MOVES", "SUPER ARTS", "EFFECTS"};
    int kinds = 0, last = -1;
    for (const Move* move : rows)
        if (int(move->kind) != last) last = move->kind, ++kinds;
    const float step = std::min(36.0f, (kBottom - kTop - 16) / (float(rows.size()) + 1 + 0.75f * float(kinds)));
    float y = kTop + 8 + step * 0.4f;
    last = -1;
    for (size_t i = 0; i < rows.size(); ++i) {
        const Move& move = *rows[i];
        if (int(move.kind) != last) {
            last = move.kind;
            canvas.Text(80, y, 15, kDim, move.kind == Move::kEffect && editor.Fighter() == kAkuma ? "EX MOVES AND SHIN AKUMA" : kKinds[last]);
            y += step * 0.8f;
        }
        const bool at = int(i) == editor.Row(), has = Has(editor.Now(), move);
        const ImU32 colour = at ? kSelected : has ? kText : kDim;
        const bool own = HasOwnInput(editor.Fighter(), editor.Now(), move);
        const bool others = has && DonorOf(editor.Fighter(), editor.Now(), move);
        if (at) Bar(canvas, 60, 820, y, step);
        canvas.Text(90, y, 21, colour, move.name);
        Motion(canvas, 690, y, MotionOf(editor.Fighter(), editor.Now(), move).c_str(), !at && has && !own ? kChanged : colour);
        canvas.Text(804, y, 17, has && (others || move.choice) ? kChanged : has ? kText : kOff, others ? OwnerName(editor, move) : move.kind == Move::kEffect ? (has ? "ON" : "OFF") : move.choice ? "ADDED" : has ? "ON" : "TAKEN OFF", 1);
        y += step;
    }
    if (editor.OnAdd()) Bar(canvas, 60, 820, y, step);
    canvas.Text(90, y, 21, editor.OnAdd() ? kSelected : kChanged, "+  ADD A MOVE");

    const Move* const move = editor.Shown();
    const bool has = move && Has(editor.Now(), *move);
    canvas.Text(1030, 584, 22, kSelected, move ? move->name : "ADD A MOVE", 0.5f);
    const bool changed = has && (DonorOf(editor.Fighter(), editor.Now(), *move) || !HasOwnInput(editor.Fighter(), editor.Now(), *move));
    if (move) canvas.Text(1030, 612, 18, has && (move->choice || changed) ? kChanged : has ? kDim : kOff, move->kind == Move::kEffect ? (has ? "ON" : "OFF") : move->choice ? "ADDED" : changed ? "CHANGED" : has ? "ORIGINAL MOVE" : "TAKEN OFF", 0.5f);
    const std::string owner = has ? OwnerName(editor, *move) : "";
    if (move && move->kind == Move::kEffect) canvas.Text(1030, 638, 17, kText, move->from, 0.5f);
    if (!owner.empty()) canvas.Text(1030, 638, 17, kText, owner + " VERSION: " + AboutVersion(editor.Fighter(), editor.Now(), *move), 0.5f);
    float x = canvas.Button(60, 660, "A", kGreen, editor.OnAdd() ? "SEE WHAT THERE IS" : move->kind == Move::kEffect ? (has ? "TURN IT OFF" : "TURN IT ON") : has ? "TAKE IT OFF" : "PUT IT BACK", kSelected);
    if (has && CanChange(editor.Fighter(), *move)) x = canvas.Button(x, 660, "X", kBlue, "CHANGE INPUT");
    if (!owner.empty()) canvas.Button(x, 660, "Y", kYellow, "OTHER VERSION");
    x = canvas.Button(60, 694, "B", kRed, "SAVE AND GO BACK");
    canvas.Button(x, 694, "BACK", kGrey, "ALL ORIGINAL");
}

void DrawInput(Canvas& canvas, const MoveEditor& editor)
{
    const Move& move = *editor.Changing();
    const int fighter = editor.Fighter();
    const Custom& now = editor.Now();
    Panel(canvas, 60, kTop, 820, kBottom, true);
    // The two kinds of button, side by side
    canvas.Triangle(84, 160, 98, 149, 98, 171, kGrey), canvas.Triangle(796, 160, 782, 149, 782, 171, kGrey);
    for (const bool kick : {false, true}) {
        const bool on = editor.Kick() == kick;
        const float x = kick ? 444.0f : 112.0f;
        canvas.Box(x, 140, x + 324, 180, on ? kSelected : kBlack, on ? IM_COL32(0xB0, 0x9C, 0x00, 255) : kBlack);
        canvas.Frame(x, 140, x + 324, 180, on ? kSelected : IM_COL32(80, 80, 80, 255));
        if (on) canvas.Plain(x + 162, 160, 24, IM_COL32(20, 20, 20, 255), kick ? "KICK" : "PUNCH", 0.5f);
        else canvas.Text(x + 162, 160, 24, kDim, kick ? "KICK" : "PUNCH", 0.5f);
    }
    const auto rows = editor.Motions();
    const Input own = OwnInput(move);
    const std::string has = MotionOf(fighter, now, move);
    const float step = std::min(46.6f, 420.0f / float(rows.size()));
    for (int i = 0; i < int(rows.size()); ++i) {
        const float y = 212 + step * float(i);
        const Input input = editor.InputAt(i);
        const bool at = i == editor.InputRow(), its_own = input == own || (input.motion == kOwnMotion && input.kick == own.kick);
        const ImU32 colour = at ? kSelected : kText;
        Custom would = now;
        SetInput(fighter, would, move, its_own ? Input{} : input);
        const std::string motion = MotionOf(fighter, would, move);
        const Move* const user = UserOf(fighter, now, move, its_own ? Input{} : input);
        if (at) Bar(canvas, 60, 820, y, step);
        canvas.Text(90, y, 21, colour, std::string(TitleOf(input.motion)));
        Motion(canvas, 530, y, motion.c_str(), colour);
        const bool is = motion == has;
        canvas.Text(804, y, 16, is ? kChanged : user ? kOff : kDim, is ? (its_own ? "NOW, ITS OWN" : "NOW") : user ? std::string("USED: ") + user->name : its_own ? "ITS OWN" : "", 1);
    }
    canvas.Text(1030, 584, 22, kSelected, move.name, 0.5f);
    canvas.Text(1030, 612, 16, kChanged, "LIGHT, MEDIUM AND HEAVY STAY THE SAME", 0.5f);
    float x = canvas.Button(60, 670, "A", kGreen, "USE THIS INPUT", kSelected);
    x = canvas.Arrows(x, 670, true);
    canvas.Text(x, 670, 18, kText, "PUNCH OR KICK"), x += canvas.Width("PUNCH OR KICK", 18) + 26;
    x = canvas.Button(x, 670, "Y", kYellow, "ITS OWN INPUT");
    canvas.Button(x, 670, "B", kRed, "BACK");
}

// Before a change that another move would lose by
void DrawQuestion(Canvas& canvas, const MoveEditor::Question& asks)
{
    canvas.Box(-3000, -3000, 4280, 3720, IM_COL32(0, 0, 0, 180), IM_COL32(0, 0, 0, 180));
    Panel(canvas, 340, 210, 940, 500);
    for (int i = 0; i < 3; ++i) canvas.Frame(338 - float(i), 208 - float(i), 942 + float(i), 502 + float(i), kSelected);
    canvas.Text(640, 252, 28, kSelected, "THIS INPUT IS ALREADY USED", 0.5f);
    const auto& [off, hidden, wins] = asks.clash;
    const std::string mine = asks.move->name;
    // Who has it: the one that would go, or the Super Arts on the other side
    const Move* const user = off ? off : wins == asks.move ? hidden.front() : wins;
    const bool many = !off && wins == asks.move && hidden.size() > 1;
    const std::string line = many ? std::to_string(hidden.size()) + " OF HIS OWN SUPER ARTS USE" : std::string(user->name) + " USES";
    constexpr float kGap = 14;
    const float words = canvas.Width(line, 20), all = words + kGap + MotionWidth(canvas, asks.motion.c_str());
    canvas.Text(640 - all / 2, 294, 20, kText, line);
    Motion(canvas, 640 + all / 2, 294, asks.motion.c_str(), kText);
    canvas.Text(640, 330, 20, kText, "USE IT FOR " + mine + (off ? " AND TAKE" : " TOO?"), 0.5f);
    canvas.Text(640, 356, 20, kText, off ? std::string(off->name) + " OFF?" : "THEN ONLY " + std::string(wins->name) + " COMES OUT.", 0.5f);
    for (const bool yes : {false, true}) {
        const float y = yes ? 456.0f : 408.0f;
        const bool at = yes == asks.yes;
        if (at) canvas.Box(341, y - 22, 939, y + 22, kBlack, kBlack), canvas.Triangle(352, y - 11, 364, y, 352, y + 11, kSelected);
        canvas.Text(640, y, 26, at ? kSelected : kText, yes ? "YES" : "NO, CHANGE NOTHING", 0.5f);
    }
}

void DrawAdd(Canvas& canvas, const MoveEditor& editor)
{
    Panel(canvas, 60, kTop, 820, kBottom, true);
    const auto rows = editor.New();
    if (rows.empty()) {
        const bool any = std::ranges::any_of(MovesOf(editor.Fighter()), [](const Move& move) { return move.choice != 0 && move.kind != Move::kEffect; });
        canvas.Text(440, 360, 26, kText, any ? "EVERY NEW MOVE IS IN ALREADY" : "NO NEW MOVES FOR THIS FIGHTER YET", 0.5f);
        if (!any) canvas.Text(440, 396, 18, kDim, "RYU, KEN AND SEAN HAVE THE FIRST ONES", 0.5f);
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        const float step = std::min(76.0f, 490.0f / float(std::max(rows.size(), size_t(1)))), y = kTop + step * 0.6f + step * float(i);
        const bool at = int(i) == editor.Row();
        if (at) Bar(canvas, 60, 820, y, step * 0.9f);
        canvas.Text(92, y - step * 0.17f, std::min(25.0f, step * 0.42f), at ? kSelected : kText, rows[i]->name);
        canvas.Text(92, y + step * 0.22f, std::min(16.0f, step * 0.32f), kDim, rows[i]->choice == kShinSmash ? rows[i]->from : std::string("FROM: ") + rows[i]->from);
        Motion(canvas, 804, y, rows[i]->motion, at ? kSelected : kText);
    }
    if (const Move* const move = editor.Shown()) canvas.Text(1030, 584, 22, kSelected, move->name, 0.5f);
    float x = 60;
    if (!rows.empty()) canvas.Button(x, 660, "A", kGreen, "ADD IT", kSelected);
    canvas.Button(x, 694, "B", kRed, "BACK");
}

void DrawName(Canvas& canvas, const MoveEditor& editor, double seconds)
{
    Panel(canvas, 340, 150, 940, 215, true);
    const bool blink = std::fmod(seconds, 1.0) < 0.5;
    canvas.Text(640, 183, 32, kSelected, editor.Typed() + (blink && editor.Typed().size() < kLongestName ? "_" : ""), 0.5f);
    const auto key = [&](float x, float y, float wide, const std::string& what, int place) {
        const bool at = place == editor.Letter();
        Panel(canvas, x, y - 25, x + wide, y + 25, at);
        canvas.Text(x + wide / 2, y, 25, at ? kSelected : kText, what, 0.5f);
    };
    for (int i = 0; i <= MoveEditor::kSpace; ++i) {
        const float x = 345 + 60 * float(i % MoveEditor::kColumns), y = 275 + 62 * float(i / MoveEditor::kColumns);
        if (i == MoveEditor::kSpace) key(x, y, 170, "SPACE", i);
        else key(x, y, 50, std::string(1, MoveEditor::kLetters[size_t(i)]), i);
    }
    canvas.Text(640, 540, 18, kDim, "LEAVE IT EMPTY AND IT IS CALLED CUSTOM " + std::to_string(editor.Slot() + 1), 0.5f);
    float x = canvas.Button(360, 600, "A", kGreen, "LETTER", kSelected);
    x = canvas.Button(x, 600, "X", kBlue, "RUB OUT");
    x = canvas.Button(x, 600, "START", kGrey, "SAVE", kSelected);
    canvas.Button(x, 600, "B", kRed, "BACK");
}

}  // namespace

void Draw(ImDrawList& list, const ImVec2& window, const MoveEditor& editor, const Drawn& drawn, const Fonts& fonts, double seconds)
{
    if (window.x < 1 || window.y < 1) return;
    Canvas canvas(list, window, fonts);
    canvas.Box(-3000, -3000, 4280, 3720, IM_COL32(26, 26, 32, 255), IM_COL32(4, 4, 6, 255));
    canvas.Text(640, 62, 38, kText, "MOVE EDIT", 0.5f);
    const Screen on = editor.On();
    const std::string who = colours::kRoster[size_t(editor.Fighter())].name;
    canvas.Text(640, 104, 22, kSelected,
                on == Screen::kFighters ? "PICK A FIGHTER"
                : on == Screen::kSlots ? who + "   PICK ONE OF FIVE"
                : on == Screen::kMoves ? who + "  >  " + editor.Title()
                : on == Screen::kInput ? who + "  >  INPUT FOR " + editor.Changing()->name
                : on == Screen::kAdd   ? who + "  >  ADD A MOVE"
                                       : who + "  >  GIVE IT A NAME",
                0.5f);
    if (on == Screen::kName) return DrawName(canvas, editor, seconds);
    if (on == Screen::kMoves) DrawMoves(canvas, editor);
    else if (on == Screen::kInput) DrawInput(canvas, editor);
    else if (on == Screen::kAdd) DrawAdd(canvas, editor);
    else DrawSlots(canvas, editor);
    DrawDoing(canvas, editor, drawn, seconds);
    Notice(canvas, editor);
    if (editor.Asks()) DrawQuestion(canvas, *editor.Asks());
}

}  // namespace sf3tsoereborn::moves
