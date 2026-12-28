// The colour menu after picking a fighter: his looks in rows (the original, then each colour pack there is), one step at a time.
// Standard library only; pick_look_hook.cpp ties it to the game, pick_look_draw.cpp draws it.
#pragma once

#include <array>
#include <cstdint>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

// What the game gives for a player's controller there
inline constexpr uint32_t kPickUp = 1, kPickDown = 2, kPickLeft = 4, kPickRight = 8, kPickAttack = 0xFF0, kPickStart = 0x4000;

// The choice while it's being made. It's kept in two bytes of the game's own, the row of the Super Art, which nothing reads until the Super
// Art is picked: that way it's saved, and online wound back, with everything else. moves/plates.h has the same bytes after that.
struct PickingLook {
    int art = 0;               // the row that was there, 0 to 2
    int column = 0, pack = 0;  // the look
    int Look() const { return pack * kLooksEach + column; }
    bool operator==(const PickingLook&) const = default;
};
bool IsPickingLook(uint16_t kept);
uint16_t KeepPicking(const PickingLook& now);
PickingLook KeptPicking(uint16_t kept);

// Which looks a player can have: how many original ones, and which colour packs (bit 1 the first, bit 2 the second). The custom ones are
// always all there, also when they're empty: which are isn't known to the other PC.
struct LooksThere {
    int columns = kLooksEach;
    uint32_t packs = 0;
    bool Has(int pack) const { return pack == 0 || pack == kCustomPack || (packs >> pack & 1); }
    int Columns(int pack) const { return pack == kCustomPack ? kLooksEach : columns; }
};
void MovePick(PickingLook& now, uint32_t buttons, const LooksThere& there);
// The look itself, or when it's taken (-1: none is) the next one that's free.
PickingLook FreeLook(PickingLook now, int taken, const LooksThere& there);

// What there is to see of it, for one player, as of the last frame.
struct PickView {
    bool on = false, secret = false;  // secret: the other player, online
    int fighter = 0, look = 0, taken = -1;
    LooksThere there;
    uint32_t start = 0;  // goes up each time that somebody starts to choose
};
std::array<PickView, 2> PickViews();  // pick_look_hook.cpp

}  // namespace sf3tsoereborn::colours
