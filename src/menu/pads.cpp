#include "menu/pads.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace sf3tsoereborn::menu {
namespace {

// As Xbox 360 controllers send them. The triggers aren't buttons.
constexpr uint16_t kBits[kPadButtons] = {0x1000, 0x2000, 0x4000, 0x8000, 0x0100, 0x0200, 0, 0, 0x0020, 0x0010, 0x0040, 0x0080, 0x0001, 0x0002, 0x0004, 0x0008};
constexpr int kPressed = 30;        // of 255, as the console's own limit
constexpr int kAtRest = 12000;      // further out than this somebody is pushing it
constexpr int kLeastReach = 12000;  // less can't be a stick that went all the way

bool Pressed(int value, int percent) { return percent ? value * 100 >= percent * 255 : value > kPressed; }

int16_t Limited(float value) { return int16_t(std::clamp(std::lround(value), -32768L, 32767L)); }

void Apply(int16_t& x, int16_t& y, const StickSetup& setup)
{
    if (setup == StickSetup{}) return;
    const auto scaled = [](int from_middle, int more, int less) { return float(from_middle) * 32767.0f / float(std::max(from_middle > 0 ? more : less, 1)); };
    float to_x = scaled(x - setup.middle_x, setup.reach[0], setup.reach[1]), to_y = scaled(y - setup.middle_y, setup.reach[2], setup.reach[3]);
    if (setup.deadzone) {
        const float out = std::hypot(to_x, to_y), dead = 327.67f * float(setup.deadzone);
        const float keep = out <= dead ? 0.0f : (out - dead) / (32767.0f - dead) * 32767.0f / out;
        to_x *= keep, to_y *= keep;
    }
    x = Limited(to_x), y = Limited(to_y);
}

bool Resting(const PadState& pad)
{
    return std::max({std::abs(int(pad.left_x)), std::abs(int(pad.left_y)), std::abs(int(pad.right_x)), std::abs(int(pad.right_y))}) < kAtRest;
}

bool IsValid(const PadSetup& setup)
{
    uint32_t seen = 0;
    for (const uint8_t button : setup.from) {
        if (button >= kPadButtons) return false;
        seen |= 1u << button;
    }
    if (seen != (1u << kPadButtons) - 1) return false;  // each exactly once
    for (const StickSetup& stick : setup.sticks) {
        if (std::abs(int(stick.middle_x)) >= kAtRest || std::abs(int(stick.middle_y)) >= kAtRest) return false;
        if (stick.deadzone < 0 || stick.deadzone > kMostDeadzone) return false;
        for (const int reach : stick.reach)
            if (reach < kLeastReach || reach > 65535) return false;
    }
    return std::ranges::all_of(setup.trigger, [](int percent) { return percent >= 0 && percent <= kMostTrigger; });
}

}  // namespace

uint32_t Held(const PadState& pad, const PadSetup& setup)
{
    uint32_t held = 0;
    for (int i = 0; i < kPadButtons; ++i)
        if (pad.buttons & kBits[i]) held |= 1u << i;
    if (Pressed(pad.left_trigger, setup.trigger[0])) held |= 1u << kButtonLt;
    if (Pressed(pad.right_trigger, setup.trigger[1])) held |= 1u << kButtonRt;
    return held;
}

void Rebind(PadSetup& setup, int wanted, int button)
{
    if (wanted < 0 || wanted >= kPadButtons || button < 0 || button >= kPadButtons) return;
    std::swap(setup.from[size_t(wanted)], *std::ranges::find(setup.from, uint8_t(button)));
}

PadState Applied(const PadState& pad, const PadSetup& setup)
{
    if (setup == PadSetup{}) return pad;
    const uint32_t held = Held(pad, setup);
    PadState out = pad;
    uint16_t known = 0;
    for (const uint16_t bit : kBits) known |= bit;
    out.buttons &= uint16_t(~known);
    for (int i = 0; i < kPadButtons; ++i)
        if (held >> setup.from[size_t(i)] & 1) out.buttons |= kBits[i];
    const auto trigger = [&](int which) -> uint8_t {
        const int button = setup.from[size_t(which)];
        const uint8_t own = button == kButtonLt ? pad.left_trigger : pad.right_trigger;
        if ((button == kButtonLt || button == kButtonRt) && !setup.trigger[size_t(button - kButtonLt)]) return own;
        return held >> button & 1 ? 255 : 0;
    };
    out.left_trigger = trigger(kButtonLt), out.right_trigger = trigger(kButtonRt);
    Apply(out.left_x, out.left_y, setup.sticks[0]);
    Apply(out.right_x, out.right_y, setup.sticks[1]);
    return out;
}

