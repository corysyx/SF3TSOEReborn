// Choosing one of a fighter's looks right after he's picked, before the Super Art. Picking goes in steps for each player (0x83436520): 2 a
// fighter, 3 waiting, 4 a Super Art, 5 ready. While the menu is there step 4 isn't run, so the game waits for it as it does for a Super Art.
// Where no Super Art is picked ("All Super Arts", "Super Arts" off, Gill) the game doesn't wait for step 4 at all: the plates have a count of
// their own that says he's done. plates_hook.cpp holds that one back for as long as LookIsToCome() says so.
// Every PC in an online match goes through the same steps with the same buttons, so nothing here may go by what only one of them knows.
// It also winds frames back and plays them again, up to a dozen at a time and many times a second. What the game saves for that comes back by
// itself; the players themselves (0x83358608) and everything of ours don't.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <algorithm>
#include <array>
#include <chrono>
#include <mutex>
#include <optional>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

#include "colours/colour_screen.h"
#include "colours/fighters.h"
#include "colours/pack_looks.h"
#include "colours/pick_look.h"
#include "demo/demo.h"
#include "menu/music_rewind_hook.h"
#include "moves/new_moves_hook.h"
#include "online/play_online.h"

REX_EXTERN(__imp__sub_822DC5C0);  // one frame of picking, for the player in kPlayerNow
REX_EXTERN(sub_8222A5F8);         // the list of players
REX_EXTERN(sub_8222B5B0);         // (list, number) who's signed in with that number
REX_EXTERN(sub_82494A18);         // whether this is an online match
REX_EXTERN(sub_82219EF8);         // (player, fighter) fills in his full set of colours when he's on this PC, and sends it
REX_EXTERN(sub_82221AB0);         // (player, fighter) the same, offline
REX_EXTERN(sub_822AAF50);         // (sound, 8 bytes) whether it can be played
REX_EXTERN(sub_822AA2A0);         // (8 bytes, 0) plays it
REX_EXTERN(sub_821E66B0);         // (all the full sets, fighter, colour pack or 0, outfit, 64 colours out) a full set; colour_hook.cpp puts ours in

namespace {

using namespace sf3tsoereborn::colours;
using Clock = std::chrono::steady_clock;

constexpr uint32_t kPlayerNow = 0x83430F58, kStepOf = 0x83436520, kRowOf = 0x834357FC, kFighterOf = 0x83430FBC, kOutfitOf = 0x8343630C, kPickedOf = 0x834310A0,
                   kTimeIsUp = 0x83431011, kPlayed = 0x8343594E, kHumanOf = 0x82F073C3, kEachFighter = 0x474, kList = 0x83358608, kLeaving = 0x83435DA0, kMode = 0x83435412;
constexpr std::array<uint32_t, 2> kPads{0x8343FDDC, 0x834404D0}, kPadsBefore{0x83437C32, 0x8343FDC8};
constexpr uint8_t kPicksFighter = 2, kPicksArt = 4;
constexpr uint32_t kTheirs = 0x18, kSide = 0x04, kUser = 0x28, kPackOf = 0x294, kOutfit = 0x3AC, kTableOf = 0x2E6B10;  // of a player
constexpr uint32_t kMoveSound = 0x60, kTakeSound = 0x62;

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }
uint32_t Read(uint8_t* base, uint32_t at)
{
    const uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(base, at);
    return uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
}

std::array<int, 2> g_chose{-1, -1};  // the look that each took last; only the game's own thread uses it. It goes by the steps above, too
// The look of a side that nobody is signed in for: player 2 in training, who is picked with player 1's controller. The game keeps a pack's
// colours with the player who's signed in, so for him they're kept here. Only the game's own thread uses it.
std::array<std::optional<LookWithoutPlayer>, 2> g_without_player;
std::array<uint8_t, 2> g_without_player_mode{};  // and the mode that it was picked in: not for whoever stands there in another one
std::mutex g_mutex;
std::array<PickView, 2> g_views;
std::array<Clock::time_point, 2> g_seen;

