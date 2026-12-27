#pragma once

// The match rules: the game's 72-byte block of system direction (dip switch) settings.
// Where each byte came from: docs/online/dip-switches.md.
// No ReXGlue code in here, so tests/host can test it without the game.

#include <array>
#include <cstdint>
#include <span>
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

// Arcade default rules.
//
// WARNING: the 24 bytes that aren't switches are 0 here as a PLACEHOLDER. Their real values haven't been read from
// the game yet, and the last two are a sum. Until they have, don't copy the whole block into the game; write only the
// bytes listed in Switches().
const RuleBytes& DefaultRules();

// True when every switch is within 0 to max and every other byte is the default.
bool IsValid(const RuleBytes& r);

// CRC-32 of the block, for checking that both players have the same rules. This is not the game's own two-byte sum.
uint32_t Checksum(const RuleBytes& r);

// The switches that differ from the arcade default, in byte order.
std::vector<const Switch*> Changed(const RuleBytes& r);

}  // namespace sf3tsoereborn::rules
