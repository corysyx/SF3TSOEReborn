// How a player set up a controller: which button is which, the sticks, the triggers and the vibration. Esc, Controls. This is what's
// done to a controller's state before the game sees it. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace sf3tsoereborn::menu {

inline constexpr int kPlayers = 2;

struct PadState {
    uint16_t buttons = 0;
    uint8_t left_trigger = 0, right_trigger = 0;
    int16_t left_x = 0, left_y = 0, right_x = 0, right_y = 0;
    bool operator==(const PadState&) const = default;
};

// All that can be moved to another button, in this order everywhere.
enum PadButton { kButtonA, kButtonB, kButtonX, kButtonY, kButtonLb, kButtonRb, kButtonLt, kButtonRt, kButtonBack, kButtonStart, kButtonLs, kButtonRs,
                 kButtonUp, kButtonDown, kButtonLeft, kButtonRight, kPadButtons };

// One stick. The middle is where it rests, the reach how far it gets from there each way: right, left, up, down.
struct StickSetup {
    int16_t middle_x = 0, middle_y = 0;
    std::array<int, 4> reach{32767, 32767, 32767, 32767};
    int deadzone = 0;  // percent of the way that does nothing; 0 leaves the stick as it is
    bool operator==(const StickSetup&) const = default;
};

struct PadSetup {
    std::array<uint8_t, kPadButtons> from{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};  // for each of the game's buttons, the player's
    std::array<StickSetup, 2> sticks;
    std::array<int, 2> trigger{};  // percent of the way at which it counts as pressed; 0 leaves it as it is
    bool vibration = true;
    bool operator==(const PadSetup&) const = default;
};
inline constexpr int kMostDeadzone = 60, kMostTrigger = 95;

// What's held, as a set bit for each PadButton. A trigger counts from its own setting on.
uint32_t Held(const PadState& pad, const PadSetup& setup = {});
// The player's `button` for the game's `wanted`; what was there goes where `button` was, so nothing is lost.
void Rebind(PadSetup& setup, int wanted, int button);
// With the setup in place: what the game sees.
PadState Applied(const PadState& pad, const PadSetup& setup);
// The title screen only listens to Player 1, and which controller that is goes by the order in which they came: one that shows up twice, or one
// that's put down, can be Player 1 without a hand on it. So until Player 1 has pressed something, whoever presses Start or A becomes Player 1.
class FirstPress {
public:
    // What's held by both players. True once, when they have to change places.
    bool Swap(uint16_t player1, uint16_t player2);
    bool Done() const { return done_; }

private:
    bool done_ = false;
};
// Two that one player uses at the same time.
PadState Together(const PadState& a, const PadState& b);

// Empty for one that's as it comes. Nothing for text that isn't right.
std::string ToText(const PadSetup& setup);
std::optional<PadSetup> PadSetupFrom(std::string_view text);

// The sticks at rest: false, and nothing changed, when one is being pushed.
bool Recentre(PadSetup& setup, const PadState& pad);

// Full calibration: at rest first, then both sticks all the way round.
class Calibration {
public:
    explicit Calibration(const PadState& at_rest);
    bool Ready() const { return ready_; }  // false: a stick was being pushed as it started
    void See(const PadState& pad);
    // Whether a stick was moved far enough each way to use what was seen
    bool Seen(int stick) const;
    // Changes the sticks that were seen, and only those.
    bool Finish(PadSetup& setup) const;

private:
    bool ready_ = false;
    std::array<StickSetup, 2> sticks_;
};

}  // namespace sf3tsoereborn::menu