LooksThere LooksFor(const uint8_t* base, uint32_t player)
{
    const int fighter = base[kFighterOf + player];
    LooksThere there{LooksOf(fighter), 0};
    if (fighter == kGill) return there;
    if (const auto own = OwnPlayer(base)) {
        // As both said when they connected
        const auto packs = sf3tsoereborn::online::SharedPacks();
        there.packs = !packs ? 0 : *own == player ? packs->ours : packs->theirs;
    } else {
        there.packs = PacksHere();
    }
    return there;
}

// The look that the other one has when both are the same fighter: nobody can tell two alike apart.
int TakenBy(const uint8_t* base, uint32_t other)
{
    if (base[kFighterOf + other] != base[kFighterOf + (other ^ 1)] || Half(base, kPickedOf + 2 * other) < 0x8000 ||
        IsPickingLook(uint16_t(Half(base, kRowOf + 2 * other))))
        return -1;
    return g_chose[other] >= 0 ? g_chose[other] : base[kOutfitOf + other];
}

uint32_t PlayerOn(uint8_t* base, uint32_t side)
{
    const uint32_t list = Read(base, kList);
    for (uint32_t place = 0; list && place < 8; ++place)
        if (const uint32_t player = Read(base, list + kTheirs + 4 * place); player && Read(base, player + kSide) == side) return player;
    return 0;
}

void Sound(const PPCContext& ctx, uint8_t* base, uint32_t sound)
{
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x100;  // room of our own below what the game's function has
    const uint32_t bytes = call.r1.u32 + 0x80;
    call.r3.u64 = sound, call.r4.u64 = bytes;
    sub_822AAF50(call, base);
    if (call.r3.u32 & 0xFFFF) return;
    call.r1.u64 = ctx.r1.u32 - 0x100;
    call.r3.u64 = bytes, call.r4.u64 = 0;
    sub_822AA2A0(call, base);
}

void Start(uint8_t* base, uint32_t player, uint32_t row_at)
{
    const auto there = LooksFor(base, player);
    const uint32_t row = Half(base, row_at);
    PickingLook now{row <= 2 ? int(row) : 0, std::min(int(base[kOutfitOf + player]), there.columns - 1), 0};
    if (!OwnPlayer(base)) {  // offline: in the pack that the player has set in the game's own menu
        const uint32_t fighter = base[kFighterOf + player], who = PlayerOn(base, player);
        const uint32_t slot = who ? *rex::memory::GuestPtr<uint8_t*>(base, who + kPackOf + fighter) : 0;
        const auto pack = PackOfSlot(base, TableHere(base), int(fighter), slot);
        if (pack && there.Has(*pack)) now.pack = *pack;
    }
    g_chose[player] = -1;
    PutHalf(base, row_at, KeepPicking(FreeLook(now, TakenBy(base, player ^ 1), there)));
}

// When a fighter is picked, the game gives him another outfit if the other player has the same fighter in that one already (0x822217C8). It asks
// the other player himself for his outfit, where Take has put the look's. Played again, a frame before that look was taken would find it there
// already: this PC then gave another outfit than the other PC, and the menu started in another place. So he gets the outfit of this frame back.
void OutfitOfThisFrame(uint8_t* base, uint32_t player)
{
    constexpr uint8_t kSecondSet = 7;  // the outfits of the game's second set are counted from here (0x82327D78)
    if (!OwnPlayer(base) || !Half(base, kPickedOf + 2 * player)) return;
    const uint32_t who = PlayerOn(base, player);
    const uint8_t outfit = base[kOutfitOf + player];
    if (who) *rex::memory::GuestPtr<uint8_t*>(base, who + kOutfit) = outfit >= kSecondSet ? uint8_t(outfit - kSecondSet) : outfit;
}

