#include "colours/projectiles.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace sf3tsoereborn::colours {

namespace {
constexpr int kFromTheAir = 4, kFromTheAirInBlue = 11;  // in ProjectileLooks
bool DrawnDown(int look) { return look == kFromTheAir || look == kFromTheAirInBlue; }
}

std::span<const ProjectileLook> ProjectileLooks()
{
    static const ProjectileLook kLooks[] = {
        {"RYU", "HADOKEN", kSharedPictures, 2, 19, 9, 28, 9, 0, 34, 1897, 0, 0, 1},
        {"RYU", "SUPER", kSharedPictures, 2, 20, 56, 63, 58, 4, 122, 3110, 0, 0, 1},
        {"RYU", "ELECTRIC", kSharedPictures, 2, 20, 64, 71, 64, 8, 37, 1726, 0, 0, 1, false, 65},
        {"AKUMA", "FIRE", kSharedPictures, 14, 21, 30, 49, 30, 3, 34, 1897, 0, 0, 2},
        {"AKUMA", "AIR", 15, 14, 20, 848, 855, 851, 114, 40, 1243, 0, 1, 1, false, 850, 0, 0, true},
        {"AKUMA", "SUPER", 15, 14, 20, 862, 877, 870, 105, 61, 3740, 0, 0, 1, false, 871},
        {"SEAN", "SUPER", kSharedPictures, 12, 20, 79, 90, 79, 53, 42, 2394, 0, 0, 1, false, 84},
        {"CHUN-LI", "KIKOKEN", 16, 15, 19, 1581, 1598, 1584, 208, 42, 1088, 0, 0, 1, false, 1585, 1599, 1607, true},
        {"REMY", "PROJECTILE", 20, 19, 19, 928, 935, 930, 160, 16, 370, 0, 0, 0, false, 0, 449, 454},
        {"URIEN", "SPHERE", 14, 13, 52, 1344, 1373, 1360, -1, 45, 1988, 52, 0, 0},
        {"ORO", "ORB", 10, 9, 19, 1288, 1299, 1294, 36, 55, 3001, 4, 0, 0, false, 1291, 1300, 1304, true},
        // The new air Hadoken: Akuma's, in blue
        {"RYU", "AIR", 15, 14, 20, 848, 855, 851, 114, 40, 1243, 0, 1, 1, true, 850, 0, 0, true},
    };
    return kLooks;
}

std::span<const Thrown> AllThrown()
{
    static const Thrown kThrown[] = {
        {2, "HADOKEN", 0, {0x00, 0x07, 0x4F, 0x88, 0x96}},
        {2, "FIRE HADOKEN", 3, {0x4A, 0x75, 0x91, 0x92, 0x97, 0x98, 0x99}},
        {2, "SUPER HADOKEN", 1, {0x05}},
        {2, "ELECTRIC HADOKEN", 2, {0x06}},
        {9, "SUN DISK", -1, {0x1B, 0x25, 0x26, 0x27, 0x28}},
        {9, "ORB", 10, {0x20}},
        {11, "HADOKEN", 0, {0x00, 0x07, 0x4F, 0x88, 0x96}},
        {12, "SUPER FIREBALL", 6, {0x08}},
        {13, "METAL SPHERE", 9, {0x56, 0x5B, 0x90}},
        {14, "HADOKEN", 0, {0x00, 0x07, 0x4F, 0x88, 0x96}},
        {14, "FIRE HADOKEN", 3, {0x4A, 0x75, 0x91, 0x92, 0x97, 0x98, 0x99}},
        {14, "AIR HADOKEN", 4, {0x7A, 0x94}},
        {14, "SUPER HADOKEN", 5, {0x6B, 0x93, 0x7F, 0x95}},
        {15, "KIKOKEN", 7, {0xB3, 0xB8}},
        {19, "PROJECTILE", 8, {0x9E, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8}},
        // Of the new moves. At the end, as the colours that players save go by the place in this list.
        {2, "AIR HADOKEN", kFromTheAirInBlue, {0x7A, 0x94}},
        {11, "AIR HADOKEN", kFromTheAirInBlue, {0x7A, 0x94}},
        {12, "HADOKEN", 0, {0x07, 0x4F}},
    };
    return kThrown;
}

