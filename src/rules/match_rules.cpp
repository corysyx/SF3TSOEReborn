#include "rules/match_rules.h"

#include <algorithm>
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

    // Ours. The first two follow the ruleset picked in Create Match until they're changed.
    {kRoundTime, "Round Timer", 0, 4, "RULESET|30|60|99|NO LIMIT",
     "Seconds in a round. RULESET keeps what was picked when the match was created."},
    {kRounds, "Rounds to Win", 0, 4, "RULESET|1|2|3|4",
     "Rounds a player needs to win. RULESET keeps what was picked when the match was created."},
    {kHealth, "Health", 3, 6, "-3|-2|-1|NORMAL|+1|+2|+3", "How much both fighters can take. The life bars stay the same size."},
    {kGaugeSpeed, "S.A. Gauge Speed", 2, 3, "NO GAIN|SLOW|NORMAL|FAST", "How quickly the Super Arts Gauge fills."},
    {kGaugeLength, "S.A. Gauge Length", 2, 4, "SHORTEST|SHORT|NORMAL|LONG|LONGEST",
     "How long the Super Arts Gauge is. A shorter one fills sooner."},
    {kStocks, "S.A. Stocks", 1, 4, "-1|NORMAL|+1|+2|+3", "How many Super Arts can be stored, compared with normal."},
    {kStunPower, "Stun Damage", 2, 3, "OFF|LOW|NORMAL|HIGH", "How much each hit adds to the Stun Gauge. OFF means nobody gets stunned."},
    {kStunLength, "Stun Gauge Length", 2, 4, "SHORTEST|SHORT|NORMAL|LONG|LONGEST",
     "How much it takes to be stunned. Longer is harder to stun."},
    {kStunRecovery, "Stun Gauge Recovery", 2, 3, "OFF|SLOW|NORMAL|FAST", "How quickly the Stun Gauge goes down again."},
    {kBlockGauge, "S.A. Gauge on Block", 0, 4, "OFF|LOW|MEDIUM|HIGH|FULL",
     "How much blocking a hit adds to your Super Arts Gauge. FULL gives a whole Super Art for each hit."},
    {kCustomCombo, "Custom Combo", 0, 3, "OFF|SHORT|MEDIUM|LONG",
     "MP + MK, even out of a move that hits, uses one Super Art: for 4, 6 or 10 seconds moves cancel into each other, and shadows hit and throw too. Being hit or a Super Art ends it."},
    {kNewMoves, "New Moves", 1, 1, "OFF|ON", "Sean has a Hadoken of his own, with an EX one. Ryu and Ken can throw theirs in the air."},
};
static_assert(std::size(kSwitches) == kGameSwitches + 12);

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

RuleBytes ArcadeRules()
{
    RuleBytes rules = kDefaultRules;
    rules[kNewMoves] = 0;
    return rules;
}

std::string ValueWords(const Switch& s, uint8_t value)
{
    std::string_view words = s.values ? s.values : "";
    for (; value; --value) {
        const size_t end = words.find('|');
        if (end == words.npos) return {};
        words.remove_prefix(end + 1);
    }
    return std::string(words.substr(0, words.find('|')));
}

void ApplyRounds(const RuleBytes& r, std::span<uint8_t> settings)
{
    constexpr size_t kTime = 0x19, kNeeded = 0x1A;
    constexpr uint8_t kTimes[] = {0, 30, 60, 99, 0xFF};
    if (settings.size() != kFightSettings) return;
    if (r[kRoundTime]) settings[kTime] = kTimes[r[kRoundTime]];
    if (r[kRounds]) settings[kNeeded] = settings[kNeeded + 1] = uint8_t(r[kRounds] - 1);
}

void ApplyOptions(const RuleBytes& r, std::span<uint8_t> options)
{
    if (options.size() != kFightOptions) return;
    const auto changed = [&](Extra extra) { return r[extra] != kDefaultRules[extra]; };
    const auto both = [&](size_t at, uint8_t value) { options[at] = options[at + 1] = value; };  // the two players
    if (changed(kHealth)) both(1, r[kHealth]);                        // 0x82104040: -450 to +450
    if (changed(kStocks)) both(10, uint8_t(r[kStocks] + 1));          // 0x82104004: -2 to +8
    if (changed(kGaugeLength)) both(12, uint8_t(r[kGaugeLength] * 4));  // 0x8210401C: -8 to +8
    if (changed(kGaugeSpeed)) options[14] = r[kGaugeSpeed];           // 0x82103FD0: 0, 24, 32, 44 of 32
    if (changed(kStunLength)) both(16, r[kStunLength]);               // 0x82103FE8: -16 to +16
    if (changed(kStunPower)) options[18] = r[kStunPower];             // 0x82103FD8: 0, 24, 32, 44 of 32
    if (changed(kStunRecovery)) options[19] = r[kStunRecovery];       // 0x82103FE0: 0, 20, 32, 44 of 32
}

int BlockGauge(uint8_t value)
{
    constexpr int kAmounts[] = {0, 2, 5, 10, kFillGauge};
    return value < std::size(kAmounts) ? kAmounts[value] : 0;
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

RuleBytes ExtraPart(const RuleBytes& r)
{
    RuleBytes out = DefaultRules();
    std::copy(r.begin() + kGameBytes, r.end(), out.begin() + kGameBytes);
    return out;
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
