#pragma once

#include <cstdint>

#include "moves/move_list.h"

namespace sf3tsoereborn::moves {

// As a fight is made: whether it has the new moves. The same on both PCs, as it's one of the match rules.
void UseNewMoves(uint8_t* base, bool on);
// Their pictures for moves of the others once more, if a fighter's own have changed since (Ryu's belt). Made already: nothing happens.
void PrepareTaken(uint8_t* base);
bool HasNewMoves(int player, uint32_t choice);  // 0 or 1, and bits of Choice (plates.h): whether he picked any of these
Custom ChosenBy(const uint8_t* base, int player);    // the version of his fighter that he plays (plates_hook.cpp)

// He's picking a fighter once more, so what he picked last is over (plates_hook.cpp).
void PicksAgain(int player);

// True while the game asks whether to show the plates for somebody who has new moves to choose (plates_hook.cpp).
bool PlatesAsk();

// Whether the next fight can have them, by the switches (rules_hook.cpp): only then is there something to choose.
bool NewMovesAllowed(const uint8_t* base);

}  // namespace sf3tsoereborn::moves
