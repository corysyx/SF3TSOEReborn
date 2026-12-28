// The effects that go with a fighter, for the colour menu: rows 16 to 21 of the fighter's colour file (docs/colours.md), and a
// picture that shows each. Rows are left out when no picture for them has been found yet.
#pragma once

#include <vector>

#include "colours/fighters.h"

namespace sf3tsoereborn::colours {

struct Effect {
    int fighter, row;
    const char* name;
    bool projectile;  // the picture is in assets/Effect/ef07_A.bin; otherwise in the fighter's own file
    int picture;
};
inline constexpr Effect kEffects[] = {
    {2, 20, "HADOKEN", true, 6}, {2, 21, "FIRE HADOKEN", true, 30}, {2, 19, "SUPER FIREBALL", true, 9},
    {5, 19, "ELECTRICITY", false, 931},
    {6, 19, "POISON 1", false, 893}, {6, 20, "POISON 2", false, 893}, {6, 21, "POISON 3", false, 893},
    {7, 21, "FLASHES", false, 780}, {7, 17, "SMOKE", false, 1777}, {7, 20, "DAY OFF", false, 1628},
    {8, 20, "HEALING", false, 612}, {8, 19, "MUSIC", false, 873},
    {9, 19, "ORB 1", false, 1300}, {9, 21, "ORB 2", false, 1320},
    {11, 20, "HADOKEN", true, 6}, {11, 21, "FIRE", false, 996}, {11, 19, "SUPER FIREBALL", true, 9},
    {12, 20, "SUPER FIREBALL", true, 58},
    {13, 21, "FIRE", false, 1302}, {13, 20, "SUIT", false, 1218}, {13, 19, "WITHOUT THE SUIT", false, 1251},
    {14, 21, "FIREBALLS", true, 30}, {14, 19, "SUPER FIREBALL", true, 9}, {14, 20, "DEMON LIGHT", false, 1106},
    {15, 20, "KIKOKEN", true, 79}, {15, 19, "SUPER KIKOKEN", false, 1554},
    {17, 19, "EXPLOSION", false, 1356},
    {19, 19, "PROJECTILES", true, 8},
};

// What a fighter has, in the order of the menu. Everybody turns orange or blue all over at times: rows 16 and 18.
inline std::vector<Effect> EffectsOf(int fighter)
{
    std::vector<Effect> all;
    for (const Effect& effect : kEffects)
        if (effect.fighter == fighter) all.push_back(effect);
    const int pose = kRoster[size_t(fighter)].pose;
    all.push_back({fighter, 16, "ORANGE FLASH", false, pose});
    all.push_back({fighter, 18, "BLUE FLASH", false, pose});
    return all;
}

}  // namespace sf3tsoereborn::colours
