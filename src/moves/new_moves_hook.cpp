// The new moves (new_moves.h) in the running game. All of it happens inside the fight's own steps, on what its rollback saves, so frames
// that are played again come out the same.

#include "moves/new_moves_hook.h"

#include <array>
#include <atomic>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>

#include "moves/move_screen.h"
#include "moves/new_moves.h"
#include "moves/plates.h"

namespace {
std::atomic<bool> g_on = false;
std::array<std::atomic<uint32_t>, 2> g_chosen{};  // bits of Choice
}

bool sf3tsoereborn::moves::HasNewMoves(int player, uint32_t choice) { return g_on && (g_chosen[size_t(player & 1)] & choice) != 0; }

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

void sf3tsoereborn::moves::UseNewMoves(uint8_t*, bool) {}

#else

namespace {

std::atomic<bool> g_allowed = false;  // by the fight's switches
std::array<std::atomic<uint64_t>, 2> g_off{};     // places of commands that are taken off
std::mutex g_mutex;
std::array<int, 2> g_fighters{-1, -1};
std::vector<int> g_with;  // whose moves are in the lists

// The fight's settings can be made before the fighters are there, so this is asked again each time that a fighter is set up. It only
// does something when something is different.
void Choose(uint8_t* base)
{
    using namespace sf3tsoereborn;
    constexpr uint32_t kFighterOf = 0x83430FBC;  // one byte for each player
    const std::lock_guard lock(g_mutex);
    std::array<int, 2> fighters;
    std::array<uint32_t, 2> wanted;
    std::array<uint64_t, 2> off;
    for (int player = 0; player < 2; ++player) {
        const auto i = size_t(player);
        fighters[i] = base[kFighterOf + i];
        const auto custom = g_allowed ? moves::ChosenBy(base, player) : moves::Custom{};
        wanted[i] = custom.added;
        if (off[i] = custom.off; g_off[i] != off[i]) {
            g_off[i] = off[i];
            REXLOG_INFO("[moves] fighter {} goes without the commands {:x}", fighters[i], off[i]);
        }
    }
    const bool on = wanted[0] || wanted[1];
    if (on == g_on && fighters == g_fighters && wanted[0] == g_chosen[0] && wanted[1] == g_chosen[1]) return;
    const bool tackle = ((wanted[0] & moves::kFirstMove) && fighters[0] == moves::kSean) || ((wanted[1] & moves::kFirstMove) && fighters[1] == moves::kSean);
    std::vector<int> with;
    for (size_t i = 0; i < 2; ++i)
        if (wanted[i]) with.push_back(fighters[i]);
    const bool done = moves::SetNewMoves(base, with, tackle);
    if (!done && on) REXLOG_WARN("[moves] the game's lists aren't as expected, so there are no new moves");
    g_on = done && on;
    g_with = done ? with : std::vector<int>{};
    g_fighters = fighters;
    for (size_t i = 0; i < 2; ++i) g_chosen[i] = wanted[i];
    REXLOG_INFO("[moves] new moves: fighter {} has {}, fighter {} has {}", fighters[0], wanted[0], fighters[1], wanted[1]);
}

}  // namespace

void sf3tsoereborn::moves::UseNewMoves(uint8_t* base, bool on)
{
    g_allowed = on;
    Choose(base);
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
    if (IsFighter(ctx.r3.u32)) Choose(base);
    if (g_on) sf3tsoereborn::moves::KeepAnimations(base, g_with);
    __imp__sub_8232F210(ctx, base);
}

namespace {

// The game's own mark for a command that a fighter doesn't have, on the ones that this player took off. It's there again each time that the
// game sets him up, so here it's put back each time that his inputs are read.
void TakeOff(uint8_t* base)
{
    constexpr uint32_t kReader = 0x834366F8, kState = 0x16;
    constexpr int kPlaces = 56;
    const uint32_t fighter = Word(base, kReader);
    if (!IsFighter(fighter)) return;
    const uint64_t off = g_off[fighter != kFighters];
    if (!off) return;
    const uint32_t states = Word(base, fighter + kInput) + kState;
    for (int place = 0; place < kPlaces; ++place)
        if (off >> place & 1) base[states + 2 * uint32_t(place)] = base[states + 2 * uint32_t(place) + 1] = 0xFF;
}

}  // namespace

// Reads the inputs of a fighter against his commands, each frame. The game makes only as many commands ready as it says he has, whenever
// it sets him up, and turns the rest off; so the one that we added is made ready here, as soon as it's found turned off.
REX_EXTERN(__imp__sub_8233AA40);
REX_EXTERN(sub_8233A768);  // (place): starts to read the command at kReading

