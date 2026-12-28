// What Skill Edit does in a fight, on the game's memory alone: who's doing which move, who has just been hit by it, and in what colours
// each of them is painted. It only changes how things look; positions, hits and damage are never written. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "skills/skill_set.h"

namespace sf3tsoereborn::skills {

inline constexpr uint32_t kFirst = 0x82F073C0, kSize = 0x474;  // the two fighters

using Row = std::array<colours::Colour, colours::kColours>;

// What to paint after a frame of a fighter; nothing means leave it. `own`: back to the fighter's own colours.
struct Paint {
    std::optional<Row> fighter, trail;
    bool own = false;
};

class Fight {
public:
    // After each frame of a fighter. `sets`: each side's, by the fighter that side has.
    Paint After(uint8_t* base, uint32_t fighter, const std::array<SkillSet, 2>& sets);

private:
    struct Side {
        int state = 0, move = 0, stop = 0;
        bool touched = false;
        Element doing = Element::kNone;               // now
        Element thrown = Element::kNone;              // a projectile can hit after the move is over
        int thrown_for = 0, move_frames = 0, flame = 0;
        Element suffers = Element::kNone;
        int suffers_for = 0, since_hit = 0;
    };
    std::array<Side, 2> sides_;
};

}  // namespace sf3tsoereborn::skills