std::span<const NewThrown> AllNewThrown()
{
    static const NewThrown kNew[] = {
        {2, "AIR HADOKEN", {0x7A, 0x94, 0x7F}, kFromTheAirInBlue}, {11, "AIR HADOKEN", {0x7A, 0x94}, kFromTheAirInBlue}, {12, "HADOKEN", {0x07, 0x4F}, 0}};
    return kNew;
}

std::span<const Livened> AllLivened()
{
    constexpr int kElectric = 2, kFire = 3;
    static const Livened kAll[] = {
        {2, 3, 7, kElectric, false}, {2, 44, 47, kElectric, false}, {2, 117, 117, kElectric, true},  // EX, Shinku Hadoken, EX in the air
        {2, 118, 121, kElectric, true, 1.7},                                                         // Shinku Hadoken in the air
        {11, 43, 43, kFire, false},                                                                  // EX
    };
    return kAll;
}

std::map<int, Colour> InShadesOf(const std::map<int, Colour>& colours, const std::map<int, Colour>& shades)
{
    if (colours.empty() || shades.empty()) return colours;
    const auto light = [](Colour c) { return c.red * 5 + c.green * 9 + c.blue * 2; };
    const auto range = [&](const std::map<int, Colour>& of) {
        const auto [low, high] = std::ranges::minmax_element(of, {}, [&](const auto& each) { return light(each.second); });
        return std::pair{light(low->second), light(high->second)};
    };
    const auto [low, high] = range(colours);
    const auto [to_low, to_high] = range(shades);
    std::map<int, Colour> out;
    for (const auto& [number, colour] : colours) {
        const int wanted = high == low ? to_high : to_low + (light(colour) - low) * (to_high - to_low) / (high - low);
        out[number] = std::ranges::min_element(shades, {}, [&](const auto& each) { return std::abs(light(each.second) - wanted); })->second;
    }
    return out;
}

bool IsNew(int thrown)
{
    const Thrown& which = AllThrown()[size_t(thrown)];
    return std::ranges::any_of(AllNewThrown(), [&](const NewThrown& each) { return each.fighter == which.fighter && std::string_view(each.name) == which.name; });
}

int ThrownBy(int fighter, std::string_view name)
{
    const auto all = AllThrown();
    const auto found = std::ranges::find_if(all, [&](const Thrown& each) { return each.fighter == fighter && each.name == name; });
    return found == all.end() ? -1 : int(found - all.begin());
}

bool FliesDown(int thrown) { return DrawnDown(AllThrown()[size_t(thrown)].looks); }

double TurnFor(int thrown, int look)
{
    constexpr double kFlies = 42, kDrawn = 36;  // measured: the way it goes, and the pictures
    if (FliesDown(thrown)) return DrawnDown(look) ? 0 : kFlies;
    return DrawnDown(look) ? -kDrawn : 0;
}

int FittingSize(int thrown, int look)
{
    constexpr int kDiskTall = 21, kDiskDots = 394;  // the one that isn't a look itself
    const int own = AllThrown()[size_t(thrown)].looks;
    const ProjectileLook& to = ProjectileLooks()[size_t(look)];
    const double tall = own < 0 ? kDiskTall : ProjectileLooks()[size_t(own)].tall, dots = own < 0 ? kDiskDots : ProjectileLooks()[size_t(own)].dots;
    // Half by how tall they are, half by how much there is to see.
    const double fits = std::sqrt(tall / to.tall * std::sqrt(dots / to.dots));
    return std::clamp(int(fits * 100 / kSizeStep + 0.05) * kSizeStep, kSmallest, 100);
}

int SizeOf(const std::map<int, int>& sizes, int thrown, int look)
{
    const auto found = sizes.find(SwapRow(thrown, look));
    return found == sizes.end() ? FittingSize(thrown, look) : found->second;
}

