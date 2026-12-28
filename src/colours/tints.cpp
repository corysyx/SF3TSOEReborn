#include "colours/tints.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "colours/colour_editor.h"
#include "colours/gis.h"

namespace sf3tsoereborn::colours {
namespace {

struct Hue { const char* name; double hue; };
constexpr std::array<Hue, kTintColumns> kHues{{{"RED", 0}, {"SCARLET", .035}, {"ORANGE", .07}, {"AMBER", .093}, {"GOLD", .115}, {"SUN", .135},
    {"YELLOW", .155}, {"CITRUS", .195}, {"LIME", .24}, {"LEAF", .30}, {"GREEN", .36}, {"MINT", .42}, {"TEAL", .47}, {"AQUA", .495}, {"CYAN", .52},
    {"SKY", .56}, {"BLUE", .60}, {"ROYAL BLUE", .64}, {"INDIGO", .68}, {"VIOLET", .72}, {"PURPLE", .76}, {"MAGENTA", .83}, {"PINK", .90}, {"ROSE", .95}}};
struct Tone { const char* name; double strength, light; };
constexpr std::array<Tone, kToneRows> kTones{{{"PALE", .20, 1}, {"PASTEL", .42, 1}, {"SOFT", .68, 1}, {"BRIGHT", .95, 1},
    {"DEEP", .92, .68}, {"DARK", .85, .40}, {"MIDNIGHT", .90, .24}, {"MUTED", .50, .72}, {"MURKY", .45, .42}}};
struct Plain { const char* name; double hue, strength, light; };
constexpr std::array<Plain, kTintColumns> kEarth{{{"IVORY", .14, .08, 1}, {"CREAM", .12, .18, 1}, {"PEACH", .06, .28, 1}, {"VANILLA", .125, .30, .96},
    {"SAND", .11, .34, .90}, {"BEIGE", .10, .32, .82}, {"KHAKI", .13, .42, .72}, {"TAN", .085, .50, .74}, {"HONEY", .10, .70, .80}, {"BRONZE", .08, .75, .62},
    {"COPPER", .05, .66, .72}, {"CLAY", .035, .55, .62}, {"OLIVE", .16, .65, .46}, {"MOSS", .22, .50, .40}, {"CAMEL", .09, .58, .58}, {"BROWN", .065, .66, .50},
    {"RUST", .03, .80, .52}, {"CHESTNUT", .025, .66, .42}, {"COFFEE", .07, .55, .36}, {"MAHOGANY", .01, .70, .34}, {"CHOCOLATE", .055, .70, .30},
    {"WINE", .97, .75, .32}, {"ESPRESSO", .06, .55, .20}, {"DARK OAK", .08, .60, .14}}};
constexpr double kLightestGrey = 1, kDarkestGrey = .05;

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

// Half of the last row is white with a hint of a hue, the other half black with one; every second hue.
struct Hint { bool dark; const Hue& hue; };
Hint HintIn(int column) { return {column >= kTintColumns / 2, kHues[size_t(column * 2 % kTintColumns)]}; }

Parts Full(int tint)
{
    const int row = tint / kTintColumns, column = tint % kTintColumns;
    if (row < kToneRows) return FromHue(kHues[size_t(column)].hue, kTones[size_t(row)].strength, kTones[size_t(row)].light);
    if (row == kGreyRow) {
        const double light = kLightestGrey + (kDarkestGrey - kLightestGrey) * column / (kTintColumns - 1);
        return {light, light, light};
    }
    if (row == kEarthRow) return FromHue(kEarth[size_t(column)].hue, kEarth[size_t(column)].strength, kEarth[size_t(column)].light);
    const Hint hint = HintIn(column);
    return hint.dark ? FromHue(hint.hue.hue, .55, .15) : FromHue(hint.hue.hue, .10, 1);
}

Colour ToColour(const Parts& parts)
{
    const auto part = [](double value) { return uint8_t(std::clamp(int(std::lround(31 * value)), 0, 31)); };
    return {part(parts[0]), part(parts[1]), part(parts[2])};
}

}  // namespace

std::string TintName(int tint)
{
    const int row = tint / kTintColumns, column = tint % kTintColumns;
    if (row < kToneRows) return std::string(kTones[size_t(row)].name) + " " + kHues[size_t(column)].name;
    if (row == kEarthRow) return kEarth[size_t(column)].name;
    if (row == kGreyRow) {
        if (column == 0) return "WHITE";
        if (column == kTintColumns - 1) return "BLACK";
        return std::string(column < 8 ? "LIGHT GREY " : column < 16 ? "GREY " : "DARK GREY ") + std::to_string(column % 8 + (column >= 8));
    }
    const Hint hint = HintIn(column);
    return std::string(hint.hue.name) + (hint.dark ? " BLACK" : " WHITE");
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

// For each shade, how much of it is in the light, 0 to 1
static std::vector<double> InTheLight(std::span<const Colour> shades)
{
    int lowest = 31, highest = 0;
    for (const Colour each : shades) lowest = std::min(lowest, Brightness(each)), highest = std::max(highest, Brightness(each));
    std::vector<double> lit;
    for (const Colour each : shades) {
        const double at = highest > lowest ? double(Brightness(each) - lowest) / (highest - lowest) : 1;
        lit.push_back(std::clamp((at - 0.55) / 0.2, 0.0, 1.0));
    }
    return lit;
}

std::vector<Colour> TwoTone(std::span<const Colour> shades, int light, int shadow, bool glows)
{
    auto out = TintedPart(shades, light, glows);
    if (light == shadow) return out;
    const auto dark = TintedPart(shades, shadow, glows);
    const auto lit = InTheLight(shades);
    for (size_t i = 0; i < out.size(); ++i) {
        const auto mix = [&](uint8_t a, uint8_t b) { return uint8_t(std::lround(a * lit[i] + b * (1 - lit[i]))); };
        out[i] = {mix(out[i].red, dark[i].red), mix(out[i].green, dark[i].green), mix(out[i].blue, dark[i].blue)};
    }
    return out;
}

std::optional<std::pair<int, int>> FindTones(std::span<const Colour> shades, std::span<const Colour> now, bool glows)
{
    if (shades.empty() || shades.size() != now.size()) return std::nullopt;
    // Only the tints that fit the shades fully in the light, or fully in the shadows, are worth trying together.
    const auto lit = InTheLight(shades);
    std::vector<int> lights, shadows;
    for (int tint = 0; tint < kTints; ++tint) {
        const auto dyed = TintedPart(shades, tint, glows);
        bool all = true, light = true, shadow = true;
        for (size_t i = 0; i < dyed.size(); ++i) {
            if (dyed[i] == now[i]) continue;
            all = false;
            if (lit[i] == 1) light = false;
            if (lit[i] == 0) shadow = false;
        }
        if (all) return std::pair{tint, tint};
        if (light) lights.push_back(tint);
        if (shadow) shadows.push_back(tint);
    }
    for (const int light : lights)
        for (const int shadow : shadows)
            if (std::ranges::equal(TwoTone(shades, light, shadow, glows), now)) return std::pair{light, shadow};
    return std::nullopt;
}

Colour Adjusted(Colour colour, Adjust by)
{
    if (by == Adjust{}) return colour;
    double parts[] = {colour.red / 31.0, colour.green / 31.0, colour.blue / 31.0};
    const double grey = 0.3125 * parts[0] + 0.5625 * parts[1] + 0.125 * parts[2];  // as Brightness
    const double saturation = by.saturation < 0 ? 1 + by.saturation / double(kMostAdjust) : 1 + 1.5 * by.saturation / kMostAdjust;
    const double brightness = by.brightness / double(kMostAdjust);
    uint8_t out[3];
    for (int i = 0; i < 3; ++i) {
        double part = std::clamp(grey + (parts[i] - grey) * saturation, 0.0, 1.0);
        // Down to a fifth. Up: more light, and what's full of it already goes towards white.
        if (brightness < 0) part *= 1 + 0.8 * brightness;
        else part = std::min(1.0, part * (1 + 0.6 * brightness)), part += (1 - part) * 0.45 * brightness * std::min(1.0, 4 * grey);
        out[i] = uint8_t(std::clamp(int(std::lround(31 * part)), 0, 31));
    }
    return {out[0], out[1], out[2]};
}

std::vector<Colour> Dyed(std::span<const Colour> shades, const Dye& dye, bool glows)
{
    auto out = dye.light < 0 ? std::vector(shades.begin(), shades.end()) : TwoTone(shades, dye.light, dye.shadow, glows);
    for (Colour& each : out) each = Adjusted(each, dye.adjust);
    return out;
}

std::optional<Dye> FindDye(std::span<const Colour> shades, std::span<const Colour> now, bool glows)
{
    if (shades.empty() || shades.size() != now.size()) return std::nullopt;
    if (std::ranges::equal(shades, now)) return Dye{};
    if (const auto found = FindTones(shades, now, glows)) return Dye{found->first, found->second, {}};
    // The smallest move of the sliders that does it, and without a tint before one with
    std::vector<Adjust> all;
    for (int b = -kMostAdjust; b <= kMostAdjust; ++b)
        for (int s = -kMostAdjust; s <= kMostAdjust; ++s) all.push_back({b, s});
    std::ranges::stable_sort(all, {}, [](Adjust a) { return std::abs(a.brightness) + std::abs(a.saturation); });
    const auto fits = [&](std::span<const Colour> dyed, Adjust by) { return std::ranges::equal(dyed, now, [&](Colour a, Colour b) { return Adjusted(a, by) == b; }); };
    for (const Adjust by : all)
        if (fits(shades, by)) return Dye{-1, -1, by};
    // As FindTones: which tints could be the one in the light, and which the one in the shadows
    const auto lit = InTheLight(shades);
    std::vector<std::vector<Colour>> dyed;
    for (int tint = 0; tint < kTints; ++tint) dyed.push_back(TintedPart(shades, tint, glows));
    std::optional<Dye> two;
    for (const Adjust by : all) {
        std::vector<int> lights, shadows;
        for (int tint = 0; tint < kTints; ++tint) {
            bool light = true, shadow = true;
            for (size_t i = 0; i < now.size() && (light || shadow); ++i) {
                if ((lit[i] != 1 || !light) && (lit[i] != 0 || !shadow)) continue;
                if (Adjusted(dyed[size_t(tint)][i], by) == now[i]) continue;
                (lit[i] == 1 ? light : shadow) = false;
            }
            if (light && shadow && fits(dyed[size_t(tint)], by)) return Dye{tint, tint, by};
            if (light) lights.push_back(tint);
            if (shadow) shadows.push_back(tint);
        }
        if (two || lights.size() * shadows.size() > 400) continue;  // too many: that says nothing
        for (const int light : lights)
            for (const int shadow : shadows)
                if (!two && fits(TwoTone(shades, light, shadow, glows), by)) two = Dye{light, shadow, by};
    }
    return two;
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
