#include "colours/colour_set.h"

#include <algorithm>
#include <charconv>
#include <vector>

namespace sf3tsoereborn::colours {
namespace {

// The numbers in a line, with spaces and one '=' between them; nothing when there is anything else.
std::optional<std::vector<int>> Numbers(std::string_view line)
{
    std::vector<int> out;
    const char *at = line.data(), *end = at + line.size();
    while (true) {
        while (at != end && (*at == ' ' || *at == '\t' || (*at == '=' && out.size() == 1))) ++at;
        if (at == end) return out;
        int value = 0;
        const auto [next, error] = std::from_chars(at, end, value);
        if (error != std::errc() || value < 0) return std::nullopt;
        out.push_back(value);
        at = next;
    }
}

constexpr char kEffectMessage = char(0x82);
constexpr size_t kMostPacked = 1300;  // of the 1400 that our link carries

bool IsRow(int row) { return (row >= 0 && row < kOutfits) || (row >= kFirstEffect && row < kEndEffects) || (row >= kFirstShared && row < kEndShared); }

}  // namespace

std::string ToText(const Changes& changes)
{
    std::string text;
    for (const auto& [outfit, colours] : changes) {
        if (colours.empty()) continue;
        text += (outfit < kFirstEffect ? "outfit " : "effect ") + std::to_string(outfit) + "\n";
        for (const auto& [number, c] : colours)
            text += std::to_string(number) + " = " + std::to_string(c.red) + " " + std::to_string(c.green) + " " +
                    std::to_string(c.blue) + "\n";
    }
    return text;
}

std::optional<Changes> FromText(std::string_view text, std::string* problem)
{
    Changes changes;
    std::optional<int> outfit;
    for (int number = 1; !text.empty(); ++number) {
        const size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty() || line.front() == '#') continue;

        constexpr std::string_view kOutfit = "outfit ", kEffect = "effect ";  // as long as each other
        bool good = false;
        if (line.starts_with(kOutfit) || line.starts_with(kEffect)) {
            const auto n = Numbers(line.substr(kOutfit.size()));
            good = n && n->size() == 1 && IsRow((*n)[0]) && ((*n)[0] >= kFirstEffect) == line.starts_with(kEffect);
            if (good) outfit = (*n)[0];
        } else if (outfit) {
            const auto n = Numbers(line);
            good = n && n->size() == 4 && (*n)[0] >= 1 && (*n)[0] < kColours && (*n)[1] < 32 && (*n)[2] < 32 && (*n)[3] < 32;
            if (good) changes[*outfit][(*n)[0]] = {uint8_t((*n)[1]), uint8_t((*n)[2]), uint8_t((*n)[3])};
        }
        if (!good) {
            if (problem) *problem = "line " + std::to_string(number);
            return std::nullopt;
        }
    }
    return changes;
}

void Apply(const Changes& changes, std::span<uint8_t> file)
{
    for (const auto& [outfit, colours] : changes) {
        const size_t start = size_t(outfit) * kColours * 2;
        if (!IsRow(outfit) || outfit >= kFirstShared || start + kColours * 2 > file.size()) continue;
        for (const auto& [number, colour] : colours) {
            if (number < 1 || number >= kColours) continue;
            const uint16_t value = ToGame(colour);
            file[start + 2 * number] = uint8_t(value);
            file[start + 2 * number + 1] = uint8_t(value >> 8);
        }
    }
}

// The kind of message and the fighter. Then for each row: its number, a bit for each colour that's there, and those colours as the
// game's two bytes.
std::string PackEffects(int fighter, const Changes& changes)
{
    std::vector<int> rows;
    for (const auto& [row, colours] : changes)
        if (row >= kFirstEffect && IsRow(row) && !colours.empty()) rows.push_back(row);
    const auto flash = [](int row) { return row == 16 || row == 18 || (row >= 22 && row < kEndEffects); };
    std::ranges::stable_partition(rows, [&](int row) { return !flash(row); });
    std::string packed{kEffectMessage, char(fighter)};
    for (const int row : rows) {
        std::string one(1 + kColours / 8, '\0');
        one[0] = char(row);
        for (const auto& [number, colour] : changes.at(row)) {
            if (number < 1 || number >= kColours) continue;
            char& bits = one[size_t(1 + number / 8)];
            bits = char(bits | 1 << number % 8);
            const uint16_t value = ToGame(colour);
            one += char(value & 0xFF);
            one += char(value >> 8);
        }
        if (packed.size() + one.size() <= kMostPacked) packed += one;
    }
    return packed;
}

std::optional<EffectColours> UnpackEffects(std::string_view packed)
{
    if (packed.size() < 2 || packed[0] != kEffectMessage) return std::nullopt;
    EffectColours effects{uint8_t(packed[1]), {}};
    if (effects.fighter < 1 || effects.fighter >= kFighters) return std::nullopt;
    for (size_t at = 2; at < packed.size();) {
        const std::string_view head = packed.substr(at, 1 + kColours / 8);
        const int row = uint8_t(head[0]);
        if (head.size() != 1 + kColours / 8 || row < kFirstEffect || !IsRow(row) || effects.changes.contains(row)) return std::nullopt;
        at += head.size();
        for (int number = 0; number < kColours; ++number) {
            if (!(uint8_t(head[size_t(1 + number / 8)]) >> number % 8 & 1)) continue;
            if (number == 0 || packed.size() - at < 2) return std::nullopt;
            effects.changes[row][number] = FromGame(uint16_t(uint8_t(packed[at]) | uint8_t(packed[at + 1]) << 8));
            at += 2;
        }
    }
    return effects;
}

void ApplyFull(const std::map<int, Colour>& colours, std::span<uint8_t> set)
{
    if (set.size() < kFullSize) return;
    for (const auto& [number, colour] : colours) {
        if (number < 1 || number >= kColours) continue;
        uint8_t* const at = &set[4 * size_t(number)];
        at[0] = 0xFF, at[1] = ToFull(colour.red), at[2] = ToFull(colour.green), at[3] = ToFull(colour.blue);
    }
}

}  // namespace sf3tsoereborn::colours
