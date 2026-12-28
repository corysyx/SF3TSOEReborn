#include "colours/tints.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "colours/colour_editor.h"

namespace sf3tsoereborn::colours {
namespace {

struct Hue { const char* name; double hue; };
constexpr std::array<Hue, kTintColumns> kHues{{{"RED", 0}, {"ORANGE", .07}, {"GOLD", .115}, {"YELLOW", .155}, {"LIME", .24},
    {"GREEN", .36}, {"TEAL", .47}, {"CYAN", .52}, {"BLUE", .60}, {"INDIGO", .68}, {"PURPLE", .76}, {"PINK", .90}}};
struct Tone { const char* name; double strength, light; };
constexpr std::array<Tone, kTintRows - 1> kTones{{{"PASTEL", .42, 1}, {"BRIGHT", .95, 1}, {"DEEP", .92, .68}, {"DARK", .85, .40}}};
struct Plain { const char* name; double hue, strength, light; };
constexpr std::array<Plain, kTintColumns> kPlain{{{"WHITE", 0, 0, 1}, {"CREAM", .12, .18, 1}, {"BEIGE", .10, .32, .86},
    {"TAN", .085, .50, .72}, {"BROWN", .065, .66, .50}, {"CHOCOLATE", .055, .70, .30}, {"SILVER", .60, .06, .78},
    {"GREY", .60, .05, .55}, {"SLATE", .60, .25, .42}, {"CHARCOAL", .65, .12, .26}, {"BLACK", .70, .15, .13},
    {"BRONZE", .08, .75, .62}}};

using Parts = std::array<double, 3>;  // red, green, blue, 0 to 1

Parts FromHue(double hue, double strength, double light)
{
    Parts parts{};
    for (int i = 0; i < 3; ++i) {
        const double place = std::fmod(hue * 6 + (i == 0 ? 0.0 : i == 1 ? 4.0 : 2.0), 6.0);  // how far from this part's own hue
        const double full = std::clamp(std::abs(place - 3) - 1, 0.0, 1.0);
        parts[size_t(i)] = light * (1 - strength * (1 - full));
    }
    return parts;
}

Parts Full(int tint)
{
    const auto row = size_t(tint / kTintColumns), column = size_t(tint % kTintColumns);
    if (row < kTones.size()) return FromHue(kHues[column].hue, kTones[row].strength, kTones[row].light);
    return FromHue(kPlain[column].hue, kPlain[column].strength, kPlain[column].light);
}

Colour ToColour(const Parts& parts)
{
    const auto part = [](double value) { return uint8_t(std::clamp(int(std::lround(31 * value)), 0, 31)); };
    return {part(parts[0]), part(parts[1]), part(parts[2])};
}

}  // namespace

std::string TintName(int tint)
{
    const auto row = size_t(tint / kTintColumns), column = size_t(tint % kTintColumns);
    return row < kTones.size() ? std::string(kTones[row].name) + " " + kHues[column].name : kPlain[column].name;
}

Colour TintSample(int tint) { return ToColour(Full(tint)); }

Colour Tinted(Colour shade, int tint, bool glows)
{
    double light = Brightness(shade) / 31.0;
    if (glows) light = (light + std::max({shade.red, shade.green, shade.blue}) / 31.0) / 2;  // a strong purple isn't dark, it shines
    // Dark shades are the colour with less light; the lightest ones go a little towards white.
    const double strength = std::min(1.0, light * (glows ? 1.5 : 1.15)), white = glows ? std::pow(std::max(0.0, light - 0.5) * 2, 1.5) : std::max(0.0, light - 0.75) * 1.2;
    Parts parts = Full(tint);
    for (double& part : parts) part = part * strength + (1 - part * strength) * white;
    return ToColour(parts);
}

}  // namespace sf3tsoereborn::colours
