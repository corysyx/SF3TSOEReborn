// The new moves (new_moves.h) in the running game. All of it happens inside the fight's own steps, on what its rollback saves, so frames
// that are played again come out the same.

#include "moves/new_moves_hook.h"

#include <atomic>

#include <rex/hook.h>
#include <rex/logging.h>

#include "moves/new_moves.h"

namespace {
std::atomic<bool> g_on = false;
}

bool sf3tsoereborn::moves::HasNewMoves() { return g_on; }

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

void sf3tsoereborn::moves::UseNewMoves(uint8_t*, bool) {}

#else

void sf3tsoereborn::moves::UseNewMoves(uint8_t* base, bool on)
{
    const bool done = SetNewMoves(base, on);
    if (!done && on) REXLOG_WARN("[moves] the game's lists aren't as expected, so there are no new moves");
    if (g_on.exchange(done && on) != (done && on)) REXLOG_INFO("[moves] new moves: {}", done && on ? "on" : "off");
}

namespace {

constexpr uint32_t kFighters = 0x82F073C0, kFighterSize = 0x474;  // two of them
constexpr uint32_t kNumber = 0x39C, kInput = 0x390;               // of a fighter
bool IsFighter(uint32_t at) { return at == kFighters || at == kFighters + kFighterSize; }
uint32_t Word(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3]; }
void PutWord(uint8_t* base, uint32_t at, uint32_t value)
{
    for (uint32_t i = 0; i < 4; ++i) base[at + i] = uint8_t(value >> (24 - 8 * i));
}

}  // namespace

// (object): gives a fighter, or something that belongs to one, the addresses of his animations
REX_EXTERN(__imp__sub_8232F210);

REX_HOOK_RAW(sub_8232F210)
{
    if (g_on) sf3tsoereborn::moves::KeepAnimations(base, true);
    __imp__sub_8232F210(ctx, base);
}

// (fighter): makes his commands ready, as a round starts. The one that we added is ready after it.
REX_EXTERN(__imp__sub_8233E450);
REX_EXTERN(sub_8233A768);  // (place): starts to read the command at kReading

REX_HOOK_RAW(sub_8233E450)
{
    constexpr uint32_t kReading = 0x83437C2C, kState = 0x16;  // of an input: two bytes for each command, 0xFFFF while it isn't there
    const uint32_t fighter = ctx.r3.u32;
    const PPCContext before = ctx;
    __imp__sub_8233E450(ctx, base);
    if (!g_on || !IsFighter(fighter)) return;
    const int number = base[fighter + kNumber] << 8 | base[fighter + kNumber + 1], place = sf3tsoereborn::moves::NewCommand(number);
    if (!place) return;
    const uint32_t state = Word(base, fighter + kInput) + kState + 2 * uint32_t(place);
    base[state] = base[state + 1] = 0;
    PutWord(base, kReading, sf3tsoereborn::moves::CommandAt(base, number, place));
    PPCContext call = before;  // a copy, further down the stack, so that the game's own call carries on untouched
    call.r1.u64 = (before.r1.u32 - 0x200) & ~0xFu;
    call.r3.u64 = uint32_t(place);
    sub_8233A768(call, base);
}

// One frame of an attack of Ryu's (0x82462F08) or Ken's (0x82467A50), by its number. The air Hadoken is Akuma's, with his paths.
REX_EXTERN(__imp__sub_82462F08);
REX_EXTERN(__imp__sub_82467A50);
REX_EXTERN(sub_82465A78);

namespace {

bool DidAirHadoken(PPCContext& ctx, uint8_t* base)
{
    using namespace sf3tsoereborn::moves;
    const uint32_t fighter = ctx.r3.u32;
    if (!g_on || !InAirHadoken(base, fighter)) return false;
    const uint32_t own = Word(base, fighter + kPaths);
    PutWord(base, fighter + kPaths, AkumasPaths(base));
    sub_82465A78(ctx, base);
    PutWord(base, fighter + kPaths, own);
    return true;
}

}  // namespace

REX_HOOK_RAW(sub_82462F08)
{
    if (!DidAirHadoken(ctx, base)) __imp__sub_82462F08(ctx, base);
}

REX_HOOK_RAW(sub_82467A50)
{
    if (!DidAirHadoken(ctx, base)) __imp__sub_82467A50(ctx, base);
}

#endif
