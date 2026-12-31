#include "menu/red_moon.h"

#include <algorithm>
#include <array>

namespace sf3tsoereborn::menu {
namespace {

using Shade = std::array<float, 3>;  // red, green, blue
// How light a colour is, times one of these. Chosen by eye.
constexpr Shade kMoon{1.25f, 0.175f, 0.25f}, kNear{1.25f, 0.55f, 0.2f}, kFar{1.7f, 0.65f, 0.5f};
constexpr float kDark = 12;  // of 31. What's further back and darker than this keeps some of its own colour, the more the darker it is

enum class Part { kTheMoon, kInFront, kBehind };
// The first row has the moon, then the root in front of the fighters, then the statues' bibs. Rows 1 to 9 are the ground and the trees close by.
Part PartOf(size_t row, size_t place)
{
    if (row == 0) return place < 32 ? Part::kTheMoon : place < 48 ? Part::kInFront : Part::kBehind;
    return row < 10 ? Part::kInFront : Part::kBehind;
}

Shade Red(const Shade& own, Part part)
{
    const auto [red, green, blue] = own;
    const float light = (red + 2 * green + blue) / 4;
    // The bibs and the flowers are red as they are, and only get stronger. The lantern's orange stays.
    if (red > green + blue || (red > green + 1 && part == Part::kBehind)) return blue > green - 3 ? Shade{red * 1.3f, green / 2, blue / 2} : own;
    if (part == Part::kTheMoon) return {6 + light * kMoon[0], 1 + light * kMoon[1], light * kMoon[2]};  // its night sky is dark red, not black
    if (part == Part::kInFront) return {light * kNear[0], light * kNear[1], light * kNear[2]};
    const float much = std::min(1.0f, light / kDark), rest = 1 - much;
    return {red * rest + light * kFar[0] * much, green * rest + light * kFar[1] * much, blue * 0.8f * rest + light * kFar[2] * much};
}

}  // namespace

void MakeRed(std::span<uint8_t> colours)
{
    if (colours.size() != kAkumasColours) return;
    for (size_t i = 0; i < colours.size() / 2; ++i) {
        const size_t row = i / 64, place = i % 64;
        if (!place) continue;  // nothing is there
        const unsigned kept = colours[2 * i] | unsigned(colours[2 * i + 1]) << 8;
        const Shade red = Red({float(kept >> 10 & 31), float(kept >> 5 & 31), float(kept & 31)}, PartOf(row, place));
        unsigned made = kept & 0x8000;
        for (int c = 0; c < 3; ++c) made |= unsigned(std::clamp(int(red[size_t(c)] + 0.5f), 0, 31)) << (10 - 5 * c);
        colours[2 * i] = uint8_t(made), colours[2 * i + 1] = uint8_t(made >> 8);
    }
}

}  // namespace sf3tsoereborn::menu
