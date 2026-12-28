// Combo Edit: pick a fighter and one of his combos, put moves in it, change their timing. Standard library only; drawing is in
// combo_editor_draw.cpp, and combo_screen.cpp ties it to the game.
#pragma once

#include <cstdint>
#include <memory>

#include "colours/colour_editor.h"
#include "combos/combo_set.h"

namespace sf3tsoereborn::combos {

using Presses = colours::Presses;

class Editor {
public:
    enum class Screen { kPick, kSteps, kMoves };
    enum class Wish { kNothing, kClose, kLoad, kSave };  // what the caller has to do now

    explicit Editor(int fighter) : fighter_(fighter) {}
    void Loaded(const ComboSet& combos, std::shared_ptr<const colours::Picture> picture, const colours::Palette& palette);  // after kLoad
    void Saved(bool worked) { notice_ = worked ? "" : "COULDN'T SAVE"; }
    Wish Press(uint32_t buttons);

    Screen On() const { return screen_; }
    int Fighter() const { return fighter_; }
    size_t ComboAt() const { return combo_; }
    const ComboSet& Combos() const { return combos_; }
    const Combo& Current() const { return combos_[combo_]; }
    size_t StepAt() const { return step_; }  // one past the last: the empty place
    size_t RowAt() const { return row_; }
    size_t ButtonAt() const { return button_; }
    Move Picked() const;  // on the list of moves
    const char* Notice() const { return notice_; }
    const colours::Picture* Picture() const { return picture_.get(); }
    const colours::Palette& Colours() const { return palette_; }

private:
    Wish PressPick(uint32_t buttons);
    Wish PressSteps(uint32_t buttons);
    void PressMoves(uint32_t buttons);
    void OpenMoves();

    Screen screen_ = Screen::kPick;
    int fighter_;
    size_t combo_ = 0, step_ = 0, row_ = 0, button_ = 0;
    ComboSet combos_, saved_;
    std::shared_ptr<const colours::Picture> picture_;
    colours::Palette palette_{};
    const char* notice_ = "";
};

}  // namespace sf3tsoereborn::combos