namespace {

constexpr char kLookMessage = char(0x83);
constexpr int kFirstSentSpark = 0x70;  // and the player; no row of effects has this number
constexpr int kFirstSentSwap = 0x80;  // and the projectile's place in AllThrown; lower ones are rows of effects

// A bit for each colour that's there, and those colours as the game's two bytes
std::string PackColours(const std::map<int, Colour>& colours)
{
    std::string packed(kColours / 8, '\0');
    for (const auto& [number, colour] : colours) {
        if (number < 1 || number >= kColours) continue;
        char& bits = packed[size_t(number / 8)];
        bits = char(bits | 1 << number % 8);
        const uint16_t value = ToGame(colour);
        packed += char(value & 0xFF);
        packed += char(value >> 8);
    }
    return packed;
}

// Takes them from the front of `packed`
std::optional<std::map<int, Colour>> TakeColours(std::string_view& packed)
{
    constexpr size_t kBits = kColours / 8;
    if (packed.size() < kBits) return std::nullopt;
    const std::string_view bits = packed.substr(0, kBits);
    packed.remove_prefix(kBits);
    std::map<int, Colour> colours;
    for (int number = 0; number < kColours; ++number) {
        if (!(uint8_t(bits[size_t(number / 8)]) >> number % 8 & 1)) continue;
        if (number == 0 || packed.size() < 2) return std::nullopt;
        colours[number] = FromGame(uint16_t(uint8_t(packed[0]) | uint8_t(packed[1]) << 8));
        packed.remove_prefix(2);
    }
    return colours;
}

}  // namespace

// The kind of message and the fighter. Then each projectile: its place, the look, the size, the colours. Then the hit sparks: which player,
// the colours. Then each effect: the row, the colours. If it ever were too long, the last effects would stay behind.
std::string PackLook(const SentLook& look)
{
    std::string packed{kLookMessage, char(look.fighter)};
    const auto add = [&](const std::string& one) {
        if (packed.size() + one.size() <= kMostSent) packed += one;
    };
    for (const auto& [thrown, which] : look.swaps.looks) {
        const auto colours = look.swaps.colours.find(SwapRow(thrown, which));
        add(std::string{char(kFirstSentSwap + thrown), char(which), char(SizeOf(look.swaps.sizes, thrown, which))} +
            PackColours(colours == look.swaps.colours.end() ? std::map<int, Colour>{} : colours->second));
    }
    for (const auto& [player, colours] : look.sparks)
        if ((player == 0 || player == 1) && !colours.empty()) add(char(kFirstSentSpark + player) + PackColours(colours));
    for (const auto& [row, colours] : look.effects)
        if (IsEffectRow(row) && IsRow(row) && !colours.empty()) add(char(row) + PackColours(colours));
    return packed;
}

std::optional<SentLook> UnpackLook(std::string_view packed)
{
    if (packed.size() < 2 || packed.size() > kMostSent || packed[0] != kLookMessage) return std::nullopt;
    SentLook look{uint8_t(packed[1]), {}, {}, {}};
    if (look.fighter < 0 || look.fighter >= kFighters) return std::nullopt;
    packed.remove_prefix(2);
    const auto take = [&] {
        const int value = uint8_t(packed.front());
        packed.remove_prefix(1);
        return value;
    };
    while (!packed.empty()) {
        const int what = take();
        if (what == kFirstSentSpark || what == kFirstSentSpark + 1) {
            auto colours = TakeColours(packed);
            if (!colours || colours->empty() || !look.sparks.emplace(what - kFirstSentSpark, std::move(*colours)).second) return std::nullopt;
            continue;
        }
        if (what < kFirstSentSwap) {
            auto colours = TakeColours(packed);
            if (!colours || colours->empty() || !IsEffectRow(what) || !IsRow(what) || !look.effects.emplace(what, std::move(*colours)).second) return std::nullopt;
            continue;
        }
        if (packed.size() < 2) return std::nullopt;
        const int thrown = what - kFirstSentSwap, which = take(), size = take();
        auto colours = TakeColours(packed);
        if (!colours || thrown >= int(AllThrown().size()) || AllThrown()[size_t(thrown)].fighter != look.fighter || which >= int(ProjectileLooks().size()) ||
            size < kSmallest || size > kBiggest || !look.swaps.looks.emplace(thrown, which).second)
            return std::nullopt;
        look.swaps.sizes[SwapRow(thrown, which)] = size;
        if (!colours->empty()) look.swaps.colours[SwapRow(thrown, which)] = std::move(*colours);
    }
    return look;
}

