// The player's own combos: what a move is, each fighter's list of moves, and the text the combos are saved as.
// A move is written the way players write them, for a fighter who looks right: 2MK, 236HP, 236PP (an EX move), 236236P. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::combos {

inline constexpr int kFighters = 20;  // by the game's number, as in colours/fighters.h
inline constexpr size_t kCombos = 4;  // for each fighter
inline constexpr size_t kMostSteps = 8;
inline constexpr int kMostWait = 60;  // frames

enum class Motion : uint8_t {
    kStand, kLow, kForward, kBack, kJumping,                  // normal moves
    kFireball, kKickback, kUppercut, kReverseUppercut, kHalfForward, kHalfBack, kChargeForward, kChargeUp, kSpin, kTwoSpins, kMash,
    kSuper, kDemon,                                           // twice a fireball; Akuma's own
    kDash, kJump, kJumpUp, kCount
};
enum class Button : uint8_t { kLP, kMP, kHP, kLK, kMK, kHK, kPP, kKK, kThrow, kOverhead, kNone, kCount };

struct Move {
    Motion motion = Motion::kStand;
    Button button = Button::kLP;
    bool in_air = false;
    bool operator==(const Move&) const = default;
};
struct Step {
    Move move;
    int wait = 0;  // frames longer than as soon as possible
    bool operator==(const Step&) const = default;
};
using Combo = std::vector<Step>;
using ComboSet = std::array<Combo, kCombos>;

// A row of the list a move is picked from. Left and right go through its buttons.
struct MoveRow {
    enum class Kind { kNormal, kSpecial, kSuper, kOther };
    Kind kind;
    std::string_view name;
    Motion motion;
    bool in_air;
    std::vector<Button> buttons;
};
const std::vector<MoveRow>& MovesOf(int fighter);

bool IsNormal(Motion motion);
bool IsCharge(Motion motion);
bool HasMove(int fighter, const Move& move);
std::string NameOf(int fighter, const Move& move);  // "LOW MEDIUM KICK", "EX HADOKEN"
std::string Code(const Move& move);                  // "2MK"
std::optional<Move> ReadMove(std::string_view code);

std::string ToText(const ComboSet& combos);
// Nothing when there's a mistake; `problem` says which line.
std::optional<ComboSet> FromText(std::string_view text, int fighter, std::string* problem = nullptr);

}  // namespace sf3tsoereborn::combos
