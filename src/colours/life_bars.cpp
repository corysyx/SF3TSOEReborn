#include "colours/life_bars.h"

#include <algorithm>
#include <cstddef>

namespace sf3tsoereborn::colours {
namespace {

using File = std::span<const uint8_t>;

// "DXT5": squares of 4 by 4 dots, 16 bytes each. The first 8 are how solid the dots are; then two colours, and for each dot
// two bits that choose one of them or a mix.
constexpr int kWide = 1232, kHigh = 1280, kSquare = 4, kRow = kWide / kSquare;
constexpr size_t kHead = 128, kSquareSize = 16;

struct Area { int part, left, top, right, bottom; };
constexpr Area kAreas[] = {
    {0, 616, 16, 1164, 40}, {1, 616, 48, 1164, 72}, {2, 616, 80, 1164, 104}, {3, 616, 112, 1164, 136},
    {4, 616, 176, 996, 196}, {4, 616, 208, 996, 228}, {4, 616, 240, 996, 260}, {5, 616, 144, 804, 152},
    {6, 16, 16, 580, 120}, {6, 16, 144, 580, 252}, {6, 16, 272, 176, 352}, {6, 16, 400, 552, 524}, {6, 16, 528, 156, 552},
    {6, 16, 1024, 580, 1112}, {6, 16, 1152, 580, 1240},
};

struct Rgb { int red = 0, green = 0, blue = 0; };  // each 0 to 255
int Light(Rgb c) { return (c.red * 5 + c.green * 9 + c.blue * 2) / 16; }
Rgb FromPacked(uint16_t v)
{
    const int r = v >> 11 & 31, g = v >> 5 & 63, b = v & 31;
    return {r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2};
}
uint16_t ToPacked(Rgb c)
{
    const auto part = [](int value, int most) { return (std::clamp(value, 0, 255) * most + 127) / 255; };
    return uint16_t(part(c.red, 31) << 11 | part(c.green, 63) << 5 | part(c.blue, 31));
}
uint16_t Two(File file, size_t at) { return uint16_t(file[at] | file[at + 1] << 8); }
size_t SquareAt(int x, int y) { return kHead + kSquareSize * size_t(y / kSquare * kRow + x / kSquare); }

bool AsExpected(File file)
{
    constexpr std::string_view kKind = "DXT5";
    const auto four = [&](size_t at) { return Two(file, at) | Two(file, at + 2) << 16; };
    return file.size() >= kHead + kSquareSize * size_t(kRow) * (kHigh / kSquare) && four(0) == 0x20534444 && four(12) == kHigh &&
           four(16) == kWide && std::equal(kKind.begin(), kKind.end(), file.begin() + 84);
}

Rgb Dot(File file, int x, int y, bool& solid)
{
    const size_t at = SquareAt(x, y);
    const int number = y % kSquare * kSquare + x % kSquare;
    const int a = file[at], b = file[at + 1];
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= uint64_t(file[at + 2 + size_t(i)]) << (8 * i);
    const int way = int(bits >> (3 * number) & 7);
    const int alpha = way == 0 ? a : way == 1 ? b : a > b ? ((8 - way) * a + (way - 1) * b) / 7
                      : way == 6 ? 0 : way == 7 ? 255 : ((6 - way) * a + (way - 1) * b) / 5;
    solid = alpha >= 128;
    const Rgb one = FromPacked(Two(file, at + 8)), two = FromPacked(Two(file, at + 10));
    const int mix = file[at + 12 + size_t(y % kSquare)] >> (2 * (x % kSquare)) & 3;
    if (mix == 0) return one;
    if (mix == 1) return two;
    const int first = mix == 2 ? 2 : 1, second = 3 - first;
    return {(first * one.red + second * two.red) / 3, (first * one.green + second * two.green) / 3, (first * one.blue + second * two.blue) / 3};
}

// The eight shades of each part: its dots in eight equal groups from light to dark, and the middle of each group.
using Shades = std::array<std::array<Rgb, kBarShades>, kBarParts.size()>;
Shades FindShades(File file)
{
    Shades shades{};
    for (size_t part = 0; part < shades.size(); ++part) {
        std::vector<Rgb> dots;
        for (const Area& area : kAreas) {
            if (size_t(area.part) != part) continue;
            for (int y = area.top; y < area.bottom; y += 1)
                for (int x = area.left; x < area.right; x += 3) {
                    bool solid = false;
                    if (const Rgb dot = Dot(file, x, y, solid); solid) dots.push_back(dot);
                }
        }
        if (dots.empty()) continue;
        std::ranges::stable_sort(dots, [](Rgb a, Rgb b) { return Light(a) > Light(b); });
        for (size_t i = 0; i < size_t(kBarShades); ++i) {
            const size_t from = dots.size() * i / kBarShades, to = std::max(from + 1, dots.size() * (i + 1) / kBarShades);
            int64_t red = 0, green = 0, blue = 0;
            for (size_t k = from; k < to; ++k) red += dots[k].red, green += dots[k].green, blue += dots[k].blue;
            const auto count = int64_t(to - from);
            shades[part][i] = {int(red / count), int(green / count), int(blue / count)};
        }
    }
    return shades;
}

Colour ToColour(Rgb c) { return {uint8_t(c.red >> 3), uint8_t(c.green >> 3), uint8_t(c.blue >> 3)}; }

int Nearest(const std::array<Rgb, kBarShades>& shades, Rgb dot)
{
    int best = 0, least = 1 << 20;
    for (int i = 0; i < kBarShades; ++i) {
        const Rgb s = shades[size_t(i)];
        const int apart = std::abs(s.red - dot.red) + std::abs(s.green - dot.green) + std::abs(s.blue - dot.blue);
        if (apart < least) least = apart, best = i;
    }
    return best;
}

}  // namespace

std::optional<LifeBars> ReadLifeBars(File file)
{
    if (!AsExpected(file)) return std::nullopt;
    const Shades shades = FindShades(file);
    LifeBars bars;
    for (size_t part = 0; part < shades.size(); ++part)
        for (size_t i = 0; i < size_t(kBarShades); ++i) bars.colours[1 + part * kBarShades + i] = ToColour(shades[part][i]);

    // Top to bottom, each a third of its size: the frame, the bars, the super bar's frame and fill, and the stun bar.
    constexpr int kStep = 3, kGap = 5;
    constexpr Area kShown[] = {{6, 16, 16, 576, 121}, {0, 616, 16, 1160, 38}, {1, 616, 48, 1160, 70}, {2, 616, 80, 1160, 102},
                               {3, 616, 112, 1160, 134}, {6, 16, 400, 552, 460}, {4, 616, 176, 992, 193}, {5, 616, 144, 804, 152}};
    int row = 0;
    for (const Area& area : kShown) {
        for (int y = area.top; y < area.bottom; y += kStep, ++row) {
            int column = 0;
            for (int x = area.left; x < area.right; x += kStep, ++column) {
                bool solid = false;
                const Rgb dot = Dot(file, x, y, solid);
                if (!solid) continue;
                const auto colour = uint8_t(1 + area.part * kBarShades + Nearest(shades[size_t(area.part)], dot));
                auto& runs = bars.picture.runs;
                if (!runs.empty() && runs.back().y == row && runs.back().colour == colour && runs.back().x + runs.back().width == column) ++runs.back().width;
                else runs.push_back({uint16_t(column), uint16_t(row), 1, colour});
                ++bars.picture.dots[colour];
            }
            bars.picture.width = std::max(bars.picture.width, column);
        }
        row += kGap;
    }
    bars.picture.height = row - kGap;
    return bars;
}

std::optional<std::vector<uint8_t>> PaintLifeBars(File file, const std::map<int, Colour>& changed)
{
    if (!AsExpected(file)) return std::nullopt;
    const Shades shades = FindShades(file);
    Shades moved{};  // how far each shade goes
    for (const auto& [number, colour] : changed) {
        const size_t part = size_t(number - 1) / kBarShades, i = size_t(number - 1) % kBarShades;
        if (number < 1 || part >= shades.size() || colour == ToColour(shades[part][i])) continue;
        const Rgb from = shades[part][i];
        moved[part][i] = {ToFull(colour.red) - from.red, ToFull(colour.green) - from.green, ToFull(colour.blue) - from.blue};
    }
    std::vector<uint8_t> out(file.begin(), file.end());
    for (const Area& area : kAreas) {
        const auto& from = shades[size_t(area.part)];
        const auto& move = moved[size_t(area.part)];
        for (int y = area.top; y < area.bottom; y += kSquare) {
            for (int x = area.left; x < area.right; x += kSquare) {
                for (const size_t at : {SquareAt(x, y) + 8, SquareAt(x, y) + 10}) {
                    const Rgb dot = FromPacked(Two(file, at));
                    // Between the two shades that are just lighter and just darker, so that a smooth bar stays smooth.
                    size_t darker = 0;
                    while (darker < size_t(kBarShades) - 1 && Light(from[darker]) > Light(dot)) ++darker;
                    const size_t lighter = darker ? darker - 1 : 0;
                    const int span = Light(from[lighter]) - Light(from[darker]);
                    const int down = span > 0 ? std::clamp(Light(from[lighter]) - Light(dot), 0, span) : 0, all = std::max(span, 1);
                    const auto mix = [&](int Rgb::*c) { return dot.*c + (move[lighter].*c * (all - down) + move[darker].*c * down) / all; };
                    const uint16_t value = ToPacked({mix(&Rgb::red), mix(&Rgb::green), mix(&Rgb::blue)});
                    out[at] = uint8_t(value), out[at + 1] = uint8_t(value >> 8);
                }
            }
        }
    }
    return out;
}

}  // namespace sf3tsoereborn::colours
