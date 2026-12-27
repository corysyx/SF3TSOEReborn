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

using RuleBytes = std::array<uint8_t, 72>;

struct Switch {
    uint8_t byte;      // position in RuleBytes
    const char* name;  // English name, for the menu and for messages
    uint8_t def;       // arcade default
    uint8_t max;       // highest allowed value; the lowest is always 0
};

// The 48 known switches, in byte order.
std::span<const Switch> Switches();

// Arcade default rules: all 72 bytes exactly as the game holds them.
const RuleBytes& DefaultRules();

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

// The rules a text stands for, or nothing when any part of it is wrong.
std::optional<RuleBytes> FromText(std::string_view text);

}  // namespace sf3tsoereborn::rules
