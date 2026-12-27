// The host's dip switch menu in the online lobby: what the buttons do. It works like the game's own Dip Switches screen.
// Standard library only; drawing is in switch_menu_draw.cpp, and lobby_rules.cpp ties it to the game.
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "rules/match_rules.h"

namespace sf3tsoereborn::lobby {

// A controller as the game gets it.
struct Pad {
    uint16_t buttons = 0;
    uint8_t left_trigger = 0, right_trigger = 0;
    int16_t stick_x = 0, stick_y = 0;
};

// Turns the state of a controller into presses. A held direction repeats.
class Presses {
public:
    using Time = std::chrono::steady_clock::time_point;
    enum Button : uint32_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kBack = 16, kReset = 32, kPageLeft = 64, kPageRight = 128 };
    uint32_t Read(const Pad& pad, Time now);
    // Nothing on the controller is held. The game mustn't see a button that was pressed for the menu.
    static bool Free(const Pad& pad);

private:
    uint32_t held_ = 0;
    Time repeat_{};
};

class SwitchMenu {
public:
    static constexpr size_t kRows = 10;
    explicit SwitchMenu(const rules::RuleBytes& start) : start_(start), rules_(start) {}

    enum class Result { kNothing, kMoved, kChanged, kDone };
    Result Press(uint32_t buttons);

    const rules::RuleBytes& Rules() const { return rules_; }
    bool Changed() const { return rules_ != start_; }
    size_t Page() const { return at_ / kRows; }
    size_t Row() const { return at_ % kRows; }
    size_t Selected() const { return at_; }  // a place in rules::Switches()
    static size_t Pages();
    static size_t RowsOn(size_t page);

private:
    rules::RuleBytes start_, rules_;
    size_t at_ = 0;
};

// The game's words, in the player's language, as UTF-8.
struct Words {
    std::vector<std::string> names, descriptions;  // one for each of rules::Switches()
    std::string on = "ON", off = "OFF";
    std::array<int, 48> first_number{};  // -1: says on or off; else the number shown for value 0
    std::string Value(size_t index, uint8_t value) const
    {
        return first_number[index] < 0 ? (value ? on : off) : std::to_string(first_number[index] + value);
    }
};

}  // namespace sf3tsoereborn::lobby
