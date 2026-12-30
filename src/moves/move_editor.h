// Move Edit: what the buttons do. A fighter, one of his five versions, then his moves one by one; a name for it at the end.
// Standard library only; drawing is in move_editor_draw.cpp, and move_screen.cpp ties it to the game.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "moves/move_list.h"

namespace sf3tsoereborn::moves {

class MoveEditor {
public:
    enum class Screen { kFighters, kSlots, kMoves, kInput, kAdd, kName };
    enum class Wish { kNothing, kClose, kSave };  // what the caller has to do now
    // The letters to pick from, as they are on the screen, and then SPACE.
    static constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
    static constexpr int kColumns = 10, kSpace = int(kLetters.size()), kRows = 4;

    MoveEditor(Customs customs, int fighter) : customs_(std::move(customs)), fighter_(fighter) {}

    Wish Press(uint32_t buttons);  // colours::Presses
    void Saved(bool worked);

    Screen On() const { return screen_; }
    int Fighter() const { return fighter_; }
    int Slot() const { return slot_; }
    const Customs& All() const { return customs_; }
    const Custom& At(int slot) const { return customs_[size_t(fighter_)][size_t(slot)]; }
    const Custom& Now() const { return screen_ == Screen::kFighters || screen_ == Screen::kSlots ? At(slot_) : now_; }
    std::string Title() const { return NameOf(Now(), slot_); }

    // The rows of kMoves: the moves that he has or had, and after them one for more. The rows of kAdd: the new ones that aren't in.
    std::vector<const Move*> Rows() const;
    std::vector<const Move*> New() const;
    int Row() const { return row_; }
    bool OnAdd() const { return row_ == int(Rows().size()); }  // the row for more
    const Move* Shown() const;  // the one to show doing it, or none

    // kInput: the motions that a move can have, as rows, each with a punch or a kick.
    const Move* Changing() const { return changing_; }
    std::vector<int> Motions() const { return MotionsOf(fighter_, *changing_); }
    Input InputAt(int row) const { return {Motions()[size_t(row)], kick_}; }
    int InputRow() const { return input_row_; }
    bool Kick() const { return kick_; }

    // Before anything is changed that would take another move off, or keep one from coming out: the question, on top of the screen.
    struct Question {
        const Move* move;  // the one that was pressed
        Clash clash;
        Custom after;  // with a yes
        std::string motion;  // that both would have, as Move::motion
        bool yes = false;    // where the cursor is
    };
    const std::optional<Question>& Asks() const { return question_; }

    int Letter() const { return letter_; }
    const std::string& Typed() const { return typed_; }
    bool HasCopy() const { return copy_.has_value(); }
    bool AsksToEmpty() const { return emptying_; }
    const std::string& Notice() const { return notice_; }

private:
    Wish PressFighters(uint32_t buttons);
    Wish PressSlots(uint32_t buttons);
    Wish PressMoves(uint32_t buttons);
    Wish PressInput(uint32_t buttons);
    void PressQuestion(uint32_t buttons);
    void Change(const Move& move, Custom after);  // asks first if it has to
    void Use(const Move& move, const Custom& after);
    Wish PressAdd(uint32_t buttons);
    Wish PressName(uint32_t buttons);
    Wish Store();
    void SayWhatElse(const Custom& before, const Move* pressed);

    Customs customs_;
    int fighter_, slot_ = 0, row_ = 0, letter_ = 0;
    Screen screen_ = Screen::kFighters;
    Custom now_;  // the one that's being changed
    std::string typed_, notice_;
    std::optional<Custom> copy_;
    int copied_from_ = 0;  // which fighter
    bool emptying_ = false, renaming_ = false;
    std::optional<Question> question_;
    const Move* changing_ = nullptr;
    int input_row_ = 0;
    bool kick_ = false;
};

}  // namespace sf3tsoereborn::moves
