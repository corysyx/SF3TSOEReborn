// The colours of the life bars, the super bar and their frames. They're all in one picture of the player's own game,
// hirez/hud/main.dds in assets/zip/hirez.wad.zip (docs/colours.md). Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "colours/colour_set.h"
#include "colours/fighter_picture.h"

namespace sf3tsoereborn::colours {

inline constexpr std::string_view kLifeBarFile = "hirez/hud/main.dds";
inline constexpr int kBarShades = 8;  // for each part, from light to dark: colours 1 to 8 are the first part's, and so on
inline constexpr std::array<const char*, 7> kBarParts{"FULL HEALTH", "HEALTH", "LOW HEALTH", "ALMOST OUT", "SUPER BAR", "STUN BAR", "FRAMES"};

struct LifeBars {
    std::array<Colour, kColours> colours{};
    Picture picture;  // the frame and the bars, smaller
};
// Nothing when the file isn't as expected.
std::optional<LifeBars> ReadLifeBars(std::span<const uint8_t> file);
// The same file with changed colours: every dot moves as far as the shade next to it was moved.
std::optional<std::vector<uint8_t>> PaintLifeBars(std::span<const uint8_t> file, const std::map<int, Colour>& changed);

}  // namespace sf3tsoereborn::colours
