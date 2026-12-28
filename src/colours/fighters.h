// The fighters by the game's numbers, for the colour menu.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

struct Fighter {
    const char* name;
    int file;  // assets/Player/plNN.bin and assets/Colors/plNNpl.bin; there is no 15
    int pose;  // the picture in his file that the colour menu shows
};
inline constexpr std::array<Fighter, 20> kRoster{{
    {"GILL", 0, 1}, {"ALEX", 1, 1}, {"RYU", 2, 1}, {"YUN", 3, 1}, {"DUDLEY", 4, 1}, {"NECRO", 5, 1}, {"HUGO", 6, 1},
    {"IBUKI", 7, 1}, {"ELENA", 8, 1}, {"ORO", 9, 17}, {"YANG", 10, 1}, {"KEN", 11, 1}, {"SEAN", 12, 1}, {"URIEN", 13, 1},
    {"AKUMA", 14, 1}, {"CHUN-LI", 16, 1}, {"MAKOTO", 17, 1}, {"Q", 18, 1}, {"TWELVE", 19, 1}, {"REMY", 20, 1},
}};
// After the fighters, the colour menu has two more. They only show on the player's own screen.
inline constexpr int kHitSparks = int(kRoster.size()), kLifeBars = kHitSparks + 1, kEntries = kLifeBars + 1;
constexpr const char* EntryName(int entry)
{
    return entry == kHitSparks ? "HIT SPARKS" : entry == kLifeBars ? "LIFE BARS" : kRoster[size_t(entry)].name;
}
inline constexpr int kFirstFighter = 0;

// The outfits that a fighter is picked with, by the game's own number.
struct Outfit { const char* button; const char* what; };
inline constexpr std::array<Outfit, 7> kPicked{{
    {"X", "LIGHT PUNCH"}, {"Y", "MEDIUM PUNCH"}, {"RB", "HEAVY PUNCH"}, {"A", "LIGHT KICK"}, {"B", "MEDIUM KICK"},
    {"RT", "HEAVY KICK"}, {"X+B+RB", "ALL THREE"},
}};
inline constexpr int kGill = 0, kGillLooks = 2;  // he has one for the punches and one for the kicks, and the packs have none for him
constexpr int LooksOf(int fighter, int pack = 0) { return pack == kCustomPack || fighter != kGill ? kLooksEach : pack == 0 ? kGillLooks : 0; }
// The game's outfit that a look goes by, in one of its rows; the custom ones start from it.
constexpr int OutfitOf(int fighter, int look) { return look % kLooksEach % LooksOf(fighter); }
constexpr const char* PackName(int pack) { return pack == 0 ? "ORIGINAL" : pack == 1 ? "PACK 1" : pack == 2 ? "PACK 2" : "CUSTOM"; }
constexpr const char* ButtonOf(int fighter, int look)
{
    return fighter == kGill ? look % kLooksEach ? "KICKS" : "PUNCHES" : kPicked[size_t(look % kLooksEach)].what;
}
inline std::string LookName(int fighter, int look)
{
    if (IsCustom(look)) return std::string(PackName(kCustomPack)) + " " + std::to_string(look % kLooksEach + 1);
    return (look < kLooksEach ? "" : std::string(PackName(look / kLooksEach)) + "   ") + ButtonOf(fighter, look);
}

}  // namespace sf3tsoereborn::colours
