#include "combos/combo_player.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace sf3tsoereborn::combos {
namespace {

using enum Motion;

// Of a fighter
constexpr uint32_t kOther = 0x0C, kFacesRight = 0x0B, kState = 0x26, kMove = 0x28, kStop = 0x44, kHeight = 0x68, kCancels = 0x221, kTouched = 0x2E3;
constexpr int kNeutral = 0, kHit = 1, kCaught = 3, kAttacking = 4;  // kState
constexpr int kFirstGuard = 4, kLastGuard = 7;                      // kMove, while kHit
constexpr uint8_t kIntoSuper = 0x40, kIntoSpecial = 0x20, kIntoNormal = 0x18, kIntoDash = 0x02, kIntoJump = 0x01;  // kCancels

constexpr int kEach = 2;        // frames for each direction and each press
constexpr int kTaps = 4;        // presses before it waits for a new chance
constexpr int kCharge = 46;     // the game wants 42
constexpr int kGiveUp = 150;
constexpr int kAirSpecial = 40;  // the game wants 32 for some

int Half(const uint8_t* base, uint32_t at) { return int16_t(base[at] << 8 | base[at + 1]); }
uint32_t Word(const uint8_t* base, uint32_t at)
{
    return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
}

}  // namespace

uint16_t Switches(Button button)
{
    constexpr uint16_t kSwitches[] = {0x10, 0x20, 0x40, 0x100, 0x200, 0x400, 0x30, 0x300, 0x110, 0x220, 0};
    return kSwitches[size_t(button)];
}

std::string_view DirectionsOf(Motion motion)
{
    switch (motion) {
    case kLow: return "2";
    case kForward: return "6";
    case kBack: return "4";
    case kFireball: return "236";
    case kKickback: return "214";
    case kUppercut: return "623";
    case kReverseUppercut: return "421";
    case kHalfForward: return "41236";
    case kHalfBack: return "63214";
    case kChargeForward: return "6";
    case kChargeUp: return "8";
    case kSpin: return "6248";
    case kTwoSpins: return "62486248";
    case kSuper: return "236236";
    case kDash: return "656";
    case kJump: return "9";
    case kJumpUp: return "8";
    default: return "5";
    }
}

Player::Seen Player::Look(const uint8_t* base, uint32_t fighter)
{
    const uint32_t other = Word(base, fighter + kOther);
    const int other_state = Half(base, other + kState), other_move = Half(base, other + kMove);
    const bool guards = other_state == kHit && other_move >= kFirstGuard && other_move <= kLastGuard;
    return {.state = Half(base, fighter + kState), .move = Half(base, fighter + kMove), .height = Half(base, fighter + kHeight),
            .other_stop = Half(base, other + kStop), .touched = base[fighter + kTouched] != 0, .hurt = (other_state == kHit && !guards) || other_state == kCaught, .blocks = guards,
            .other_free = other_state == kNeutral || other_state == kAttacking, .cancels = base[fighter + kCancels]};
}

void Player::Start(Combo combo)
{
    *this = {};
    combo_ = std::move(combo);
    frames_.fill(-1);
    playing_ = !combo_.empty();
}

void Player::Stop()
{
    if (playing_) End(Result::kStopped, at_);
}

void Player::End(Result result, size_t wrong)
{
    playing_ = false;
    result_ = result;
    wrong_ = wrong;
}

// The game would take the move now.
bool Player::Ready(const Seen& now) const
{
    const Move& move = combo_[at_].move;
    if (move.in_air) {
        if (now.height <= 0) return false;
        // Jumping in: on the way down, so that it hits just before landing.
        if (IsNormal(move.motion) && at_ == 0) return now.height < before_.height && now.height < 72;
        if (!IsNormal(move.motion)) return now.height >= kAirSpecial && now.state == kNeutral;
        return now.state == kNeutral || (now.touched && now.cancels & kIntoNormal);
    }
    if (now.height > 0) return false;
    if (now.state == kNeutral) return true;
    if (!now.touched) return false;
    const uint8_t wanted = move.motion == kDash ? kIntoDash : move.motion == kJump || move.motion == kJumpUp ? kIntoJump
                         : move.button == Button::kThrow || move.button == Button::kOverhead ? 0
                         : IsNormal(move.motion) ? kIntoNormal
                         : move.motion == kSuper || move.motion == kDemon || move.motion == kTwoSpins ? kIntoSuper : kIntoSpecial;
    return now.cancels & (wanted == kIntoSpecial ? kIntoSpecial | kIntoSuper : wanted);
}

