#include "combos/combo_editor.h"

#include <algorithm>
#include <utility>

namespace sf3tsoereborn::combos {

void Editor::Loaded(const ComboSet& combos, std::shared_ptr<const colours::Picture> picture, const colours::Palette& palette)
{
    combos_ = saved_ = combos;
    picture_ = std::move(picture);
    palette_ = palette;
    notice_ = "";
}

Move Editor::Picked() const
{
    const MoveRow& row = MovesOf(fighter_)[row_];
    return {row.motion, row.buttons[std::min(button_, row.buttons.size() - 1)], row.in_air};
}

Editor::Wish Editor::Press(uint32_t buttons)
{
    if (!buttons) return Wish::kNothing;
    notice_ = "";
    if (screen_ == Screen::kPick) return PressPick(buttons);
    if (screen_ == Screen::kSteps) return PressSteps(buttons);
    PressMoves(buttons);
    return Wish::kNothing;
}

Editor::Wish Editor::PressPick(uint32_t buttons)
{
    if (buttons & Presses::kB) return Wish::kClose;
    if (buttons & (Presses::kUp | Presses::kDown)) {
        constexpr int kFirst = 1, kCount = kFighters - kFirst;  // without Gill
        fighter_ = kFirst + (fighter_ - kFirst + (buttons & Presses::kDown ? 1 : kCount - 1)) % kCount;
        return Wish::kLoad;
    }
    if (buttons & (Presses::kLeft | Presses::kRight | Presses::kLB | Presses::kRB))
        combo_ = (combo_ + (buttons & (Presses::kRight | Presses::kRB) ? 1 : kCombos - 1)) % kCombos;
    if (buttons & Presses::kA) {
        screen_ = Screen::kSteps;
        step_ = 0;
    }
    return Wish::kNothing;
}

Editor::Wish Editor::PressSteps(uint32_t buttons)
{
    Combo& now = combos_[combo_];
    const size_t places = std::min(now.size() + 1, kMostSteps);  // with the empty one
    if (buttons & Presses::kRight) step_ = (step_ + 1) % places;
    if (buttons & Presses::kLeft) step_ = (step_ + places - 1) % places;
    if (buttons & (Presses::kUp | Presses::kDown)) {
        constexpr size_t kAcross = 4;
        const size_t to = step_ < kAcross ? step_ + kAcross : step_ - kAcross;
        if (to < places) step_ = to;
    }
    const bool on_move = step_ < now.size();
    if (buttons & Presses::kA) OpenMoves();
    else if (buttons & Presses::kX && now.size() < kMostSteps && !now.empty()) {
        now.insert(now.begin() + std::ptrdiff_t(std::min(step_ + 1, now.size())), Step{});
        step_ = std::min(step_ + 1, now.size() - 1);
        OpenMoves();
    } else if (buttons & Presses::kY && on_move) {
        now.erase(now.begin() + std::ptrdiff_t(step_));
    } else if (buttons & (Presses::kLB | Presses::kRB) && on_move) {
        const size_t to = buttons & Presses::kRB ? step_ + 1 : step_ - 1;  // wraps past the start: not below the size either
        if (to < now.size()) std::swap(now[step_], now[to]), step_ = to;
    } else if (buttons & (Presses::kLT | Presses::kRT) && on_move) {
        now[step_].wait = std::clamp(now[step_].wait + (buttons & Presses::kRT ? 1 : -1), 0, kMostWait);
    } else if (buttons & Presses::kB) {
        screen_ = Screen::kPick;
        if (combos_ != saved_) {
            saved_ = combos_;
            return Wish::kSave;
        }
    }
    return Wish::kNothing;
}

void Editor::OpenMoves()
{
    screen_ = Screen::kMoves;
    row_ = button_ = 0;
    if (step_ >= Current().size()) return;
    const Move& move = Current()[step_].move;
    const auto& rows = MovesOf(fighter_);
    for (size_t row = 0; row < rows.size(); ++row) {
        const auto at = std::ranges::find(rows[row].buttons, move.button);
        if (rows[row].motion != move.motion || rows[row].in_air != move.in_air || at == rows[row].buttons.end()) continue;
        row_ = row;
        button_ = size_t(at - rows[row].buttons.begin());
    }
}

void Editor::PressMoves(uint32_t buttons)
{
    const auto& rows = MovesOf(fighter_);
    if (buttons & Presses::kDown) row_ = (row_ + 1) % rows.size();
    if (buttons & Presses::kUp) row_ = (row_ + rows.size() - 1) % rows.size();
    const size_t count = rows[row_].buttons.size();
    button_ = std::min(button_, count - 1);
    if (buttons & Presses::kRight) button_ = (button_ + 1) % count;
    if (buttons & Presses::kLeft) button_ = (button_ + count - 1) % count;
    if (buttons & Presses::kB) screen_ = Screen::kSteps;
    if (buttons & Presses::kA) {
        Combo& now = combos_[combo_];
        if (step_ < now.size()) now[step_].move = Picked();
        else now.push_back({Picked(), 0});
        // On to the next empty place, so that a new combo is quick to put together.
        if (step_ + 1 == now.size() && now.size() < kMostSteps) step_ = now.size();
        screen_ = Screen::kSteps;
    }
}

}  // namespace sf3tsoereborn::combos
