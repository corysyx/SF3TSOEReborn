// The ready-made colours of the colour menu: a chart of 12 by 5.
#pragma once

#include <array>
#include <span>
#include <string>
#include <vector>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

inline constexpr int kTintColumns = 12, kTintRows = 5, kTints = kTintColumns * kTintRows;

std::string TintName(int tint);
// What the chart shows for it.
Colour TintSample(int tint);
// The shade in that colour, as light or dark as it was. What glows, such as a fireball, stays white in the middle.
Colour Tinted(Colour shade, int tint, bool glows = false);

// A whole part in that colour. A dark part, such as a black belt, is made light enough to show it.
std::vector<Colour> TintedPart(std::span<const Colour> shades, int tint, bool glows);
// Two of them: one in the light, the other in the shadows.
std::vector<Colour> TwoTone(std::span<const Colour> shades, int light, int shadow, bool glows);

}  // namespace sf3tsoereborn::colours
