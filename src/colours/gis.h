// Ready-made suits for Ryu, Ken, Sean and Akuma, who have the same drawings under their clothes. Tints by their number in the chart.
#pragma once

#include <vector>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

struct Gi {
    const char* name;
    int top, top_shadow, trousers, trousers_shadow;
};
inline constexpr Gi kGis[] = {
    {"RED", 12, 24, 12, 24},           {"BLACK", 57, 58, 57, 58},         {"BLUE", 20, 21, 20, 21},          {"GREEN", 29, 41, 29, 41},
    {"PURPLE", 22, 33, 22, 33},        {"WHITE", 48, 54, 48, 54},         {"GOLD", 14, 25, 14, 25},          {"PINK", 11, 23, 11, 23},
    {"BLACK AND RED", 57, 58, 12, 24}, {"WHITE AND BLUE", 48, 54, 20, 21}, {"RED AND BLACK", 12, 24, 57, 58}, {"BLACK AND GOLD", 57, 58, 14, 25},
    {"GOLD, RED SHADOW", 14, 24, 14, 24}, {"CYAN, PURPLE SHADOW", 19, 34, 19, 34}, {"LIME, TEAL SHADOW", 16, 30, 16, 30}, {"PINK, BLUE SHADOW", 11, 32, 11, 32},
};
constexpr bool WearsGi(int fighter) { return fighter == 2 || fighter == 11 || fighter == 12 || fighter == 14; }
inline constexpr int kTopFirst = 2, kTopLast = 15, kTrousersFirst = 18, kTrousersLast = 31;  // 16 and 17 are eyes and teeth

// All 64 colours with this suit; everything else stays, the skin too.
std::array<Colour, kColours> InGi(const std::array<Colour, kColours>& original, const std::array<Colour, kColours>& now, const Gi& gi);

}  // namespace sf3tsoereborn::colours