// A pack's or a custom look's full set for a side without a player, from the game's own function as it makes a player's. Never into anybody's
// settings: the player who is signed in keeps his own.
void TakeWithoutPlayer(const PPCContext& ctx, uint8_t* base, uint32_t player, const PickingLook& now, uint8_t outfit)
{
    const uint32_t fighter = base[kFighterOf + player], table = TableHere(base);
    std::optional<LookWithoutPlayer>& kept = g_without_player[player];
    kept.reset();
    g_without_player_mode[player] = base[kMode];
    const auto slot = now.pack == kCustomPack ? std::optional(kCustomSlot + uint32_t(now.column)) : SlotOfPack(base, table, int(fighter), now.pack);
    if (now.pack != 0 && table && slot) {
        PPCContext call = ctx;
        call.r1.u64 = ctx.r1.u32 - 0x300;  // room of our own below what the game's function has, and below the sounds'
        const uint32_t set = call.r1.u32 + 0x100;
        call.r3.u64 = table, call.r4.u64 = fighter, call.r5.u64 = *slot, call.r6.u64 = outfit, call.r7.u64 = set;
        sub_821E66B0(call, base);
        kept.emplace(LookWithoutPlayer{int(fighter), int(outfit), now.Look(), {}});
        std::copy_n(rex::memory::GuestPtr<const uint8_t*>(base, set), kept->set.size(), kept->set.begin());
    } else if (now.pack == 0) {
        kept.emplace(LookWithoutPlayer{int(fighter), int(outfit), now.Look(), {}});  // an original one: the outfit says it all
    }
    REXLOG_INFO("[colours] player {}, who isn't signed in, chose {} of fighter {}{}", player + 1, LookName(int(fighter), now.Look()), fighter,
                kept ? "" : "; that pack isn't on this PC, so it's the original one");
}

// The game keeps the look as the outfit, and the pack for each fighter as the player's setting. That one is only lent: the setting stays his.
void Take(const PPCContext& ctx, uint8_t* base, uint32_t player, const PickingLook& now)
{
    const uint32_t fighter = base[kFighterOf + player], who = PlayerOn(base, player);
    const auto outfit = uint8_t(OutfitOf(int(fighter), now.Look()));
    base[kOutfitOf + player] = outfit;
    g_chose[player] = now.Look();
    if (!who) return TakeWithoutPlayer(ctx, base, player, now, outfit);
    g_without_player[player].reset();
    *rex::memory::GuestPtr<uint8_t*>(base, who + kOutfit) = outfit;

    PPCContext call = ctx;
    const auto again = [&] { call.r1.u64 = ctx.r1.u32 - 0x100; };
    again();
    sub_8222A5F8(call, base);
    const uint32_t list = call.r3.u32, number = Read(base, who + kUser);
    again();
    call.r3.u64 = list, call.r4.u64 = number;
    sub_8222B5B0(call, base);
    const uint32_t user = call.r3.u32, table = user ? Read(base, user + kTableOf) : TableHere(base);
    const auto slot = now.pack == kCustomPack ? std::optional(kCustomSlot + uint32_t(now.column)) : SlotOfPack(base, table, int(fighter), now.pack);
    uint8_t* const setting = rex::memory::GuestPtr<uint8_t*>(base, who + kPackOf + fighter);
    const uint8_t was = *setting;
    *setting = uint8_t(slot.value_or(0));
    again();
    sub_82494A18(call, base);
    const bool online = call.r3.u32 != 0;
    again();
    call.r3.u64 = who, call.r4.u64 = fighter;
    if (online) sub_82219EF8(call, base);
    else sub_82221AB0(call, base);
    *setting = was;
    REXLOG_INFO("[colours] player {} chose {} of fighter {}{}", player + 1, LookName(int(fighter), now.Look()), fighter, slot ? "" : "; that pack isn't on this PC");
}

// The screen is drawn by another thread, whenever it likes. A frame that's played again is an old one, and the frame of now follows it: shown,
// the cursor jumped back to where it was a moment ago, and a menu whose look was taken came back for an instant.
constexpr auto kGoneAfter = std::chrono::milliseconds(300);

void Show(const uint8_t* base, uint32_t player, const PickingLook& now, const LooksThere& there)
{
    if (sf3tsoereborn::menu::FramePlayedAgain()) return;
    const auto own = OwnPlayer(base);
    const int fighter = base[kFighterOf + player];
    const std::lock_guard lock(g_mutex);
    PickView& view = g_views[player];
    const bool starts = !view.on || view.fighter != fighter || Clock::now() - g_seen[player] > kGoneAfter;
    view = {true, own && *own != player, fighter, now.Look(), TakenBy(base, player ^ 1), there, view.start + starts};
    g_seen[player] = Clock::now();
}
void Hide(uint32_t player)
{
    if (sf3tsoereborn::menu::FramePlayedAgain()) return;
    const std::lock_guard lock(g_mutex);
    g_views[player].on = false;
}

}  // namespace

