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
    int left = 0, top = 0;                    // from the point where the game has the fighter or the thing
};

std::optional<Picture> ReadPicture(std::span<const uint8_t> file, size_t number);
// Ryu's file with a colour of its own for his belt. In the game's pictures its black is the same one as in his hair and his
// outlines; here it's kBelt, which his pictures don't use. Nothing when the file isn't as expected.
inline constexpr int kBelt = 42, kBlack = 1;
std::optional<std::vector<uint8_t>> WithOwnBelt(std::span<const uint8_t> file);
// All of them as one, below each other.
Picture Stack(std::span<const Picture> pictures);

}  // namespace sf3tsoereborn::colours
