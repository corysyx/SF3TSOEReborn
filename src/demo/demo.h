// Demo mode, started by Demo.bat: a Local Match in which both fighters play a scene (scenes.h) by themselves. The rest of the game asks
// here whether it's on. Only ever in a Local Match: online, arcade and training are as always, and nothing that the player has saved is changed.
#pragma once

#include <cstdint>
#include <optional>

#include "moves/move_list.h"
#include "rules/match_rules.h"

namespace sf3tsoereborn::demo {

bool On();                                  // whether Demo.bat started the game
bool Plays(const uint8_t* base);            // and this is a Local Match
bool HasRules(const uint8_t* base);         // the same, but already while the match is being made
void Picking();                             // the character select ran a frame for a player
rules::RuleBytes Rules();                   // the switches of a scene: the arcade's, with New Moves, full gauges, four rounds and no timer
moves::Custom CustomOf(int player);         // what the fighter has from somebody else

}  // namespace sf3tsoereborn::demo
