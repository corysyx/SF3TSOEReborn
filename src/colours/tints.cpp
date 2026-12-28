#include "colours/tints.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "colours/colour_editor.h"
#include "colours/gis.h"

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

std::vector<Colour> TintedPart(std::span<const Colour> shades, int tint, bool glows)
{
    constexpr int kDark = 17, kFrom = 11, kTo = 27;  // of 31
    int lowest = 31, highest = 0;
    for (const Colour each : shades) lowest = std::min(lowest, Brightness(each)), highest = std::max(highest, Brightness(each));
    std::vector<Colour> out;
    for (Colour each : shades) {
        if (!glows && highest < kDark) {
            const auto light = uint8_t(highest > lowest ? kFrom + (kTo - kFrom) * (Brightness(each) - lowest) / (highest - lowest) : (kFrom + kTo) / 2);
            each = {light, light, light};
        }
        out.push_back(Tinted(each, tint, glows));
    }
    return out;
}

std::vector<Colour> TwoTone(std::span<const Colour> shades, int light, int shadow, bool glows)
{
    auto out = TintedPart(shades, light, glows);
    if (light == shadow) return out;
    const auto dark = TintedPart(shades, shadow, glows);
    int lowest = 31, highest = 0;
    for (const Colour each : shades) lowest = std::min(lowest, Brightness(each)), highest = std::max(highest, Brightness(each));
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = highest > lowest ? double(Brightness(shades[i]) - lowest) / (highest - lowest) : 1;
        const double lit = std::clamp((at - 0.55) / 0.2, 0.0, 1.0);
        const auto mix = [lit](uint8_t a, uint8_t b) { return uint8_t(std::lround(a * lit + b * (1 - lit))); };
        out[i] = {mix(out[i].red, dark[i].red), mix(out[i].green, dark[i].green), mix(out[i].blue, dark[i].blue)};
    }
    return out;
}

std::array<Colour, kColours> InGi(const std::array<Colour, kColours>& original, const std::array<Colour, kColours>& now, const Gi& gi)
{
    auto out = now;
    const auto dye = [&](int first, int last, int light, int shadow) {
        const auto shades = TwoTone(std::span(original).subspan(size_t(first), size_t(last - first + 1)), light, shadow, false);
        std::ranges::copy(shades, out.begin() + first);
    };
    dye(kTopFirst, kTopLast, gi.top, gi.top_shadow);
    dye(kTrousersFirst, kTrousersLast, gi.trousers, gi.trousers_shadow);
    return out;
}

}  // namespace sf3tsoereborn::colours
