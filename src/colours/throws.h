// How fighters throw their projectiles, for trying one out in the menu. The pictures and their order are from the game's own moves.
#pragma once

#include <optional>
#include <vector>

#include "colours/projectiles.h"

namespace sf3tsoereborn::colours {

struct Pose { int picture, frames; };
struct Throw {
    std::vector<Pose> poses;
    int leaves;  // the pose in which the projectile appears
};

// `air`: from a jump. Ryu's and Ken's is the new move, drawn with an open hand (WithOpenHand).
inline Throw ThrowOf(int fighter, bool air = false)
{
    if (air && fighter != 14) return {{{577, 7}, {578, 5}, {581, 1}, {582, 6}, {583, 4}, {73, 12}, {74, 12}}, 2};
    if (air) return {{{577, 6}, {578, 1}, {768, 1}, {769, 4}, {770, 2}, {771, 1}, {772, 6}, {770, 4}, {73, 12}, {74, 12}}, 5};
    switch (fighter) {
    case 9: return {{{624, 6}, {625, 6}, {626, 6}, {627, 8}, {628, 6}, {629, 6}, {695, 6}}, 2};
    case 13: return {{{560, 2}, {561, 3}, {562, 3}, {563, 3}, {564, 5}, {565, 2}, {566, 10}, {567, 10}, {570, 5}, {572, 8}, {577, 5}}, 5};
    case 15: return {{{1488, 2}, {1489, 2}, {1490, 2}, {1491, 3}, {1492, 2}, {1493, 1}, {1494, 1}, {1495, 1}, {1496, 2}, {1497, 3}, {1499, 3},
                      {1500, 3}, {1501, 4}, {1502, 4}, {1503, 4}, {1504, 4}, {1505, 5}, {1506, 3}, {1507, 3}, {1508, 3}, {1509, 3}}, 12};
    case 19: return {{{848, 4}, {849, 7}, {850, 2}, {851, 2}, {852, 2}, {853, 2}, {861, 2}, {862, 3}, {863, 8}, {864, 6}, {865, 5}, {857, 4}, {859, 4}}, 7};
    default: return {{{672, 3}, {684, 3}, {673, 4}, {674, 8}, {675, 2}, {676, 4}, {677, 14}, {680, 8}, {681, 8}, {682, 6}, {683, 5}, {47, 4}}, 4};
    }
}

// Who gets it, and how he stands and is hit.
constexpr int TargetOf(int fighter) { return fighter == 2 ? 11 : 2; }
inline constexpr int kHurtPose = 200;
inline constexpr Pose kBurst[] = {{1245, 5}, {1246, 5}, {1248, 6}, {1250, 6}};  // in Effect/ef06.bin

}  // namespace sf3tsoereborn::colours
