#include "colours/pick_look.h"

namespace sf3tsoereborn::colours {
namespace {

// The two highest bits of the four that say whose the bytes are: 0x4000 is moves/plates.cpp's.
constexpr uint16_t kOwner = 0x6000, kOurs = 0x2000;

}  // namespace

bool IsPickingLook(uint16_t kept) { return (kept & kOwner) == kOurs; }
uint16_t KeepPicking(const PickingLook& now) { return uint16_t(kOurs | (now.pack & 3) << 8 | (now.column & 7) << 4 | (now.art & 3)); }
PickingLook KeptPicking(uint16_t kept) { return {kept & 3, kept >> 4 & 7, kept >> 8 & 3}; }

void MovePick(PickingLook& now, uint32_t buttons, const LooksThere& there)
{
    if (buttons & kPickLeft) now.column = (now.column + there.columns - 1) % there.columns;
    else if (buttons & kPickRight) now.column = (now.column + 1) % there.columns;
    if (!(buttons & (kPickUp | kPickDown))) return;
    do now.pack = (now.pack + (buttons & kPickDown ? 1 : kPacks - 1)) % kPacks;
    while (!there.Has(now.pack));
}

PickingLook FreeLook(PickingLook now, int taken, const LooksThere& there)
{
    if (now.Look() == taken) now.column = (now.column + 1) % there.columns;
    return now;
}

}  // namespace sf3tsoereborn::colours
