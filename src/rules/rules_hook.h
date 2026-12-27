#pragma once

// Puts the player's chosen match rules into fights.

#include <optional>

#include "rules/match_rules.h"

namespace sf3tsoereborn::rules {

// The rules to use from the next fight on, or nothing for the game's own. Rules that aren't valid count as nothing.
// Never used in online matches or replays.
void SetRulesOverride(std::optional<RuleBytes> r);

// Reads the saved choice (match_rules_enabled, match_rules). Call once the settings files are loaded, and after
// changing either setting.
void LoadRulesFromSettings();

}  // namespace sf3tsoereborn::rules
