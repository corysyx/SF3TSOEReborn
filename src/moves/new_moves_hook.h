#pragma once

#include <cstdint>

namespace sf3tsoereborn::moves {

// As a fight is made: whether it has the new moves. The same on both PCs, as it's one of the match rules.
void UseNewMoves(uint8_t* base, bool on);
bool HasNewMoves();

}  // namespace sf3tsoereborn::moves
