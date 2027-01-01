// The new moves (new_moves.h) in the running game. All of it happens inside the fight's own steps, on what its rollback saves, so frames
// that are played again come out the same.

#include "moves/new_moves_hook.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>

#include "colours/projectile_hook.h"
#include "colours/redrawn.h"
#include "moves/move_screen.h"
#include "moves/new_moves.h"
#include "moves/plates.h"
#include "moves/versions.h"
#include "rules/custom_combo.h"
#include "rules/rules_hook.h"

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
std::array<sf3tsoereborn::moves::Plan, 2> g_plans;  // what's off, on another motion or somebody else's version
std::mutex g_mutex;
std::array<int, 2> g_fighters{-1, -1};
std::vector<int> g_with;  // whose moves are in the lists

void PrepareTakenBy(uint8_t* base, int fighter, const sf3tsoereborn::moves::Plan& plan)
{
    using namespace sf3tsoereborn;
    for (const auto& change : plan.changes) {
        const auto* taken = moves::TakenAt(fighter, change.place);
        if (taken && std::ranges::any_of(colours::AllRedrawn(), [&](const auto& each) { return each.fighter == fighter && each.from == taken->donor; }))
            colours::PrepareRedrawn(base, fighter, taken->donor);
    }
}

// The fight's settings can be made before the fighters are there, so this is asked again each time that a fighter is set up. It only
// does something when something is different.
void Choose(uint8_t* base)
{
    using namespace sf3tsoereborn;
    constexpr uint32_t kFighterOf = 0x83430FBC;  // one byte for each player
    const std::lock_guard lock(g_mutex);
    std::array<int, 2> fighters;
    std::array<uint32_t, 2> wanted;
    for (int player = 0; player < 2; ++player) {
        const auto i = size_t(player);
        fighters[i] = base[kFighterOf + i];
        const auto custom = g_allowed ? moves::ChosenBy(base, player) : moves::Custom{};
        wanted[i] = fighters[i] == moves::kAkuma ? 0 : custom.added & moves::kEveryMove;  // the rest is only in the plan
        if (auto plan = moves::PlanOf(fighters[i], custom); plan != g_plans[i]) {
            g_plans[i] = std::move(plan);
            for (const auto& change : g_plans[i].changes)
                if (const auto* taken = moves::TakenAt(fighters[i], change.place))
                    REXLOG_INFO("[moves] fighter {}: move {} of fighter {} at {}", fighters[i], taken->own, taken->donor, taken->place);
            PrepareTakenBy(base, fighters[i], g_plans[i]);
            for (const auto& super : g_plans[i].supers) {
                const auto* taken = moves::TakenAt(fighters[i], super.place);
                REXLOG_INFO("[moves] fighter {}: Super Art {} of fighter {} at {}, input {}{}{}", fighters[i], taken->own, taken->donor, super.place, super.input.motion, super.input.kick ? "K" : "P", taken->choice == moves::kShinSmash ? ", the new one" : "");
            }
            for (const auto& super : g_plans[i].own_supers) REXLOG_INFO("[moves] fighter {}: his own Super Art at {}, input {}{}", fighters[i], super.place, super.input.motion, super.input.kick ? "K" : "P");
            REXLOG_INFO("[moves] fighter {} goes without the commands {:x}", fighters[i], g_plans[i].off);
            for (const auto& change : g_plans[i].changes)
                REXLOG_INFO("[moves] fighter {}: move {} read at {}, input {}{}, version {}", fighters[i], change.place, change.slot, change.input.motion, change.input.kick ? "K" : "P", change.donor);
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

void sf3tsoereborn::moves::PrepareTaken(uint8_t* base)
{
    constexpr uint32_t kFighterOf = 0x83430FBC;  // as above
    const std::lock_guard lock(g_mutex);
    for (size_t i = 0; i < 2; ++i)
        if (g_fighters[i] >= 0 && g_fighters[i] == base[kFighterOf + i]) PrepareTakenBy(base, g_fighters[i], g_plans[i]);
}

void sf3tsoereborn::moves::UseNewMoves(uint8_t* base, bool on)
{
    g_allowed = on;
    Choose(base);
}

namespace {

constexpr uint32_t kFighters = 0x82F073C0, kFighterSize = 0x474;  // two of them
constexpr uint32_t kNumber = 0x39C, kInput = 0x390;               // of a fighter
bool IsFighter(uint32_t at) { return at == kFighters || at == kFighters + kFighterSize; }
sf3tsoereborn::moves::Plan PlanFor(uint32_t fighter)
{
    const std::lock_guard lock(g_mutex);
    return g_plans[fighter != kFighters];
}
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
void TakeOff(uint8_t* base, uint64_t off)
{
    constexpr uint32_t kReader = 0x834366F8, kState = 0x16;
    constexpr int kPlaces = 56;
    const uint32_t fighter = Word(base, kReader);
    if (!IsFighter(fighter)) return;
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
REX_EXTERN(sub_822F6D50);  // (object, which list, animation, step, 0): goes there

REX_HOOK_RAW(sub_8233AA40)
{
    constexpr uint32_t kReader = 0x834366F8, kReading = 0x83437C2C, kReadingPlayer = 0x83437362, kState = 0x16;
    const uint32_t reads = Word(base, kReader), fighter = g_on ? reads : 0;
    const auto plan = IsFighter(reads) ? PlanFor(reads) : sf3tsoereborn::moves::Plan{};
    const uint64_t off = plan.off;
    TakeOff(base, off);
    std::optional<sf3tsoereborn::moves::OwnInputs> inputs;
    if (!plan.changes.empty() || !plan.supers.empty() || !plan.own_supers.empty()) inputs.emplace(base, reads, plan);
    const auto start = [&](int place, uint32_t command) {
        const uint32_t state = Word(base, reads + kInput) + kState + 2 * uint32_t(place);
        base[state] = base[state + 1] = 0;
        base[kReadingPlayer] = base[reads + 8], base[kReadingPlayer + 1] = base[reads + 9];
        PutWord(base, kReading, command);
        PPCContext call = ctx;  // a copy, so that the game's own call carries on untouched
        call.r3.u64 = uint32_t(place);
        sub_8233A768(call, base);
    };
    for (int which = 0; IsFighter(fighter) && which < 4; ++which) {
        if (!sf3tsoereborn::moves::HasNewMoves(fighter != kFighters, 1u << which)) continue;
        const int number = base[fighter + kNumber] << 8 | base[fighter + kNumber + 1], place = sf3tsoereborn::moves::NewCommand(number, which);
        if (off >> place & 1) continue;  // its motion is that of a move that was taken off
        const uint32_t state = Word(base, fighter + kInput) + kState + 2 * uint32_t(place);  // two bytes for each command
        if (place && base[state] == 0xFF && base[state + 1] == 0xFF) start(place, sf3tsoereborn::moves::CommandAt(base, number, place));
    }
    if (inputs)
        for (const auto& each : inputs->ToStart()) start(each.place, each.command);
    const PPCContext before = ctx;
    __imp__sub_8233AA40(ctx, base);
    if (IsFighter(reads))
        sf3tsoereborn::moves::StepSmash(base, reads, [&](int animation, int step) {
            constexpr uint32_t kAttacks = 5;  // which of a fighter's lists of animations
            PPCContext call = before;
            call.r3.u64 = reads, call.r4.u64 = kAttacks, call.r5.u64 = uint32_t(animation), call.r6.u64 = uint32_t(step), call.r7.u64 = 0;
            sub_822F6D50(call, base);
        });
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
    sf3tsoereborn::rules::WeakenHit(base, object);
    // Ken's hits, without his fire.
    if (IsFighter(object) && ((g_on && sf3tsoereborn::moves::InUppercut(base, object)) || sf3tsoereborn::moves::DoesNotBurn(base, object))) PutHalf(base, object + kHurts, sf3tsoereborn::moves::kPlain);
}

REX_HOOK_RAW(sub_823AFD00)
{
    constexpr uint32_t kStep = 0x24, kHitsLeft = 0x9E;  // the first byte
    const uint32_t object = ctx.r3.u32;
    const bool fresh = Half(base, object + kStep) == 0;
    __imp__sub_823AFD00(ctx, base);
    if (!fresh || !Half(base, object + kStep)) return;
    if (const uint32_t thrower = Word(base, object + 0x390); IsFighter(thrower) && PlanFor(thrower).two_fireballs && sf3tsoereborn::moves::IsSecondFireball(base, object))
        sf3tsoereborn::moves::FlyFurther(base, object);
    if (const auto* fireball = ChangedFireball(base, object); fireball && fireball->hits) base[object + kHitsLeft] = uint8_t(fireball->hits);
}

// (who throws it, its record): makes a fireball. As Shin Akuma he throws two.
REX_EXTERN(__imp__sub_823B3020);

REX_HOOK_RAW(sub_823B3020)
{
    const uint32_t thrower = ctx.r3.u32, record = ctx.r4.u32 & 0xFF;
    PPCContext second = ctx;
    __imp__sub_823B3020(ctx, base);
    if (int32_t(ctx.r3.u32) >= 0) sf3tsoereborn::rules::Threw(base, thrower, record);  // in a custom combo his shadows do as well
    if (int32_t(ctx.r3.u32) < 0 || !IsFighter(thrower) || !sf3tsoereborn::moves::IsAirFireball(int(Half(base, thrower + kNumber)), record) || !PlanFor(thrower).two_fireballs) return;
    __imp__sub_823B3020(second, base);
    if (int32_t(second.r3.u32) >= 0) sf3tsoereborn::rules::ThrewAnother(base, thrower);
}

// One frame of an attack of Ryu's (0x82462F08) or Ken's (0x82467A50), by its number. The air Hadoken is Akuma's, with his paths.
REX_EXTERN(__imp__sub_82462F08);
REX_EXTERN(__imp__sub_82467A50);
REX_EXTERN(__imp__sub_824656C0);  // Akuma's
REX_EXTERN(__imp__sub_82463350);  // Sean's
REX_EXTERN(sub_82465A78);

namespace {

// While the game runs a frame of somebody else's move for a fighter, he has the other one's data.
thread_local uint32_t t_borrows = 0;

// For a frame of a move: its buttons, when it goes by them and is done with others now.
class Turned {
public:
    Turned(uint8_t* base, uint32_t fighter)
    {
        if (!IsFighter(fighter)) return;
        if (const auto plan = PlanFor(fighter); plan.turned) buttons_.emplace(base, fighter, plan);
    }

private:
    std::optional<sf3tsoereborn::moves::TurnedButtons> buttons_;
};

bool DidOthersVersion(PPCContext& ctx, uint8_t* base)
{
    using namespace sf3tsoereborn::moves;
    const uint32_t fighter = ctx.r3.u32;
    const int donor = IsFighter(fighter) ? DonorNow(base, fighter) : 0;
    if (!donor) return false;
    const Borrowed his(base, fighter, donor);
    t_borrows = fighter;
    (donor == kRyu ? __imp__sub_82462F08 : donor == kKen ? __imp__sub_82467A50 : donor == kSean ? __imp__sub_82463350 : __imp__sub_824656C0)(ctx, base);
    t_borrows = 0;
    return true;
}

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
    const Turned buttons(base, ctx.r3.u32);
    if (DidAirHadoken(ctx, base) || DidOthersVersion(ctx, base)) return;
    if (const uint32_t fighter = ctx.r3.u32; IsFighter(fighter) && sf3tsoereborn::moves::HasNewMoves(fighter != kFighters, sf3tsoereborn::moves::kSpin))
        sf3tsoereborn::moves::HoldSpin(base, fighter);
    __imp__sub_82462F08(ctx, base);
}

REX_HOOK_RAW(sub_82467A50)
{
    const Turned buttons(base, ctx.r3.u32);
    if (!DidAirHadoken(ctx, base) && !DidOthersVersion(ctx, base)) __imp__sub_82467A50(ctx, base);
}

REX_HOOK_RAW(sub_824656C0)
{
    const Turned buttons(base, ctx.r3.u32);
    if (!DidOthersVersion(ctx, base)) __imp__sub_824656C0(ctx, base);
}

// The same for the others who have a move that goes by its buttons.
#define SF3_TURNED_MOVES(name)                  \
    REX_EXTERN(__imp__##name);                  \
    REX_HOOK_RAW(name)                          \
    {                                           \
        const Turned buttons(base, ctx.r3.u32); \
        __imp__##name(ctx, base);               \
    }
SF3_TURNED_MOVES(sub_824678C0)  // Dudley
SF3_TURNED_MOVES(sub_824631F8)  // Necro
SF3_TURNED_MOVES(sub_824610F8)  // Hugo
SF3_TURNED_MOVES(sub_824618B8)  // Ibuki
SF3_TURNED_MOVES(sub_82467358)  // Urien
SF3_TURNED_MOVES(sub_82462D40)  // Chun-Li
SF3_TURNED_MOVES(sub_82463798)  // Makoto
SF3_TURNED_MOVES(sub_82466358)  // Q
SF3_TURNED_MOVES(sub_82468038)  // Twelve
#undef SF3_TURNED_MOVES

// (object): goes on in its animation. Besides the moves' own code the game does this as a hit lands and as a fighter gets up from a landing.
REX_EXTERN(__imp__sub_822F7888);
// (object): takes in the step that it's at. Two of them: the next step, and one that it jumps to.
REX_EXTERN(__imp__sub_822FB778);
REX_EXTERN(__imp__sub_822FBD60);
// (object): which sound the step makes
REX_EXTERN(__imp__sub_822FBCF0);

// (object): goes to another animation, as a button during a move asks for: a punch or a kick after the Dive Flip.
REX_EXTERN(__imp__sub_822F75D8);
// (object): the same for a hit that landed, as soon as the stop of it is over: the third one of the Shin Shoryuken.
REX_EXTERN(__imp__sub_822F77E0);

namespace {

void GoOn(PPCContext& ctx, uint8_t* base, PPCFunc* own, int (*whose)(const uint8_t*, uint32_t) = sf3tsoereborn::moves::DonorNow)
{
    using namespace sf3tsoereborn::moves;
    const uint32_t object = ctx.r3.u32;
    const int donor = IsFighter(object) && t_borrows != object ? whose(base, object) : 0;
    if (!donor) return own(ctx, base);
    const Borrowed his(base, object, donor);
    t_borrows = object;
    own(ctx, base);
    t_borrows = 0;
}

}  // namespace

REX_HOOK_RAW(sub_822F75D8) { GoOn(ctx, base, __imp__sub_822F75D8); }
REX_HOOK_RAW(sub_822F77E0) { GoOn(ctx, base, __imp__sub_822F77E0, sf3tsoereborn::moves::GoesOnAs); }  // the number is the old animation's

// (fighter): a frame of a throw. The Dive Flip becomes one as it gets hold of somebody: that's Akuma's too, and the others have none like it.
REX_EXTERN(__imp__sub_8238F418);

REX_HOOK_RAW(sub_8238F418) { GoOn(ctx, base, __imp__sub_8238F418); }

REX_HOOK_RAW(sub_822F7888)
{
    using namespace sf3tsoereborn::moves;
    const uint32_t object = ctx.r3.u32;
    if (!IsFighter(object) || t_borrows == object) return __imp__sub_822F7888(ctx, base);
    if (const int owner = AnimationOwner(base, object)) {
        const Borrowed his(base, object, owner);
        t_borrows = object;
        __imp__sub_822F7888(ctx, base);
        t_borrows = 0;
    } else if (g_on && InUppercut(base, object)) {
        const UppercutTables kens(base, object);
        __imp__sub_822F7888(ctx, base);
    } else {
        __imp__sub_822F7888(ctx, base);
    }
}

namespace {

void DrawAsHimself(uint8_t* base, uint32_t object)
{
    if (!IsFighter(object)) return;
    if (const int owner = sf3tsoereborn::moves::AnimationOwner(base, object)) sf3tsoereborn::moves::OwnDrawing(base, object, owner);
}

}  // namespace

REX_HOOK_RAW(sub_822FB778)
{
    const uint32_t object = ctx.r3.u32;
    __imp__sub_822FB778(ctx, base);
    DrawAsHimself(base, object);
}

REX_HOOK_RAW(sub_822FBD60)
{
    const uint32_t object = ctx.r3.u32;
    __imp__sub_822FBD60(ctx, base);
    DrawAsHimself(base, object);
}

REX_HOOK_RAW(sub_822FBCF0)
{
    const uint32_t object = ctx.r3.u32;
    __imp__sub_822FBCF0(ctx, base);
    if (!IsFighter(object)) return;
    if (const int owner = sf3tsoereborn::moves::AnimationOwner(base, object)) ctx.r3.u64 = sf3tsoereborn::moves::OwnVoice(base, object, owner, ctx.r3.u32);
}

// (attacker, the one who's hit): how hard it hurts, and what it does to him. Both ask who the attacker is, for his strength and for the way that
// the other one flies.
REX_EXTERN(__imp__sub_822C9868);
REX_EXTERN(__imp__sub_822CA5D0);

namespace {

class InHisName {
public:
    InHisName(uint8_t* base, uint32_t attacker) : base_(base)
    {
        constexpr uint32_t kThrower = 0x390, kKind = 6;
        const int owner = sf3tsoereborn::moves::AttackOwner(base, attacker);
        if (!owner) return;
        const uint32_t fighter = Half(base, attacker + kKind) == 1 ? attacker : Word(base, attacker + kThrower);
        if (!IsFighter(fighter)) return;
        sf3tsoereborn::moves::BringFlightPaths(base, owner);
        at_ = fighter + kNumber, own_ = Half(base, at_);
        PutHalf(base, at_, uint32_t(owner));
    }
    ~InHisName()
    {
        if (at_) PutHalf(base_, at_, own_);
    }
    InHisName(const InHisName&) = delete;
    InHisName& operator=(const InHisName&) = delete;

private:
    uint8_t* base_;
    uint32_t at_ = 0, own_ = 0;
};

}  // namespace

REX_HOOK_RAW(sub_822C9868)
{
    const InHisName owner(base, ctx.r3.u32);
    __imp__sub_822C9868(ctx, base);
}

REX_HOOK_RAW(sub_822CA5D0)
{
    const InHisName owner(base, ctx.r3.u32);
    __imp__sub_822CA5D0(ctx, base);
}

// (fighter): whether one of his special moves comes out now. If so it's begun, with the number and the line of the motion's place.
REX_EXTERN(__imp__sub_82358F90);

REX_HOOK_RAW(sub_82358F90)
{
    const uint32_t fighter = ctx.r3.u32;
    const auto plan = IsFighter(fighter) ? PlanFor(fighter) : sf3tsoereborn::moves::Plan{};
    if (plan.changes.empty()) return __imp__sub_82358F90(ctx, base);
    sf3tsoereborn::moves::Arrange(base, fighter, plan);
    __imp__sub_82358F90(ctx, base);
    if (!int16_t(ctx.r3.u32)) return;
    sf3tsoereborn::moves::Settle(base, fighter, plan);
    sf3tsoereborn::moves::KeepButtons(base, fighter, plan);
}

// One frame of one of Sean's special moves, and the game's code for a Shoryuken.
REX_EXTERN(__imp__sub_82463350);
REX_EXTERN(sub_82469AD8);

REX_HOOK_RAW(sub_82463350)
{
    const Turned buttons(base, ctx.r3.u32);
    const uint32_t fighter = ctx.r3.u32;
    if (DidOthersVersion(ctx, base)) return;
    if (!g_on || !IsFighter(fighter) || !sf3tsoereborn::moves::InUppercut(base, fighter)) return __imp__sub_82463350(ctx, base);
    const sf3tsoereborn::moves::UppercutTables kens(base, fighter);
    sub_82469AD8(ctx, base);
}

// Whether one of a fighter's Super Arts comes out now: the one on the ground or the one in the air that his gauge has. With all of them
// available it tries one after the other. Ryu's new ones come after his own, and those of somebody else before them, with the same gauge.
REX_EXTERN(__imp__sub_82358658);
REX_EXTERN(__imp__sub_82358718);

namespace {

void AskForSuper(PPCContext& ctx, uint8_t* base)
{
    using namespace sf3tsoereborn::moves;
    constexpr uint32_t kGauge = 0x3CC, kHeight = 0x68, kOnTheGround = 2, kInTheAir = 5, kReady = 0x0A;  // the first two of a fighter
    const uint32_t fighter = ctx.r3.u32;
    PPCContext again = ctx;
    if (IsFighter(fighter)) ArrangeSupers(base, fighter, PlanFor(fighter));
    if (IsFighter(fighter) && int16_t(Half(base, fighter + kHeight)) <= 0)
        for (const Plan::Super& super : PlanFor(fighter).supers) {
            LentSuper lent(base, fighter, super);
            PPCContext now = again;
            __imp__sub_82358718(now, base);
            if (!int16_t(now.r3.u32)) continue;
            lent.CameOut();
            ctx.r3 = now.r3;
            return;
        }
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

}  // namespace

REX_HOOK_RAW(sub_82358658)
{
    const uint32_t fighter = ctx.r3.u32;
    if (!IsFighter(fighter)) return AskForSuper(ctx, base);
    sf3tsoereborn::rules::SuperInCombo combo(base, fighter);  // with a stock left it can end a custom combo
    AskForSuper(ctx, base);
    if (int16_t(ctx.r3.u32) && combo.CameOut()) sf3tsoereborn::rules::SayEndedBySuper(base, fighter);
}

#endif
