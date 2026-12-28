// The projectiles and effects that go with a fighter, for the colour menu: a set of colours, and pictures that show it.
// Which animation each projectile has was read from the game's own list of them (docs/colours.md); the other pictures were
// matched to their colours by eye.
#pragma once

#include <vector>

#include "colours/fighters.h"

namespace sf3tsoereborn::colours {

enum class PictureFile { kOwn, kProjectiles, kSparks };  // the fighter's own, Effect/ef07_A.bin, Effect/ef06.bin
struct Shown { PictureFile file; int picture; };

struct Effect {
    int fighter;
    int row;  // 16 to 25 of the fighter's colour file, or from 32 on in the table that all fighters share (colour_set.h)
    const char* name;
    std::vector<Shown> pictures;
    int also = -1;  // another row with the same colours, for the same picture at other times
};

// A row that a fighter's file has, but nothing uses: for the new moves, which have their colours elsewhere (NewThrown in projectiles.h).
inline constexpr int kNoRow = 26;

inline std::vector<Effect> AllEffects()
{
    using enum PictureFile;
    return {
        {2, 19, "HADOKEN", {{kProjectiles, 9}}},
        {2, 21, "FIRE HADOKEN", {{kProjectiles, 30}}},
        {2, kNoRow, "AIR HADOKEN", {{kProjectiles, 9}}},
        {2, 20, "SUPER HADOKEN", {{kProjectiles, 58}}},
        {2, 20, "ELECTRIC HADOKEN", {{kProjectiles, 64}, {kProjectiles, 65}}},
        {4, 19, "ROSE", {{kOwn, 751}}, 21},
        {4, 19, "COAT", {{kOwn, 690}}, 21},
        {5, 19, "ELECTRIC SUPER", {{kOwn, 914}, {kOwn, 926}}},
        {5, 19, "ELECTRICITY", {{kOwn, 867}}, 20},
        {6, 19, "POISON 1", {{kOwn, 893}}},
        {6, 20, "POISON 2", {{kOwn, 893}}},
        {6, 21, "POISON 3", {{kOwn, 893}}},
        {7, 21, "STREAKS", {{kOwn, 780}}},
        {7, 20, "DAY OFF", {{kOwn, 1628}}},
        {7, 20, "RACCOON", {{kOwn, 1700}}},
        {8, 20, "HEALING", {{kOwn, 612}}},
        {8, 19, "MUSIC", {{kOwn, 873}}},
        {9, 19, "SUN DISK", {{kOwn, 1236}}},
        {9, 19, "ORB", {{kOwn, 1294}}},
        {9, 21, "BIG ORB", {{kOwn, 1315}}},
        {9, 48, "FLYING JUNK 1", {{kOwn, 1422}, {kOwn, 1444}}},
        {9, 49, "FLYING JUNK 2", {{kOwn, 1476}}},
        {11, 19, "HADOKEN", {{kProjectiles, 9}}},
        {11, kNoRow, "AIR HADOKEN", {{kProjectiles, 9}}},
        {11, 21, "FIRE", {{kOwn, 996}}},
        {12, kNoRow, "HADOKEN", {{kProjectiles, 9}}},
        {12, 20, "SUPER FIREBALL", {{kProjectiles, 79}, {kProjectiles, 82}}},
        {12, 42, "BASKETBALL", {{kOwn, 733}}},
        {13, 52, "METAL SPHERE", {{kOwn, 1360}}},
        {13, 53, "THUNDER SUPER", {{kOwn, 1400}, {kOwn, 1420}}},
        {13, 21, "MIRROR SUPER", {{kOwn, 1104}, {kOwn, 1091}}},
        {13, 21, "FIRE", {{kOwn, 1331}, {kOwn, 1296}}},
        {13, 20, "SUIT", {{kOwn, 1218}}},
        {13, 19, "WITHOUT THE SUIT", {{kOwn, 1251}}},
        {14, 19, "HADOKEN", {{kProjectiles, 9}}},
        {14, 21, "FIRE HADOKEN", {{kProjectiles, 30}}},
        {14, 20, "AIR HADOKEN", {{kOwn, 850}, {kOwn, 851}}},
        {14, 20, "SUPER HADOKEN", {{kOwn, 870}, {kOwn, 888}}},
        {14, 19, "FLAMES", {{kOwn, 1115}, {kOwn, 1140}}},
        {14, 20, "DEMON LIGHT", {{kOwn, 1106}}},
        {15, 19, "KIKOKEN", {{kOwn, 1584}, {kOwn, 1594}}},
        {15, 19, "SUPER KIKOKEN", {{kOwn, 1554}}},
        {17, 19, "EXPLOSION", {{kOwn, 1330}}},
        {19, 19, "PROJECTILE", {{kOwn, 928}, {kOwn, 930}, {kOwn, 933}}},
        {19, 19, "KICK TRAIL", {{kOwn, 945}}},
        {19, 19, "BURST", {{kOwn, 1025}}},
    };
}

// What a fighter has, in the order of the menu. The flashes are the whole fighter in other colours for a moment.
inline std::vector<Effect> EffectsOf(int fighter)
{
    std::vector<Effect> all;
    for (Effect& effect : AllEffects())
        if (effect.fighter == fighter) all.push_back(std::move(effect));
    const int pose = kRoster[size_t(fighter)].pose;
    constexpr struct { int row; const char* name; } kFlashes[] = {
        {16, "ORANGE FLASH"}, {18, "BLUE FLASH"}, {22, "YELLOW FLASH"}, {23, "GOLD FLASH"}, {24, "WHITE FLASH"}, {25, "PALE FLASH"}};
    for (const auto& flash : kFlashes) all.push_back({fighter, flash.row, flash.name, {{PictureFile::kOwn, pose}}});
    return all;
}

}  // namespace sf3tsoereborn::colours
