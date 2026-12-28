// The ready-made colours of the colour menu: a chart with a column for each hue and a row for each tone, and under it rows without one.
#pragma once

#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

inline constexpr int kTintColumns = 24, kToneRows = 9;
inline constexpr int kGreyRow = kToneRows, kEarthRow = kGreyRow + 1, kHintRow = kEarthRow + 1;  // whites to blacks; creams to browns; whites and blacks with a hint of colour
inline constexpr int kTintRows = kHintRow + 1, kTints = kTintColumns * kTintRows;
constexpr int TintAt(int row, int column) { return row * kTintColumns + column; }
inline constexpr int kBrightRow = 3, kDeepRow = 4, kDarkRow = 5;  // of the tones

std::string TintName(int tint);
// What the chart shows for it.
Colour TintSample(int tint);
// The shade in that colour, as light or dark as it was. What glows, such as a fireball, stays white in the middle.
Colour Tinted(Colour shade, int tint, bool glows = false);

// A whole part in that colour. A dark part, such as a black belt, is made light enough to show it.
std::vector<Colour> TintedPart(std::span<const Colour> shades, int tint, bool glows);
// Two of them: one in the light, the other in the shadows.
std::vector<Colour> TwoTone(std::span<const Colour> shades, int light, int shadow, bool glows);
// The other way round: which light and shadow make these of those shades.
std::optional<std::pair<int, int>> FindTones(std::span<const Colour> shades, std::span<const Colour> now, bool glows);

// The two sliders under the chart, each from -kMostAdjust to kMostAdjust; 0 changes nothing. Black stays black and light stays lighter than dark.
struct Adjust { int brightness = 0, saturation = 0; bool operator==(const Adjust&) const = default; };
inline constexpr int kMostAdjust = 10;
Colour Adjusted(Colour colour, Adjust by);
// A whole part: tints (or -1, -1 for the shades as they are), then the sliders. And the other way round.
struct Dye { int light = -1, shadow = -1; Adjust adjust; bool operator==(const Dye&) const = default; };
std::vector<Colour> Dyed(std::span<const Colour> shades, const Dye& dye, bool glows);
std::optional<Dye> FindDye(std::span<const Colour> shades, std::span<const Colour> now, bool glows);

}  // namespace sf3tsoereborn::colours
