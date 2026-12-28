#pragma once

// What online play needs to know about the match rules. The first two functions may be called from any thread.

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include <rex/ppc.h>

#include "rules/match_rules.h"

namespace sf3tsoereborn::rules {

// The switches this player chose in the game's Dip Switches screen. Only from a call the game made: `ctx` and `base` are
// that call's. Nothing when nobody is signed in or the saved switches aren't valid.
std::optional<RuleBytes> SavedRules(const PPCContext& ctx, uint8_t* base);

// The rules for online fights from now on; nothing = arcade rules. Both PCs must set the same ones before a fight starts.
void SetOnlineRules(const std::optional<RuleBytes>& rules);

// One of the game's own texts about the switches, in the player's language; empty when there is none.
std::u16string SwitchText(const uint8_t* base, uint32_t number);

// For drawing: how much of each player's custom combo is left, from 1 to 0; 0 = none. Safe from any thread.
std::array<float, 2> CombosLeft();

}  // namespace sf3tsoereborn::rules
