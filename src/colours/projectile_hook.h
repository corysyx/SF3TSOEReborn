#pragma once

#include <cstdint>

struct PPCContext;

namespace sf3tsoereborn::colours {

// As a fighter's colours load (colour_hook.cpp): gets ready what this player's projectiles look like. `fighter` 0: as normal.
void PrepareProjectiles(PPCContext& ctx, uint8_t* base, int player, int fighter);

}  // namespace sf3tsoereborn::colours
