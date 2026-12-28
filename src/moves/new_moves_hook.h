#pragma once

#include <cstdint>

namespace sf3tsoereborn::moves {

// As a fight is made: whether it has the new moves. The same on both PCs, as it's one of the match rules.
void UseNewMoves(uint8_t* base, bool on);
bool HasNewMoves(int player);  // 0 or 1: on, and he picked his fighter with them

// Whether the next fight can have them, by the switches (rules_hook.cpp): only then is there something to choose.
bool NewMovesAllowed(const uint8_t* base);

}  // namespace sf3tsoereborn::moves
