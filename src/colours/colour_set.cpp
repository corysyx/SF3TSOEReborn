#include "colours/colour_set.h"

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

bool IsRow(int row) { return (row >= 0 && row < kOutfits) || (row >= kFirstEffect && row < kEndEffects); }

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
        if (!IsRow(outfit) || start + kColours * 2 > file.size()) continue;
        for (const auto& [number, colour] : colours) {
            if (number < 1 || number >= kColours) continue;
            const uint16_t value = ToGame(colour);
            file[start + 2 * number] = uint8_t(value);
            file[start + 2 * number + 1] = uint8_t(value >> 8);
        }
    }
}

// The fighter, a bit for each row that's there, and for each of those its colours 1 to 63 as the game's two bytes; 0: not changed.
std::string PackEffects(int fighter, const Changes& changes)
{
    std::string packed(2, '\0');
    packed[0] = char(fighter);
    for (int row = kFirstEffect; row < kEndEffects; ++row) {
        const auto found = changes.find(row);
        if (found == changes.end() || found->second.empty()) continue;
        packed[1] = char(packed[1] | 1 << (row - kFirstEffect));
        for (int number = 1; number < kColours; ++number) {
            const auto colour = found->second.find(number);
            const uint16_t value = colour == found->second.end() ? uint16_t(0) : ToGame(colour->second);
            packed += char(value & 0xFF);
            packed += char(value >> 8);
        }
    }
    return packed;
}

std::optional<EffectColours> UnpackEffects(std::string_view packed)
{
    if (packed.size() < 2) return std::nullopt;
    EffectColours effects{uint8_t(packed[0]), {}};
    const int rows = uint8_t(packed[1]);
    size_t at = 2;
    if (effects.fighter < 1 || effects.fighter >= kFighters || rows >> (kEndEffects - kFirstEffect)) return std::nullopt;
    for (int row = kFirstEffect; row < kEndEffects; ++row) {
        if (!(rows >> (row - kFirstEffect) & 1)) continue;
        if (packed.size() - at < size_t(kColours - 1) * 2) return std::nullopt;
        for (int number = 1; number < kColours; ++number, at += 2) {
            const uint16_t value = uint16_t(uint8_t(packed[at]) | uint8_t(packed[at + 1]) << 8);
            if (value & 0x8000) effects.changes[row][number] = FromGame(value);
        }
    }
    return at == packed.size() ? std::optional(std::move(effects)) : std::nullopt;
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
