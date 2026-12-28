// Plays a combo in the fight: each frame it looks at the fighter and gives the buttons for them. The next move starts as soon as the
// game takes it, so the timing is the best there is, plus the wait the player asked for. It only presses buttons, so nothing comes out
// that a player couldn't do. Works on the game's memory alone and changes nothing there. Standard library only.
#pragma once

#include <array>
#include <cstdint>

#include "combos/combo_set.h"

namespace sf3tsoereborn::combos {

// What the fight takes: directions as they are on screen, then the buttons.
inline constexpr uint16_t kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kDirections = 15;
uint16_t Switches(Button button);
// The directions of a motion for a fighter who looks right, as on a number pad, one after the other.
std::string_view DirectionsOf(Motion motion);

class Player {
public:
    enum class Result { kNone, kLinks, kDropped, kNotOut, kBlocked, kStopped };

    void Start(Combo combo);
    void Stop();
    bool Playing() const { return playing_; }
    // The buttons for this frame. The fighter's record is at `fighter`, see docs/online/dip-switches.md.
    uint16_t Frame(const uint8_t* base, uint32_t fighter);

    size_t At() const { return at_; }  // the move it's on
    Result Outcome() const { return result_; }
    size_t WrongAt() const { return wrong_; }  // the move that a result other than kLinks is about
    int FramesOf(size_t step) const { return frames_[step]; }  // when it came out, from the start; -1: it didn't

private:
    enum class Part { kWait, kMotion, kTap, kLast };
    struct Seen { int state, move, height, other_stop; bool touched, hurt, blocks, other_free; uint8_t cancels; };
    static Seen Look(const uint8_t* base, uint32_t fighter);
    bool Ready(const Seen& now) const;
    bool CameOut(const Seen& now) const;
    bool Charged() const;
    uint16_t Hold(const Seen& now) const;
    uint16_t Give(uint16_t switches);
    uint16_t Press(const Seen& now);
    void Next(const Seen& now);
    void Judge(const Seen& now);
    void End(Result result, size_t wrong);

    Combo combo_;
    std::array<int, kMostSteps> frames_{};
    std::array<bool, kMostSteps> touched_{};
    bool playing_ = false, jumped_ = false, any_hit_ = false, forward_right_ = true;
    Part part_ = Part::kWait;
    size_t at_ = 0, wrong_ = 0;
    int frame_ = 0, part_frame_ = 0, step_frame_ = 0, ready_frames_ = 0, free_frames_ = 0, back_ = 0, down_ = 0;
    Seen before_{};
    Result result_ = Result::kNone;
};

}  // namespace sf3tsoereborn::combos
