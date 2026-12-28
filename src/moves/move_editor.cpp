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
        if (!move.choice || Has(now_, move)) rows.push_back(&move);
    return rows;
}

std::vector<const Move*> MoveEditor::New() const
{
    std::vector<const Move*> rows;
    for (const Move& move : MovesOf(fighter_))
        if (move.choice && !Has(now_, move)) rows.push_back(&move);
    return rows;
}

const Move* MoveEditor::Shown() const
{
    if (screen_ != Screen::kMoves && screen_ != Screen::kAdd) return nullptr;
    const auto rows = screen_ == Screen::kMoves ? Rows() : New();
    return size_t(row_) < rows.size() ? rows[size_t(row_)] : nullptr;
}

MoveEditor::Wish MoveEditor::Press(uint32_t buttons)
{
    if (!buttons) return Wish::kNothing;
    notice_.clear();
    switch (screen_) {
    case Screen::kFighters: return PressFighters(buttons);
    case Screen::kSlots: return PressSlots(buttons);
    case Screen::kMoves: return PressMoves(buttons);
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
    fighter_ = 1 + Step(buttons, fighter_ - 1, kFighterCount - 1);  // without Gill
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
        now_.off = 0, now_.added = 0, row_ = 0;
        notice_ = "ALL ORIGINAL";
        return Wish::kNothing;
    }
    if (buttons & Pad::kA) {
        if (OnAdd()) {
            screen_ = Screen::kAdd, row_ = 0;
            return Wish::kNothing;
        }
        const Move& move = *rows[size_t(row_)];
        const uint64_t off = now_.off;
        const uint32_t added = now_.added;
        Toggle(fighter_, now_, move);
        if (!move.choice && now_.added != added) notice_ = "SHORYUKEN TAKEN OFF:  SAME MOTION";
        if (move.choice && now_.off != off) notice_ = "DRAGON SMASH IS BACK";
        row_ = std::min(row_, int(Rows().size()));
        return Wish::kNothing;
    }
    row_ = Step(buttons, row_, int(rows.size()) + 1);
    return Wish::kNothing;
}

MoveEditor::Wish MoveEditor::PressAdd(uint32_t buttons)
{
    const auto rows = New();
    const auto back = [&](const Move* to) {
        screen_ = Screen::kMoves;
        const auto now = Rows();
        row_ = int(std::ranges::find(now, to) - now.begin());
    };
    if (buttons & Pad::kB) return back(nullptr), Wish::kNothing;
    if (buttons & Pad::kA && !rows.empty()) {
        const Move* const move = rows[size_t(row_)];
        const uint64_t off = now_.off;
        Toggle(fighter_, now_, *move);
        notice_ = now_.off != off ? "ADDED.  DRAGON SMASH TAKEN OFF:  SAME MOTION" : "ADDED";
        back(move);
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
