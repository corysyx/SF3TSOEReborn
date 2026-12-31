#pragma once

#include <cstdint>

#include "colours/projectiles.h"

struct PPCContext;

namespace sf3tsoereborn::colours {

// Both as a fighter's colours load (colour_hook.cpp).
// Whether this player is a Ryu whose belt has a colour of its own (WithOwnBelt). The pictures are the same ones for both players.
void PrepareBelt(uint8_t* base, int player, bool own);
// What this player's projectiles look like, on either PC. Nothing in `swaps`: as normal.
void PrepareProjectiles(PPCContext& ctx, uint8_t* base, int player, int fighter, const Swaps& swaps);
// The same fighter twice, each with colours of his own for what's normally drawn in rows that both share (from kFirstShared on): these are this
// player's, only on what he throws himself. Nothing: his are in the shared rows, as always.
void PrepareOwnRows(PPCContext& ctx, uint8_t* base, int player, int fighter, const Changes& rows);
// Now and then during a fight: says in the log when the other player's colours came too late for it (colour_hook.cpp).
void SeeLateColours(const uint8_t* base);

// And the ones of the new moves, for either player's fighter: these have to be seen by both.
void PrepareNewThrown(PPCContext& ctx, uint8_t* base, int player, int fighter);
// The poses that a fighter needs for the moves he has taken from another one (redrawn.h). Making them takes a moment, so it's done before the fight.
void PrepareRedrawn(uint8_t* base, int fighter, int from);

}  // namespace sf3tsoereborn::colours
