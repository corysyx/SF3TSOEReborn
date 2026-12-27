#pragma once

// What online play needs to know about the match rules. Both functions may be called from any thread.

#include <cstdint>
#include <optional>

#include <rex/ppc.h>

#include "rules/match_rules.h"

namespace sf3tsoereborn::rules {

// The switches this player chose in the game's Dip Switches screen. Only from a call the game made: `ctx` and `base` are
// that call's. Nothing when nobody is signed in or the saved switches aren't valid.
std::optional<RuleBytes> SavedRules(const PPCContext& ctx, uint8_t* base);

// The rules for online fights from now on; nothing = arcade rules. Both PCs must set the same ones before a fight starts.
void SetOnlineRules(const std::optional<RuleBytes>& rules);

}  // namespace sf3tsoereborn::rules