bool FirstPress::Swap(uint16_t player1, uint16_t player2)
{
    if (done_) return false;
    constexpr uint16_t kStartOrA = 0x0010 | 0x1000;
    if (!player1 && !(player2 & kStartOrA)) return false;
    done_ = true;
    return !player1;
}

PadState Together(const PadState& a, const PadState& b)
{
    const auto further = [](int16_t x, int16_t y) { return std::abs(int(x)) >= std::abs(int(y)) ? x : y; };
    return {uint16_t(a.buttons | b.buttons), std::max(a.left_trigger, b.left_trigger), std::max(a.right_trigger, b.right_trigger),
            further(a.left_x, b.left_x), further(a.left_y, b.left_y), further(a.right_x, b.right_x), further(a.right_y, b.right_y)};
}

// All the numbers in a row: 16 buttons, 7 for each stick, 2 triggers, vibration.
std::string ToText(const PadSetup& setup)
{
    if (setup == PadSetup{}) return {};
    std::vector<int> all(setup.from.begin(), setup.from.end());
    for (const StickSetup& stick : setup.sticks) {
        all.insert(all.end(), {stick.middle_x, stick.middle_y});
        all.insert(all.end(), stick.reach.begin(), stick.reach.end());
        all.push_back(stick.deadzone);
    }
    all.insert(all.end(), {setup.trigger[0], setup.trigger[1], int(setup.vibration)});
    std::string text;
    for (const int value : all) text += (text.empty() ? "" : " ") + std::to_string(value);
    return text;
}

std::optional<PadSetup> PadSetupFrom(std::string_view text)
{
    if (text.empty()) return PadSetup{};
    std::vector<int> all;
    for (const char *at = text.data(), *const end = at + text.size(); at != end;) {
        const auto read = std::from_chars(at, end, all.emplace_back());
        if (read.ec != std::errc{}) return {};
        at = read.ptr;
        if (at != end && (*at != ' ' || ++at == end)) return {};
    }
    if (all.size() != kPadButtons + 2 * 7 + 3) return {};
    if (std::ranges::any_of(all, [](int value) { return value < -32768 || value > 65535; })) return {};
    PadSetup setup;
    auto next = all.begin();
    for (uint8_t& button : setup.from) {
        if (*next < 0 || *next >= kPadButtons) return {};
        button = uint8_t(*next++);
    }
    for (StickSetup& stick : setup.sticks) {
        if (std::abs(next[0]) >= kAtRest || std::abs(next[1]) >= kAtRest) return {};
        stick.middle_x = int16_t(*next++), stick.middle_y = int16_t(*next++);
        for (int& reach : stick.reach) reach = *next++;
        stick.deadzone = *next++;
    }
    for (int& percent : setup.trigger) percent = *next++;
    setup.vibration = *next != 0;
    if (!IsValid(setup)) return {};
    return setup;
}

bool Recentre(PadSetup& setup, const PadState& pad)
{
    if (!Resting(pad)) return false;
    setup.sticks[0].middle_x = pad.left_x, setup.sticks[0].middle_y = pad.left_y;
    setup.sticks[1].middle_x = pad.right_x, setup.sticks[1].middle_y = pad.right_y;
    return true;
}

Calibration::Calibration(const PadState& at_rest)
{
    PadSetup setup;
    ready_ = Recentre(setup, at_rest);
    sticks_ = setup.sticks;
    for (StickSetup& stick : sticks_) stick.reach.fill(0);
}

void Calibration::See(const PadState& pad)
{
    const int16_t at[2][2] = {{pad.left_x, pad.left_y}, {pad.right_x, pad.right_y}};
    for (size_t i = 0; i < 2; ++i) {
        StickSetup& stick = sticks_[i];
        const int x = at[i][0] - stick.middle_x, y = at[i][1] - stick.middle_y, ways[] = {x, -x, y, -y};
        for (size_t way = 0; way < 4; ++way) stick.reach[way] = std::max(stick.reach[way], ways[way]);
    }
}

bool Calibration::Seen(int stick) const
{
    return ready_ && std::ranges::all_of(sticks_[size_t(stick)].reach, [](int reach) { return reach >= kLeastReach; });
}

bool Calibration::Finish(PadSetup& setup) const
{
    bool any = false;
    for (int i = 0; i < 2; ++i) {
        if (!Seen(i)) continue;
        StickSetup stick = sticks_[size_t(i)];
        stick.deadzone = setup.sticks[size_t(i)].deadzone;
        setup.sticks[size_t(i)] = stick;
        any = true;
    }
    return any;
}

}  // namespace sf3tsoereborn::menu
