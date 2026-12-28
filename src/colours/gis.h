// Ready-made suits for Ryu, Ken, Sean and Akuma, who have the same drawings under their clothes. Tints by their number in the chart.
#pragma once

#include <vector>

#include "colours/colour_set.h"
#include "colours/tints.h"

namespace sf3tsoereborn::colours {

struct Gi {
    const char* name;
    int top, top_shadow, trousers, trousers_shadow;
};
namespace gi_tints {
constexpr int Bright(int hue) { return TintAt(kBrightRow, hue); }
constexpr int Deep(int hue) { return TintAt(kDeepRow, hue); }
constexpr int Dark(int hue) { return TintAt(kDarkRow, hue); }
inline constexpr int kWhite = TintAt(kGreyRow, 0), kSilver = TintAt(kGreyRow, 5), kCharcoal = TintAt(kGreyRow, 18), kBlack = TintAt(kGreyRow, 21);
inline constexpr Gi kAll[] = {
    {"RED", Bright(0), Deep(0), Bright(0), Deep(0)},
    {"BLACK", kCharcoal, kBlack, kCharcoal, kBlack},
    {"BLUE", Bright(16), Bright(18), Bright(16), Bright(18)},
    {"GREEN", Deep(10), Dark(10), Deep(10), Dark(10)},
    {"PURPLE", Bright(20), Deep(18), Bright(20), Deep(18)},
    {"WHITE", kWhite, kSilver, kWhite, kSilver},
    {"GOLD", Bright(4), Deep(2), Bright(4), Deep(2)},
    {"PINK", TintAt(1, 22), Bright(22), TintAt(1, 22), Bright(22)},
    {"BLACK AND RED", kCharcoal, kBlack, Bright(0), Deep(0)},
    {"WHITE AND BLUE", kWhite, kSilver, Bright(16), Bright(18)},
    {"RED AND BLACK", Bright(0), Deep(0), kCharcoal, kBlack},
    {"BLACK AND GOLD", kCharcoal, kBlack, Bright(4), Deep(2)},
    {"GOLD, RED SHADOW", Bright(4), Deep(0), Bright(4), Deep(0)},
    {"CYAN, PURPLE SHADOW", Bright(14), Deep(20), Bright(14), Deep(20)},
    {"LIME, TEAL SHADOW", Bright(8), Deep(12), Bright(8), Deep(12)},
    {"PINK, BLUE SHADOW", TintAt(1, 22), Deep(16), TintAt(1, 22), Deep(16)},
};
}  // namespace gi_tints
inline constexpr auto& kGis = gi_tints::kAll;
constexpr bool WearsGi(int fighter) { return fighter == 2 || fighter == 11 || fighter == 12 || fighter == 14; }
inline constexpr int kTopFirst = 2, kTopLast = 15, kTrousersFirst = 18, kTrousersLast = 31;  // 16 and 17 are eyes and teeth

// All 64 colours with this suit; everything else stays, the skin too.
std::array<Colour, kColours> InGi(const std::array<Colour, kColours>& original, const std::array<Colour, kColours>& now, const Gi& gi);

}  // namespace sf3tsoereborn::colours
