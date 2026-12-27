#include "rules/match_rules.h"

#include <charconv>
#include <iterator>

namespace sf3tsoereborn::rules {
namespace {

// Same order, names and defaults as the table in docs/online/dip-switches.md.
constexpr Switch kSwitches[] = {
    // byte, name, default, max
    {0, "Ground parry", 1, 1},
    {1, "Anti-air parry", 1, 1},
    {2, "Air parry", 1, 1},
    {3, "Parry input time", 1, 3},
    {4, "Red parry", 1, 1},
    {5, "Red parry input time", 1, 3},
    {7, "Guard", 1, 1},
    {8, "Absolute guard", 0, 1},
    {9, "Guard distance", 1, 3},
    {10, "Guard (chip) damage", 1, 1},
    {11, "KO while guarding", 1, 1},
    {14, "Forward dash", 1, 1},
    {15, "Back dash", 1, 1},
    {16, "Jump", 1, 1},
    {17, "High jump", 1, 1},
    {18, "Quick standing", 1, 1},
    {21, "Throw", 1, 1},
    {22, "Throw tech", 1, 1},
    {23, "Throw tech controls", 0, 1},
    {28, "Universal overhead", 1, 1},
    {29, "Universal overhead controls", 0, 1},
    {30, "Taunt", 1, 1},
    {31, "Taunt after KO", 1, 1},
    {35, "Super Arts", 1, 1},
    {36, "Special moves", 1, 1},
    {37, "EX moves", 1, 1},
    {38, "EX move energy", 2, 3},
    {42, "Target combo", 1, 1},
    {43, "Special move / Super Art cancel", 1, 1},
    {44, "Super Art cancel", 1, 1},
    {45, "High-jump cancel", 1, 1},
    {46, "High-jump cancel type", 0, 1},
    {49, "Air guard", 0, 1},
    {50, "Auto air recovery", 0, 1},
    {51, "Knockdowns from air", 0, 1},
    {52, "Extreme guard damage", 0, 1},
    {53, "Super gauge max at start", 0, 1},
    {54, "Super gauge reset each round", 0, 1},
    {56, "Ground chain combo", 0, 1},
    {57, "Air chain combo", 0, 1},
    {58, "Cancel all normal moves", 0, 1},
    {59, "High jump from all moves", 0, 1},
    {60, "Dash from all moves", 0, 1},
    {61, "Special to special cancel", 0, 1},
    {63, "All Super Arts available", 0, 1},
    {64, "Super Art to Super Art cancel", 0, 1},
    {65, "Air combo skill", 1, 3},
    {66, "Missed moves build gauge", 1, 1},
};
static_assert(std::size(kSwitches) == 48);

constexpr RuleBytes MakeDefaultRules()
{
    // The game's own block at 0x820FF828. The bytes that aren't switches, and the sum, are never read by a fight.
    RuleBytes r{1, 1, 1, 1, 1, 1, 1,  1, 0, 1, 1, 1, 1, 1,  1, 1, 1, 1, 1, 1, 1,  1, 1, 0, 0, 1, 1, 1,
                1, 0, 1, 1, 1, 1, 1,  1, 1, 1, 2, 0, 0, 1,  1, 1, 1, 1, 0, 1, 1,  0, 0, 0, 0, 0, 0, 0,
                0, 0, 0, 0, 0, 0, 0,  0, 0, 1, 1, 0, 0, 0,  0, 0};
    for (const Switch& s : kSwitches)
        r[s.byte] = s.def;
    return r;
}

constexpr RuleBytes kDefaultRules = MakeDefaultRules();

}  // namespace

std::span<const Switch> Switches()
{
    return kSwitches;
}

const RuleBytes& DefaultRules()
{
    return kDefaultRules;
}

bool IsValid(const RuleBytes& r)
{
    // Put every in-range switch back to its default. Anything still different is a value that isn't allowed.
    RuleBytes rest = r;
    for (const Switch& s : kSwitches) {
        if (r[s.byte] <= s.max)
            rest[s.byte] = s.def;
        else
            return false;
    }
    return rest == kDefaultRules;
}

uint32_t Checksum(const RuleBytes& r)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (uint8_t byte : r) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0u);
    }
    return ~crc;
}

std::vector<const Switch*> Changed(const RuleBytes& r)
{
    std::vector<const Switch*> changed;
    for (const Switch& s : kSwitches) {
        if (r[s.byte] != s.def)
            changed.push_back(&s);
    }
    return changed;
}

std::u16string ToLobbyLine(const RuleBytes& r, size_t most, const std::function<std::u16string(size_t)>& name,
                           const std::function<std::u16string(size_t, uint8_t)>& value)
{
    const auto all = Switches();
    std::vector<std::u16string> parts;
    for (size_t i = 0; i < all.size(); ++i) {
        const uint8_t v = r[all[i].byte];
        if (v != all[i].def) parts.push_back(name(i) + u": " + value(i, v));
    }
    const auto more = [](size_t count) {
        std::u16string text = u" +";
        for (const char c : std::to_string(count)) text += char16_t(c);
        return text + u" more";
    };
    std::u16string line;
    for (size_t i = 0; i < parts.size(); ++i) {
        const std::u16string next = (i ? u", " : u"") + parts[i];
        const size_t left = parts.size() - i - 1;
        // The first one always goes in; a later one only when the "+ more" after it fits as well.
        if (i && line.size() + next.size() + (left ? more(left).size() : 0) > most) return line + more(left + 1);
        line += next;
    }
    return line;
}

std::string ToText(const RuleBytes& r)
{
    std::string text;
    for (const Switch* s : Changed(r)) {
        if (!text.empty())
            text += ',';
        text += std::to_string(s->byte) + '=' + std::to_string(r[s->byte]);
    }
    return text;
}

std::optional<RuleBytes> FromText(std::string_view text)
{
    RuleBytes r = kDefaultRules;
    const char* at = text.data();
    const char* const end = at + text.size();
    while (at != end) {
        unsigned byte = 0, value = 0;
        auto read = std::from_chars(at, end, byte);
        if (read.ec != std::errc{} || read.ptr == end || *read.ptr != '=')
            return std::nullopt;
        read = std::from_chars(read.ptr + 1, end, value);
        if (read.ec != std::errc{} || byte >= r.size() || value > 255)
            return std::nullopt;
        r[byte] = static_cast<uint8_t>(value);
        at = read.ptr;
        if (at != end && (*at != ',' || ++at == end))
            return std::nullopt;
    }
    if (!IsValid(r))
        return std::nullopt;
    return r;
}

}  // namespace sf3tsoereborn::rules
