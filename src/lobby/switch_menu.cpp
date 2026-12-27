#include "lobby/switch_menu.h"

#include <algorithm>
#include <cstdlib>

namespace sf3tsoereborn::lobby {
namespace {

constexpr uint8_t kTriggerPressed = 100;
constexpr int kStickPressed = 16000, kStickFree = 9000;
constexpr uint32_t kDirections = Presses::kUp | Presses::kDown | Presses::kLeft | Presses::kRight;

}  // namespace

uint32_t Presses::Read(const Pad& pad, Time now)
{
    uint32_t held = pad.buttons & kDirections;  // the same four bits as the game's
    if (pad.stick_y > kStickPressed) held |= kUp;
    if (pad.stick_y < -kStickPressed) held |= kDown;
    if (pad.stick_x < -kStickPressed) held |= kLeft;
    if (pad.stick_x > kStickPressed) held |= kRight;
    if (pad.buttons & 0x2000) held |= kBack;
    if (pad.buttons & 0x8000) held |= kReset;
    if (pad.left_trigger >= kTriggerPressed) held |= kPageLeft;
    if (pad.right_trigger >= kTriggerPressed) held |= kPageRight;

    uint32_t pressed = held & ~held_;
    if (pressed & kDirections) {
        repeat_ = now + std::chrono::milliseconds(400);
    } else if ((held & kDirections) && now >= repeat_) {
        pressed |= held & kDirections;
        repeat_ = now + std::chrono::milliseconds(90);
    }
    held_ = held;
    return pressed;
}

bool Presses::Free(const Pad& pad)
{
    return !pad.buttons && pad.left_trigger < 30 && pad.right_trigger < 30 && std::abs(int(pad.stick_x)) < kStickFree &&
           std::abs(int(pad.stick_y)) < kStickFree;
}

size_t SwitchMenu::Pages()
{
    return (rules::Switches().size() + kRows - 1) / kRows;
}

size_t SwitchMenu::RowsOn(size_t page)
{
    return std::min(kRows, rules::Switches().size() - page * kRows);
}

SwitchMenu::Result SwitchMenu::Press(uint32_t buttons)
{
    if (buttons & Presses::kBack) return Result::kDone;
    if (buttons & Presses::kReset) {
        rules_ = rules::DefaultRules();
        return Result::kChanged;
    }
    if (buttons & (Presses::kPageLeft | Presses::kPageRight)) {
        const size_t page = (Page() + (buttons & Presses::kPageRight ? 1 : Pages() - 1)) % Pages();
        at_ = page * kRows + std::min(Row(), RowsOn(page) - 1);
        return Result::kMoved;
    }
    if (buttons & (Presses::kUp | Presses::kDown)) {
        const size_t rows = RowsOn(Page());
        at_ = Page() * kRows + (Row() + (buttons & Presses::kDown ? 1 : rows - 1)) % rows;
        return Result::kMoved;
    }
    if (buttons & (Presses::kLeft | Presses::kRight)) {
        const rules::Switch& s = rules::Switches()[at_];
        const int count = s.max + 1;
        rules_[s.byte] = uint8_t((rules_[s.byte] + (buttons & Presses::kRight ? 1 : s.max)) % count);
        return Result::kChanged;
    }
    return Result::kNothing;
}

}  // namespace sf3tsoereborn::lobby