static std::string OneToText(const Swaps& swaps)
{
    std::string text;
    for (const auto& [thrown, look] : swaps.looks)
        text += std::string(AllThrown()[size_t(thrown)].name) + " = " + ProjectileLooks()[size_t(look)].FullName() + "\n";
    for (const auto& [row, size] : swaps.sizes) text += "size " + std::to_string(row) + " = " + std::to_string(size) + "\n";
    for (const auto& [row, colours] : swaps.colours)
        for (const auto& [number, c] : colours)
            text += "colour " + std::to_string(row) + " " + std::to_string(number) + " = " + std::to_string(c.red) + " " +
                    std::to_string(c.green) + " " + std::to_string(c.blue) + "\n";
    return text;
}

std::string SwapsToText(const ButtonSwaps& swaps)
{
    std::string text;
    for (size_t i = 0; i < swaps.size(); ++i)
        if (const std::string one = OneToText(swaps[i]); !one.empty()) text += "outfit " + std::to_string(i) + "\n" + one;
    return text;
}

std::optional<ButtonSwaps> SwapsFromText(std::string_view text, int fighter, std::string* problem)
{
    ButtonSwaps all;
    Swaps swaps;       // of the button that's being read
    int button = -1;   // -1: from before the buttons had their own; it's for all of them
    const auto keep = [&] {
        if (button >= 0) all[size_t(button)] = swaps;
        else std::fill_n(all.begin(), kLooksEach, swaps);  // there were no packs then
        swaps = {};
    };
    const auto thrown_all = AllThrown();
    const auto looks = ProjectileLooks();
    const auto read = [&](std::string_view line) {
        if (line.starts_with("outfit ")) {
            int which = -1;
            const auto [end, error] = std::from_chars(line.data() + 7, line.data() + line.size(), which);
            if (error != std::errc() || end != line.data() + line.size() || which < 0 || which >= kLooks) return false;
            keep();
            button = which;
            return true;
        }
        const size_t equals = line.find(" = ");
        if (equals == std::string_view::npos) return false;
        const std::string_view name = line.substr(0, equals), value = line.substr(equals + 3);
        const auto known = [&](int row) {
            const int thrown = (row - kFirstSwap) / 20, look = (row - kFirstSwap) % 20;
            return row >= kFirstSwap && thrown < int(thrown_all.size()) && thrown_all[size_t(thrown)].fighter == fighter && look < int(looks.size());
        };
        if (name.starts_with("size ")) {
            int row = 0, size = 0;
            const std::string_view which = name.substr(5);
            const auto first = std::from_chars(which.data(), which.data() + which.size(), row);
            const auto second = std::from_chars(value.data(), value.data() + value.size(), size);
            if (first.ec != std::errc() || first.ptr != which.data() + which.size() || second.ec != std::errc() || second.ptr != value.data() + value.size() ||
                !known(row) || size < kSmallest || size > kBiggest)
                return false;
            swaps.sizes[row] = size;
            return true;
        }
        if (!name.starts_with("colour ")) {
            const int thrown = ThrownBy(fighter, name);
            const auto look = std::ranges::find_if(looks, [&](const ProjectileLook& each) { return each.FullName() == value; });
            if (thrown < 0 || look == looks.end()) return false;
            swaps.looks[thrown] = int(look - looks.begin());
            return true;
        }
        int numbers[5];
        std::string_view parts[] = {name.substr(7), value};
        for (size_t i = 0; i < std::size(numbers); ++i) {
            std::string_view& part = parts[i < 2 ? 0 : 1];
            while (part.starts_with(' ')) part.remove_prefix(1);
            const auto [end, error] = std::from_chars(part.data(), part.data() + part.size(), numbers[i]);
            if (error != std::errc()) return false;
            part.remove_prefix(size_t(end - part.data()));
        }
        const auto [row, number, red, green, blue] = numbers;
        if (!parts[0].empty() || !parts[1].empty() || !known(row) || number < 1 || number >= kColours ||
            std::min({red, green, blue}) < 0 || std::max({red, green, blue}) > 31)
            return false;
        swaps.colours[row][number] = {uint8_t(red), uint8_t(green), uint8_t(blue)};
        return true;
    };
    for (int number = 1; !text.empty(); ++number) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty() || line[0] == '#') continue;
        if (read(line)) continue;
        if (problem) *problem = "line " + std::to_string(number);
        return std::nullopt;
    }
    keep();
    return all;
}

}  // namespace sf3tsoereborn::colours