REX_HOOK_RAW(sub_8233AA40)
{
    TakeOff(base);
    constexpr uint32_t kReader = 0x834366F8, kReading = 0x83437C2C, kReadingPlayer = 0x83437362, kState = 0x16;
    const uint32_t fighter = g_on ? Word(base, kReader) : 0;
    for (int which = 0; IsFighter(fighter) && which < 4; ++which) {
        if (!sf3tsoereborn::moves::HasNewMoves(fighter != kFighters, 1u << which)) continue;
        const int number = base[fighter + kNumber] << 8 | base[fighter + kNumber + 1], place = sf3tsoereborn::moves::NewCommand(number, which);
        if (const int replaced = which == 1 ? sf3tsoereborn::moves::ReplacedCommand(number) : 0) {
            const uint32_t off = Word(base, fighter + kInput) + kState + 2 * uint32_t(replaced);
            base[off] = base[off + 1] = 0xFF;
        }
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
    constexpr uint32_t kType = 8, kFireball = 13, kRecord = 0x330, kPlayer = 0x396, kFighter = 0x398, kRecords = 0x820CCCF0, kRecordSize = 0x1C, kRecordCount = 243;
    if (Half(base, object + kType) != kFireball) return nullptr;
    const uint32_t record = Word(base, object + kRecord) - kRecords;
    if (record >= kRecordSize * kRecordCount) return nullptr;
    const int player = int(Half(base, object + kPlayer));
    const bool effect = sf3tsoereborn::moves::HasNewMoves(player, sf3tsoereborn::moves::kSecondMove), air = sf3tsoereborn::moves::HasNewMoves(player, sf3tsoereborn::moves::kFirstMove);
    return effect || air ? sf3tsoereborn::moves::FireballOf(int(Half(base, object + kFighter)), int(record / kRecordSize), effect) : nullptr;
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
    // Ken's hits, without his fire.
    if (g_on && IsFighter(object) && sf3tsoereborn::moves::InUppercut(base, object)) PutHalf(base, object + kHurts, sf3tsoereborn::moves::kPlain);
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
    if (!IsFighter(fighter) || !HasNewMoves(fighter != kFighters, kFirstMove | kAirSuper) || !InAirHadoken(base, fighter)) return false;
    const uint32_t own = Word(base, fighter + kPaths);
    PutWord(base, fighter + kPaths, AkumasPaths(base));
    sub_82465A78(ctx, base);
    PutWord(base, fighter + kPaths, own);
    return true;
}

}  // namespace

REX_HOOK_RAW(sub_82462F08)
{
    if (DidAirHadoken(ctx, base)) return;
    if (const uint32_t fighter = ctx.r3.u32; IsFighter(fighter) && sf3tsoereborn::moves::HasNewMoves(fighter != kFighters, sf3tsoereborn::moves::kSpin))
        sf3tsoereborn::moves::HoldSpin(base, fighter);
    __imp__sub_82462F08(ctx, base);
}

REX_HOOK_RAW(sub_82467A50)
{
    if (!DidAirHadoken(ctx, base)) __imp__sub_82467A50(ctx, base);
}

// One frame of one of Sean's special moves, and the game's code for a Shoryuken.
REX_EXTERN(__imp__sub_82463350);
REX_EXTERN(sub_82469AD8);

REX_HOOK_RAW(sub_82463350)
{
    const uint32_t fighter = ctx.r3.u32;
    if (!g_on || !IsFighter(fighter) || !sf3tsoereborn::moves::InUppercut(base, fighter)) return __imp__sub_82463350(ctx, base);
    const sf3tsoereborn::moves::UppercutTables kens(base, fighter);
    sub_82469AD8(ctx, base);
}

// Whether one of a fighter's Super Arts comes out now: the one on the ground or the one in the air that his gauge has. With all of them
// available it tries one after the other. Ryu's new ones come after his own, with the same gauge.
REX_EXTERN(__imp__sub_82358658);
REX_EXTERN(__imp__sub_82358718);

REX_HOOK_RAW(sub_82358658)
{
    using namespace sf3tsoereborn::moves;
    constexpr uint32_t kGauge = 0x3CC, kHeight = 0x68, kOnTheGround = 2, kInTheAir = 5, kReady = 0x0A;  // the first two of a fighter
    const uint32_t fighter = ctx.r3.u32;
    PPCContext again = ctx;
    __imp__sub_82358658(ctx, base);
    if (!g_on || int16_t(ctx.r3.u32) || !IsFighter(fighter)) return;
    const bool air = int16_t(Half(base, fighter + kHeight)) > 0;
    if (!HasNewMoves(fighter != kFighters, air ? kAirSuper : kSpin)) return;
    const int place = NewCommand(int(Half(base, fighter + kNumber)), air ? 2 : 3);
    const uint32_t gauge = Word(base, fighter + kGauge);
    if (!place || base[gauge + kReady] != 1) return;
    const uint32_t at = gauge + (air ? kInTheAir : kOnTheGround);
    const uint8_t own = std::exchange(base[at], uint8_t(place));
    __imp__sub_82358718(again, base);
    base[at] = own;
    ctx.r3 = again.r3;
}

#endif
