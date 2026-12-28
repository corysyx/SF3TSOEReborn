// The fighters by the game's numbers, for the colour menu.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace sf3tsoereborn::colours {

struct Fighter {
    const char* name;
    int file;  // assets/Player/plNN.bin and assets/Colors/plNNpl.bin; there is no 15
    int pose;  // the picture in his file that the colour menu shows
};
inline constexpr std::array<Fighter, 20> kRoster{{
    {"GILL", 0, 0}, {"ALEX", 1, 1}, {"RYU", 2, 1}, {"YUN", 3, 1}, {"DUDLEY", 4, 1}, {"NECRO", 5, 1}, {"HUGO", 6, 1},
    {"IBUKI", 7, 1}, {"ELENA", 8, 1}, {"ORO", 9, 17}, {"YANG", 10, 1}, {"KEN", 11, 1}, {"SEAN", 12, 1}, {"URIEN", 13, 1},
    {"AKUMA", 14, 1}, {"CHUN-LI", 16, 1}, {"MAKOTO", 17, 1}, {"Q", 18, 1}, {"TWELVE", 19, 1}, {"REMY", 20, 1},
}};
// After the fighters, the colour menu has two more. They only show on the player's own screen.
inline constexpr int kHitSparks = int(kRoster.size()), kLifeBars = kHitSparks + 1, kEntries = kLifeBars + 1;
constexpr const char* EntryName(int entry)
{
    return entry == kHitSparks ? "HIT SPARKS" : entry == kLifeBars ? "LIFE BARS" : kRoster[size_t(entry)].name;
}
inline constexpr int kFirstFighter = 1;  // Gill's colours are laid out differently

// The outfits that a fighter is picked with, by the game's own number.
struct Outfit { const char* button; const char* what; };
inline constexpr std::array<Outfit, 7> kPicked{{
    {"X", "LIGHT PUNCH"}, {"Y", "MEDIUM PUNCH"}, {"RB", "HEAVY PUNCH"}, {"A", "LIGHT KICK"}, {"B", "MEDIUM KICK"},
    {"RT", "HEAVY KICK"}, {"X+B+RB", "ALL THREE"},
}};

}  // namespace sf3tsoereborn::colours