// A new attack: the fighter wasn't attacking, or the mark that the last one touched is gone again.
bool Player::CameOut(const Seen& now) const
{
    const Move& move = combo_[at_].move;
    if (move.motion == kJump || move.motion == kJumpUp) return now.height > 0;
    if (move.motion == kDash) return part_frame_ >= 3 * kEach + 2;
    if (now.state != kAttacking) return move.button == Button::kThrow && now.state == 2;
    return before_.state != kAttacking || now.move != before_.move || (before_.touched && !now.touched);
}

// Held for long enough. The first move waits for a charge that's needed later, when the moves in between don't let go of it.
bool Player::Charged() const
{
    for (size_t i = at_; i < combo_.size(); ++i) {
        const Motion motion = combo_[i].move.motion;
        if (IsCharge(motion)) {
            bool kept = true;
            for (size_t k = at_; k < i; ++k)
                kept = kept && !combo_[k].move.in_air && (combo_[k].move.motion == kLow || (motion == kChargeForward && combo_[k].move.motion == kStand));
            return (i > at_ && (at_ > 0 || !kept)) || (motion == kChargeUp ? down_ : back_) >= kCharge;
        }
    }
    return true;
}

// What's held while waiting: a charge for the next move that needs one.
uint16_t Player::Hold(const Seen&) const
{
    for (size_t i = at_; i < combo_.size(); ++i) {
        if (!IsCharge(combo_[i].move.motion)) continue;
        const uint16_t back = forward_right_ ? kLeft : kRight;
        return combo_[i].move.motion == kChargeUp ? kDown : uint16_t(kDown | back);
    }
    return 0;
}

uint16_t Player::Give(uint16_t switches)
{
    const uint16_t back = forward_right_ ? kLeft : kRight;
    back_ = switches & back ? back_ + 1 : 0;
    down_ = switches & kDown ? down_ + 1 : 0;
    return switches;
}

uint16_t Player::Press(const Seen& now)
{
    const Move& move = combo_[at_].move;
    const auto direction = [this](char pad) -> uint16_t {
        if (pad < '1' || pad > '9') return 0;
        const int place = pad - '1', across = place % 3 - 1, up = place / 3 - 1;
        const uint16_t forward = forward_right_ ? kRight : kLeft, back = forward_right_ ? kLeft : kRight;
        return uint16_t((across > 0 ? forward : across < 0 ? back : 0) | (up > 0 ? kUp : up < 0 ? kDown : 0));
    };
    if (move.motion == kDemon) {
        constexpr uint16_t kSteps[] = {0x10, 0, 0x10, 0, 0, 0x100, 0x40, 0};
        const size_t place = size_t(part_frame_ / kEach);
        const uint16_t forward = place == 4 ? direction('6') : 0;
        return place < std::size(kSteps) ? uint16_t(kSteps[place] | forward) : uint16_t(0);
    }
    std::string_view pads = DirectionsOf(move.motion);
    const bool jumps = move.motion == kJump || move.motion == kJumpUp;
    if (jumps && now.state != kNeutral) pads = move.motion == kJump ? "29" : "28";  // out of a move only a high jump works
    if (part_ == Part::kMotion) {
        const size_t place = size_t(part_frame_ / kEach);
        if (place + 1 < pads.size()) return direction(pads[place]);
        part_ = Part::kTap;
        part_frame_ = 0;
    }
    uint16_t held = direction(pads.back());
    // A standing or low normal keeps the charge for a later move.
    if (IsNormal(move.motion) && !move.in_air && (move.motion == kStand || move.motion == kLow))
        if (const uint16_t charge = Hold(now)) held = move.motion == kLow ? charge : uint16_t(charge & ~kDown);
    const bool down = part_frame_ % (2 * kEach) < kEach;
    return uint16_t(held | (down ? Switches(move.button) : 0));
}