bool sf3tsoereborn::colours::LookIsToCome(const uint8_t* base, uint32_t player)
{
    if (player > 1 || !base[kPlayed] || !base[kHumanOf + kEachFighter * player] || !Half(base, kPickedOf + 2 * player)) return false;
    // Picked and sliding in (the menu comes at the end of that), or the menu is there
    return base[kStepOf + 4 * player] == kPicksFighter || IsPickingLook(uint16_t(Half(base, kRowOf + 2 * player)));
}

std::optional<LookWithoutPlayer> sf3tsoereborn::colours::LookOfSideWithoutPlayer(uint8_t* base, uint32_t player)
{
    // Not online, where both are signed in; not the computer's fighter, whom nobody picked a look for
    if (player > 1 || !g_without_player[player] || OwnPlayer(base) || !base[kHumanOf + kEachFighter * player] || PlayerOn(base, player)) return {};
    if (g_without_player_mode[player] != base[kMode]) return {};
    const LookWithoutPlayer& kept = *g_without_player[player];
    if (kept.fighter != base[kFighterOf + player] || kept.outfit != base[kOutfitOf + player]) return {};
    return kept;
}

std::array<PickView, 2> sf3tsoereborn::colours::PickViews()
{
    const std::lock_guard lock(g_mutex);
    auto views = g_views;
    for (size_t i = 0; i < views.size(); ++i)
        if (Clock::now() - g_seen[i] > kGoneAfter) views[i].on = false;  // the game went somewhere else
    return views;
}

REX_HOOK_RAW(sub_822DC5C0)
{
    const uint32_t player = Half(base, kPlayerNow);
    if (player > 1) return __imp__sub_822DC5C0(ctx, base);
    sf3tsoereborn::demo::Picking();
    const uint32_t step_at = kStepOf + 4 * player, row_at = kRowOf + 2 * player;
    const uint8_t step = base[step_at];
    if (step == kPicksFighter) sf3tsoereborn::moves::PicksAgain(int(player)), OutfitOfThisFrame(base, player ^ 1);
    if (step == kPicksFighter && !Half(base, kPickedOf + 2 * player)) g_without_player[player].reset();  // he picks anew
    if (!base[kPlayed] || !base[kHumanOf + kEachFighter * player] || step < kPicksFighter || !IsPickingLook(uint16_t(Half(base, row_at)))) {
        __imp__sub_822DC5C0(ctx, base);
        if (base[kPlayed] && base[kHumanOf + kEachFighter * player] && step == kPicksFighter && base[step_at] == kPicksFighter + 1) Start(base, player, row_at);
        else Hide(player);
        return;
    }

    const PPCContext before = ctx;
    if (step != kPicksArt) __imp__sub_822DC5C0(ctx, base);
    const auto there = LooksFor(base, player);
    PickingLook now = KeptPicking(uint16_t(Half(base, row_at)));
    const PickingLook was = now;
    const uint32_t pressed = Half(base, kPads[player]) & ~Half(base, kPadsBefore[player]);
    const int taken = TakenBy(base, player ^ 1);
    MovePick(now, pressed, there);
    if (now != was) Sound(before, base, kMoveSound + player);
    // The screen is on its way out (the VS part is still this screen): nothing should be left open then, so it's as when the time is up.
    const bool time_is_up = base[kTimeIsUp] != 0 || base[kLeaving] != 0;
    if (time_is_up) now = FreeLook(now, taken, there);
    if ((time_is_up || (pressed & (kPickAttack | kPickStart))) && now.Look() != taken) {
        PutHalf(base, row_at, uint32_t(now.art));
        Sound(before, base, kTakeSound + player);
        Take(before, base, player, now);
        Hide(player);
        return;
    }
    PutHalf(base, row_at, KeepPicking(now));
    Show(base, player, now, there);
}

#else

#include "colours/pick_look.h"

std::array<sf3tsoereborn::colours::PickView, 2> sf3tsoereborn::colours::PickViews() { return {}; }
bool sf3tsoereborn::colours::LookIsToCome(const uint8_t*, uint32_t) { return false; }
std::optional<sf3tsoereborn::colours::LookWithoutPlayer> sf3tsoereborn::colours::LookOfSideWithoutPlayer(uint8_t*, uint32_t) { return {}; }

#endif
