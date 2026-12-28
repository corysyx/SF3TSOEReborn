// Reads one picture of a fighter from the player's own assets/Player/plNN.bin. The format: docs/colours.md. Standard library only.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace sf3tsoereborn::colours {

struct Picture {
    struct Run { uint16_t x, y, width; uint8_t colour; };  // a row of dots in the same colour, 1 to 63
    int width = 0, height = 0;
    std::vector<Run> runs;
    std::array<uint32_t, 64> dots{};  // how many dots each colour has
};

std::optional<Picture> ReadPicture(std::span<const uint8_t> file, size_t number);
// All of them as one, below each other.
Picture Stack(std::span<const Picture> pictures);

}  // namespace sf3tsoereborn::colours