void Player::Next(const Seen& now)
{
    frames_[at_] = frame_;
    const Motion motion = combo_[at_].move.motion;
    touched_[at_] = motion == kDash || motion == kJump || motion == kJumpUp;  // nothing to touch with
    ++at_;
    part_ = at_ < combo_.size() ? Part::kWait : Part::kLast;
    part_frame_ = step_frame_ = ready_frames_ = 0;
    jumped_ = now.height > 0;
}

// Did it hold together so far?
void Player::Judge(const Seen& now)
{
    if (at_ > 0 && now.touched && now.state == kAttacking) touched_[at_ - 1] = true;
    if (now.blocks && !any_hit_) return End(Result::kBlocked, at_ ? at_ - 1 : 0);
    if (now.hurt) any_hit_ = true;
    // Each hit stops the one who is hit for a moment. A fireball doesn't mark its owner as touching, so this is how it counts.
    if (at_ > 0 && now.hurt && now.other_stop && !before_.other_stop) touched_[at_ - 1] = true;
    // Once hit, the other fighter must not get to move again until the last one has landed.
    if (any_hit_ && now.other_free && (part_ != Part::kLast || !touched_[combo_.size() - 1])) {
        size_t wrong = 0;
        while (wrong + 1 < combo_.size() && wrong < at_ && touched_[wrong]) ++wrong;
        End(Result::kDropped, wrong);
    }
}

uint16_t Player::Frame(const uint8_t* base, uint32_t fighter)
{
    if (!playing_) return 0;
    const Seen now = Look(base, fighter);
    if (frame_ == 0) before_ = now;
    if (part_ == Part::kWait) forward_right_ = base[fighter + kFacesRight] != 0;  // a motion isn't turned around halfway
    ++frame_;
    if (now.state == kHit || now.state == kCaught) {
        End(Result::kStopped, at_);
        return 0;
    }
    if ((part_ == Part::kTap || part_ == Part::kMotion) && CameOut(now)) Next(now);
    Judge(now);
    if (!playing_) return 0;

    uint16_t out = 0;
    if (part_ == Part::kLast) {
        free_frames_ = now.state == kNeutral && now.height <= 0 ? free_frames_ + 1 : 0;
        // A fireball is still on its way when the fighter is free again.
        if (free_frames_ > 40 || ++step_frame_ > 4 * kGiveUp) {
            size_t missed = 0;
            while (missed < combo_.size() && touched_[missed]) ++missed;
            if (!any_hit_) End(Result::kDropped, 0);
            else if (missed < combo_.size()) End(Result::kDropped, missed);
            else End(Result::kLinks, 0);
        } else if (!now.hurt && any_hit_ && touched_[combo_.size() - 1] && now.other_free) {
            End(Result::kLinks, 0);
        }
        before_ = now;
        return Give(0);
    }

    const Step& step = combo_[at_];
    if (++step_frame_ > kGiveUp + step.wait + kCharge) {
        End(Result::kNotOut, at_);
        return 0;
    }
    if (part_ == Part::kWait) {
        const bool must_jump = step.move.in_air && now.height <= 0 && now.state == kNeutral;
        if (must_jump) out = uint16_t(kUp | (forward_right_ ? kRight : kLeft));
        else if (Ready(now) && Charged() && ++ready_frames_ > step.wait) {
            part_ = Part::kMotion;
            part_frame_ = 0;
        } else out = Hold(now);
    }
    if (part_ == Part::kMotion || part_ == Part::kTap) {
        out = Press(now);
        ++part_frame_;
        const int longest = step.move.motion == kDemon ? 40 : kEach * 2 * (step.move.motion == kMash ? 10 : kTaps);
        if (part_frame_ > longest) part_ = Part::kWait, part_frame_ = 0;  // not taken: wait for the next chance
    }
    before_ = now;
    return Give(out);
}

}  // namespace sf3tsoereborn::combos
