#include "moves/move_editor.h"

#include <algorithm>
#include <utility>

#include "colours/colour_editor.h"

namespace sf3tsoereborn::moves {

using Pad = colours::Presses;

namespace {

// Up or down in a list that goes round.
int Step(uint32_t buttons, int at, int count)
{
    if (count <= 0) return 0;
    if (buttons & Pad::kUp) at = (at + count - 1) % count;
    if (buttons & Pad::kDown) at = (at + 1) % count;
    return std::min(at, count - 1);
}

}  // namespace

std::vector<const Move*> MoveEditor::Rows() const
{
    std::vector<const Move*> rows;
    for (const Move& move : MovesOf(fighter_))
        if (!move.choice || move.kind == Move::kEffect || Has(now_, move)) rows.push_back(&move);
    std::ranges::stable_sort(rows, {}, &Move::kind);  // in the table the newest ones are last
    return rows;
}

std::vector<const Move*> MoveEditor::New() const
{
    std::vector<const Move*> rows;
    for (const Move& move : MovesOf(fighter_))
        if (move.choice && move.kind != Move::kEffect && !Has(now_, move)) rows.push_back(&move);
    return rows;
}

const Move* MoveEditor::Shown() const
{
    if (screen_ == Screen::kInput) return changing_;
    if (screen_ != Screen::kMoves && screen_ != Screen::kAdd) return nullptr;
    const auto rows = screen_ == Screen::kMoves ? Rows() : New();
    return size_t(row_) < rows.size() ? rows[size_t(row_)] : nullptr;
}

MoveEditor::Wish MoveEditor::Press(uint32_t buttons)
{
    if (!buttons) return Wish::kNothing;
    notice_.clear();
    if (question_) {
        PressQuestion(buttons);
        return Wish::kNothing;
    }
    switch (screen_) {
    case Screen::kFighters: return PressFighters(buttons);
    case Screen::kSlots: return PressSlots(buttons);
    case Screen::kMoves: return PressMoves(buttons);
    case Screen::kInput: return PressInput(buttons);
    case Screen::kAdd: return PressAdd(buttons);
    case Screen::kName: return PressName(buttons);
    }
    return Wish::kNothing;
}

void MoveEditor::Saved(bool worked) { notice_ = worked ? "SAVED" : "IT COULDN'T BE SAVED"; }

MoveEditor::Wish MoveEditor::PressFighters(uint32_t buttons)
{
    if (buttons & Pad::kB) return Wish::kClose;
    if (buttons & (Pad::kA | Pad::kRight)) {
        screen_ = Screen::kSlots;
        return Wish::kNothing;
    }
    fighter_ = Step(buttons, fighter_, kFighterCount);
    slot_ = 0;
    return Wish::kNothing;
}

MoveEditor::Wish MoveEditor::PressSlots(uint32_t buttons)
{
    const bool sure = std::exchange(emptying_, false);
    Custom& at = customs_[size_t(fighter_)][size_t(slot_)];
    if (buttons & (Pad::kB | Pad::kLeft)) {
        if (!sure) screen_ = Screen::kFighters;
        return Wish::kNothing;
    }
    if (buttons & Pad::kA) {
        now_ = at, row_ = 0;
        screen_ = Screen::kMoves;
        return Wish::kNothing;
    }
    if (buttons & Pad::kY && at.used) {
        now_ = at, typed_ = at.name, letter_ = 0, renaming_ = true;
        screen_ = Screen::kName;
        return Wish::kNothing;
    }
    if (buttons & Pad::kX && at.used) {
        if (!sure) {
            emptying_ = true;
            return Wish::kNothing;
        }
        at = {};
        return Wish::kSave;
    }
    if (buttons & Pad::kBack && at.used) {
        copy_ = at, copied_from_ = fighter_;
        notice_ = "COPIED";
        return Wish::kNothing;
    }
    if (buttons & Pad::kStart && copy_) {
        if (copied_from_ != fighter_) {
            notice_ = "THAT ONE IS ANOTHER FIGHTER'S";
            return Wish::kNothing;
        }
        if (at.used) {
            notice_ = "THERE IS ONE HERE ALREADY";
            return Wish::kNothing;
        }
        at = *copy_, at.name.clear();
        return Wish::kSave;
    }
    slot_ = Step(buttons, slot_, kSlots);
    return Wish::kNothing;
}

MoveEditor::Wish MoveEditor::PressMoves(uint32_t buttons)
{
    const auto rows = Rows();
    if (buttons & Pad::kB) {
        const Custom& before = At(slot_);
        if (!before.used && now_ == Custom{}) {  // nothing was done
            screen_ = Screen::kSlots;
            return Wish::kNothing;
        }
        if (!before.used) {  // a new one gets a name first
            now_.used = true, typed_.clear(), letter_ = 0, renaming_ = false;
            screen_ = Screen::kName;
            return Wish::kNothing;
        }
        return Store();
    }
    if (buttons & Pad::kBack) {
        now_.off = 0, now_.added = 0, now_.inputs = 0, now_.super_inputs = 0, now_.own_supers = 0, now_.versions = 0, row_ = 0;
        notice_ = "ALL ORIGINAL";
        return Wish::kNothing;
    }
    if (buttons & Pad::kA) {
        if (OnAdd()) {
            screen_ = Screen::kAdd, row_ = 0;
            return Wish::kNothing;
        }
        const Move& move = *rows[size_t(row_)];
        Custom after = now_;
        Toggle(fighter_, after, move);
        Change(move, std::move(after));
        return Wish::kNothing;
    }
    if (buttons & (Pad::kX | Pad::kY) && !OnAdd()) {
        const Move& move = *rows[size_t(row_)];
        if (!Has(now_, move)) notice_ = "PUT IT BACK FIRST";
        else if (buttons & Pad::kY) {
            if (OwnerOf(fighter_, now_, move)) NextVersion(fighter_, now_, move);
            else notice_ = "THERE IS ONLY ONE VERSION OF IT";
        } else if (CanChange(fighter_, move)) {
            const Input now = InputOf(fighter_, now_, move);
            changing_ = &move, kick_ = now.kick;
            const auto motions = Motions();
            const auto found = std::ranges::find(motions, now.motion < 0 ? int(kOwnMotion) : now.motion);
            input_row_ = found == motions.end() ? 0 : int(found - motions.begin());
            screen_ = Screen::kInput;
        } else {
            notice_ = "THIS ONE KEEPS ITS INPUT";
        }
        return Wish::kNothing;
    }
    row_ = Step(buttons, row_, int(rows.size()) + 1);
    return Wish::kNothing;
}

// What went off or came back by itself
void MoveEditor::SayWhatElse(const Custom& before, const Move* pressed)
{
    for (const Move& move : MovesOf(fighter_)) {
        if (&move == pressed || Has(before, move) == Has(now_, move)) continue;
        notice_ = std::string(move.name) + (Has(now_, move) ? " IS BACK" : move.kind == Move::kEffect ? " OFF" : " TAKEN OFF:  SAME INPUT");
    }
}

MoveEditor::Wish MoveEditor::PressInput(uint32_t buttons)
{
    if (buttons & Pad::kB) {
        screen_ = Screen::kMoves;
        return Wish::kNothing;
    }
    if (buttons & (Pad::kA | Pad::kY)) {
        const Input wanted = buttons & Pad::kY ? OwnInput(*changing_) : InputAt(input_row_);
        Custom after = now_;
        // Its own may not be one of the list, so that's asked for with none.
        SetInput(fighter_, after, *changing_, wanted == OwnInput(*changing_) ? Input{} : wanted);
        Change(*changing_, std::move(after));
        return Wish::kNothing;
    }
    if (buttons & (Pad::kLeft | Pad::kRight)) kick_ = !kick_;
    input_row_ = Step(buttons, input_row_, int(Motions().size()));
    return Wish::kNothing;
}

void MoveEditor::Change(const Move& move, Custom after)
{
    const Clash clash = ClashOf(fighter_, now_, after, move);
    if (clash) question_ = Question{&move, clash, after, MotionOf(fighter_, after, move)};
    else Use(move, after);
}

void MoveEditor::Use(const Move& move, const Custom& after)
{
    const Custom before = std::exchange(now_, after);
    const bool added = screen_ == Screen::kAdd;
    if (added) notice_ = "ADDED";
    else if (screen_ == Screen::kInput && !(before == after)) notice_ = "INPUT CHANGED";
    SayWhatElse(before, &move);
    const bool stays = screen_ == Screen::kMoves;
    screen_ = Screen::kMoves;
    const auto rows = Rows();
    row_ = stays ? std::min(row_, int(rows.size())) : int(std::ranges::find(rows, &move) - rows.begin());
}

void MoveEditor::PressQuestion(uint32_t buttons)
{
    if (buttons & (Pad::kUp | Pad::kDown)) question_->yes = !question_->yes;
    else if (buttons & Pad::kB) question_.reset();
    else if (buttons & Pad::kA) {
        const Question answered = *std::exchange(question_, std::nullopt);
        if (answered.yes) Use(*answered.move, answered.after);
    }
}

MoveEditor::Wish MoveEditor::PressAdd(uint32_t buttons)
{
    const auto rows = New();
    if (buttons & Pad::kB) {
        screen_ = Screen::kMoves, row_ = int(Rows().size());
        return Wish::kNothing;
    }
    if (buttons & Pad::kA && !rows.empty()) {
        const Move& move = *rows[size_t(row_)];
        Custom after = now_;
        Toggle(fighter_, after, move);
        Change(move, std::move(after));
        return Wish::kNothing;
    }
    row_ = Step(buttons, row_, int(rows.size()));
    return Wish::kNothing;
}

MoveEditor::Wish MoveEditor::PressName(uint32_t buttons)
{
    const bool full = typed_.size() >= kLongestName;
    if (buttons & Pad::kStart) {
        now_.name = Clean(typed_);
        return Store();
    }
    if (buttons & Pad::kB) {
        screen_ = renaming_ ? Screen::kSlots : Screen::kMoves;
        if (!renaming_) now_.used = At(slot_).used;
        return Wish::kNothing;
    }
    if (buttons & Pad::kX) {
        if (!typed_.empty()) typed_.pop_back();
        return Wish::kNothing;
    }
    if (buttons & Pad::kY || (buttons & Pad::kA && letter_ == kSpace)) {
        if (!full && !typed_.empty()) typed_.push_back(' ');
        return Wish::kNothing;
    }
    if (buttons & Pad::kA) {
        if (!full) typed_.push_back(kLetters[size_t(letter_)]);
        return Wish::kNothing;
    }
    // SPACE is as wide as the three places that are left in the last row.
    int column = letter_ % kColumns, row = letter_ / kColumns;
    const auto wide = [](int in) { return in == kRows - 1 ? kSpace % kColumns + 1 : kColumns; };
    if (buttons & Pad::kUp) row = (row + kRows - 1) % kRows;
    if (buttons & Pad::kDown) row = (row + 1) % kRows;
    column = std::min(column, wide(row) - 1);
    if (buttons & Pad::kLeft) column = (column + wide(row) - 1) % wide(row);
    if (buttons & Pad::kRight) column = (column + 1) % wide(row);
    letter_ = row * kColumns + column;
    return Wish::kNothing;
}

MoveEditor::Wish MoveEditor::Store()
{
    now_.used = true;
    customs_[size_t(fighter_)][size_t(slot_)] = now_;
    screen_ = Screen::kSlots;
    return Wish::kSave;
}

}  // namespace sf3tsoereborn::moves
