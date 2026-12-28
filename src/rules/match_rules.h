#pragma once

// The match rules: the game's 72-byte block of system direction (dip switch) settings.
// Where each byte came from: docs/online/dip-switches.md.
// No ReXGlue code in here, so tests/host can test it without the game.

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::rules {

// The game's own 72 bytes, then one for each of our extra switches. Only the first part ever goes into the game's rule sets.
inline constexpr size_t kGameBytes = 72;
using RuleBytes = std::array<uint8_t, kGameBytes + 12>;

struct Switch {
    uint8_t byte;      // position in RuleBytes
    const char* name;  // English name, for the menu and for messages
    uint8_t def;       // arcade default
    uint8_t max;       // highest allowed value; the lowest is always 0
    // The extra ones only; the game has its own words for the others.
    const char* values = nullptr;  // in words, with "|" between them
    const char* description = nullptr;
};

// The game's 48 switches, then our extra ones; in byte order.
std::span<const Switch> Switches();
inline constexpr size_t kGameSwitches = 48;
std::string ValueWords(const Switch& s, uint8_t value);  // of an extra switch

// Settings the game has for a fight but no switch for, and two it doesn't have. What each is called, and its place in RuleBytes.
enum Extra : uint8_t {
    kRoundTime = kGameBytes, kRounds, kHealth, kGaugeSpeed, kGaugeLength, kStocks, kStunPower, kStunLength, kStunRecovery,
    kBlockGauge,  // not a setting of the game: rules_hook.cpp adds it to a block
    kCustomCombo,  // nor is this: custom_combo.h
    kNewMoves      // nor this: moves/new_moves.h
};
// Put the extra switches into the game's settings. Those at their default leave the settings alone, and so does a block of
// another size than the game's own.
inline constexpr size_t kFightSettings = 0x208;  // round timer and rounds, for 0x82306690
inline constexpr size_t kFightOptions = 0x1D;    // all the others, for 0x822D3F30. Part of the settings, but not of the same copy
void ApplyRounds(const RuleBytes& r, std::span<uint8_t> settings);
void ApplyOptions(const RuleBytes& r, std::span<uint8_t> options);

// What a blocked hit adds to the blocker's Super Arts Gauge, for each value of kBlockGauge. The game counts it like its own:
// a parry is 3 or 4, and a hard hit up to about 15. The last one fills the gauge to its next stock.
inline constexpr int kFillGauge = -1;
int BlockGauge(uint8_t value);

// Arcade default rules: the first 72 bytes exactly as the game holds them.
const RuleBytes& DefaultRules();
// The fight as it was in the arcade: the defaults, and without the new moves. For ranked matches and tournaments.
RuleBytes ArcadeRules();

// True when every switch is within 0 to max and every other byte is the default.
bool IsValid(const RuleBytes& r);

// CRC-32 of the block, for checking that both players have the same rules. This is not the game's own two-byte sum.
uint32_t Checksum(const RuleBytes& r);

// The switches that differ from the arcade default, in byte order.
std::vector<const Switch*> Changed(const RuleBytes& r);

// The changed switches for one line of the lobby: "Ground Parrying: OFF, Jump: OFF". What doesn't fit in `most` letters
// becomes "+3 more". `name` gives the game's name for the switch at a place in Switches(), and `value` its value in words.
std::u16string ToLobbyLine(const RuleBytes& r, size_t most, const std::function<std::u16string(size_t)>& name,
                           const std::function<std::u16string(size_t, uint8_t)>& value);

// Rules as text for the settings file: the changed switches as "byte=value", such as "0=0,38=3". Defaults give "".
std::string ToText(const RuleBytes& r);
// Only our extra switches; the game's own at their default.
RuleBytes ExtraPart(const RuleBytes& r);

// The rules a text stands for, or nothing when any part of it is wrong.
std::optional<RuleBytes> FromText(std::string_view text);

}  // namespace sf3tsoereborn::rules
