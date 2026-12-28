// The ready-made colours of the colour menu: a chart of 12 by 5.
#pragma once

#include <array>
#include <string>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

inline constexpr int kTintColumns = 12, kTintRows = 5, kTints = kTintColumns * kTintRows;

std::string TintName(int tint);
// What the chart shows for it.
Colour TintSample(int tint);
// The shade in that colour, as light or dark as it was.
Colour Tinted(Colour shade, int tint);

}  // namespace sf3tsoereborn::colours
