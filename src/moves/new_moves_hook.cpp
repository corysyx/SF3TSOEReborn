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

// Reads the inputs of a fighter against his commands, each frame. The game makes only as many commands ready as it says he has, whenever
// it sets him up, and turns the rest off; so the one that we added is made ready here, as soon as it's found turned off.
REX_EXTERN(__imp__sub_8233AA40);
REX_EXTERN(sub_8233A768);  // (place): starts to read the command at kReading

REX_HOOK_RAW(sub_8233AA40)
{
    constexpr uint32_t kReader = 0x834366F8, kReading = 0x83437C2C, kReadingPlayer = 0x83437362, kState = 0x16;
    const uint32_t fighter = g_on ? Word(base, kReader) : 0;
    if (IsFighter(fighter)) {
        const int number = base[fighter + kNumber] << 8 | base[fighter + kNumber + 1], place = sf3tsoereborn::moves::NewCommand(number);
        const uint32_t state = Word(base, fighter + kInput) + kState + 2 * uint32_t(place);  // two bytes for each command
        if (place && base[state] == 0xFF && base[state + 1] == 0xFF) {
            base[state] = base[state + 1] = 0;
            base[kReadingPlayer] = base[fighter + 8], base[kReadingPlayer + 1] = base[fighter + 9];
            PutWord(base, kReading, sf3tsoereborn::moves::CommandAt(base, number, place));
            PPCContext call = ctx;  // a copy, so that the game's own call carries on untouched
            call.r3.u64 = uint32_t(place);
            sub_8233A768(call, base);
        }
    }
    __imp__sub_8233AA40(ctx, base);
}

// Fireballs. Gives something the hit that its animation asks for, by its number (negative: for the first time).
REX_EXTERN(__imp__sub_822FBF78);
// One frame of a fireball.
REX_EXTERN(__imp__sub_823AFD00);

namespace {

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }

const sf3tsoereborn::moves::Fireball* ChangedFireball(const uint8_t* base, uint32_t object)
{
    constexpr uint32_t kType = 8, kFireball = 13, kRecord = 0x330, kFighter = 0x398, kRecords = 0x820CCCF0, kRecordSize = 0x1C, kRecordCount = 243;
    if (!g_on || Half(base, object + kType) != kFireball) return nullptr;
    const uint32_t record = Word(base, object + kRecord) - kRecords;
    if (record >= kRecordSize * kRecordCount) return nullptr;
    return sf3tsoereborn::moves::FireballOf(int(Half(base, object + kFighter)), int(record / kRecordSize));
}

}  // namespace

REX_HOOK_RAW(sub_822FBF78)
{
    constexpr uint32_t kHit = 0x21C, kHurts = 0x2D2;
    const uint32_t object = ctx.r3.u32;
    const auto* fireball = ChangedFireball(base, object);
    if (const int hit = int16_t(Half(base, object + kHit)); fireball && fireball->hit && hit) PutHalf(base, object + kHit, uint32_t(hit < 0 ? -fireball->hit : fireball->hit));
    __imp__sub_822FBF78(ctx, base);
    if (fireball && Half(base, object + kHit)) PutHalf(base, object + kHurts, fireball->hurts);
}

REX_HOOK_RAW(sub_823AFD00)
{
    constexpr uint32_t kStep = 0x24, kHitsLeft = 0x9E;  // the first byte
    const uint32_t object = ctx.r3.u32;
    const bool fresh = Half(base, object + kStep) == 0;
    __imp__sub_823AFD00(ctx, base);
    if (!fresh || !Half(base, object + kStep)) return;
    if (const auto* fireball = ChangedFireball(base, object); fireball && fireball->hits) base[object + kHitsLeft] = uint8_t(fireball->hits);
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
