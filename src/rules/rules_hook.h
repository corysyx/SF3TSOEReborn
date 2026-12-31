#pragma once

// What online play needs to know about the match rules. The first two functions may be called from any thread.

#include <cstdint>
#include <optional>
#include <string>

#include <rex/ppc.h>

#include "rules/match_rules.h"

namespace sf3tsoereborn::rules {

// The switches this player chose, in Settings or in a lobby: it's one set. The game keeps its own 48 with the player's options,
// and data/dip-switches.txt has our extra ones. Only from a call the game made: `ctx` and `base` are that call's. Nothing when
// nobody is signed in or the saved switches aren't valid.
std::optional<RuleBytes> SavedRules(const PPCContext& ctx, uint8_t* base);
void SaveRules(const PPCContext& ctx, uint8_t* base, const RuleBytes& rules);

// The rules for online fights from now on; nothing = arcade rules. Both PCs must set the same ones before a fight starts.
void SetOnlineRules(const std::optional<RuleBytes>& rules);
// Whether that match can have our extras: not a ranked one or a tournament, which have the arcade rules. The same on both PCs, since both have
// the host's rules. A player match with those very rules (everything normal, and without the new moves) counts as one of them.
bool ExtrasOnline();

// One of the game's own texts about the switches, in the player's language; empty when there is none.
std::u16string SwitchText(const uint8_t* base, uint32_t number);

// For the log: the custom combo that this fighter was in went over into a Super Art.
void SayEndedBySuper(const uint8_t* base, uint32_t fighter);

}  // namespace sf3tsoereborn::rules
