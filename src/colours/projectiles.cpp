#include "colours/projectiles.h"

#include <algorithm>
#include <charconv>
#include <iterator>

namespace sf3tsoereborn::colours {

std::span<const ProjectileLook> ProjectileLooks()
{
    static const ProjectileLook kLooks[] = {
        {"RYU", "HADOKEN", kSharedPictures, 2, 19, 9, 28, 9, 0, 0},
        {"RYU", "SUPER", kSharedPictures, 2, 20, 56, 63, 58, 4, 0},
        {"RYU", "ELECTRIC", kSharedPictures, 2, 20, 64, 71, 64, 8, 0},
        {"AKUMA", "FIRE", kSharedPictures, 14, 21, 30, 49, 30, 3, 0},
        {"AKUMA", "AIR", 15, 14, 20, 848, 855, 851, 114, 0},
        {"AKUMA", "SUPER", 15, 14, 20, 862, 877, 870, 105, 0},
        {"SEAN", "SUPER", kSharedPictures, 12, 20, 79, 90, 79, 53, 0},
        {"CHUN-LI", "KIKOKEN", 16, 15, 19, 1581, 1598, 1584, 208, 0},
        {"REMY", "PROJECTILE", 20, 19, 19, 928, 935, 930, 160, 0},
        {"URIEN", "SPHERE", 14, 13, 52, 1344, 1373, 1360, -1, 52},
        {"ORO", "ORB", 10, 9, 19, 1288, 1299, 1294, 36, 4},
    };
    return kLooks;
}

std::span<const Thrown> AllThrown()
{
    static const Thrown kThrown[] = {
        {2, "HADOKEN", {0x00, 0x07, 0x4F, 0x88, 0x96}},
        {2, "FIRE HADOKEN", {0x4A, 0x75, 0x91, 0x92, 0x97, 0x98, 0x99}},
        {2, "SUPER HADOKEN", {0x05}},
        {2, "ELECTRIC HADOKEN", {0x06}},
        {9, "SUN DISK", {0x1B, 0x25, 0x26, 0x27, 0x28}},
        {9, "ORB", {0x20}},
        {11, "HADOKEN", {0x00, 0x07, 0x4F, 0x88, 0x96}},
        {12, "SUPER FIREBALL", {0x08}},
        {13, "METAL SPHERE", {0x56, 0x5B, 0x90}},
        {14, "HADOKEN", {0x00, 0x07, 0x4F, 0x88, 0x96}},
        {14, "FIRE HADOKEN", {0x4A, 0x75, 0x91, 0x92, 0x97, 0x98, 0x99}},
        {14, "AIR HADOKEN", {0x7A, 0x94}},
        {14, "SUPER HADOKEN", {0x6B, 0x93, 0x7F, 0x95}},
        {15, "KIKOKEN", {0xB3, 0xB8}},
        {19, "PROJECTILE", {0x9E, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8}},
    };
    return kThrown;
}

int ThrownBy(int fighter, std::string_view name)
{
    const auto all = AllThrown();
    const auto found = std::ranges::find_if(all, [&](const Thrown& each) { return each.fighter == fighter && each.name == name; });
    return found == all.end() ? -1 : int(found - all.begin());
}

std::string SwapsToText(const Swaps& swaps)
{
    std::string text;
    for (const auto& [thrown, look] : swaps.looks)
        text += std::string(AllThrown()[size_t(thrown)].name) + " = " + ProjectileLooks()[size_t(look)].FullName() + "\n";
    for (const auto& [row, colours] : swaps.colours)
        for (const auto& [number, c] : colours)
            text += "colour " + std::to_string(row) + " " + std::to_string(number) + " = " + std::to_string(c.red) + " " +
                    std::to_string(c.green) + " " + std::to_string(c.blue) + "\n";
    return text;
}

std::optional<Swaps> SwapsFromText(std::string_view text, int fighter, std::string* problem)
{
    Swaps swaps;
    const auto thrown_all = AllThrown();
    const auto looks = ProjectileLooks();
    const auto read = [&](std::string_view line) {
        const size_t equals = line.find(" = ");
        if (equals == std::string_view::npos) return false;
        const std::string_view name = line.substr(0, equals), value = line.substr(equals + 3);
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
        const int thrown = (row - kFirstSwap) / 20, look = (row - kFirstSwap) % 20;
        const bool known = row >= kFirstSwap && thrown < int(thrown_all.size()) && thrown_all[size_t(thrown)].fighter == fighter && look < int(looks.size());
        if (!parts[0].empty() || !parts[1].empty() || !known || number < 1 || number >= kColours ||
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
    return swaps;
}

}  // namespace sf3tsoereborn::colours
