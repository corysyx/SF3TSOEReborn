// The first match and the rematch have to look the same. The game loads a fighter's colours while the cursor is still on some look; another one is
// picked after that, and only the rematch loads them again. Runs colour_hook.cpp itself on made-up memory: no game files, no toolkit.
#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <vector>

#include <rex/hook.h>
#include <rex/system/kernel_state.h>

#include "check.h"
#include "colours/pick_look.h"
#include "colours/colour_screen.h"
#include "colours/colour_set.h"
#include "colours/fighters.h"
#include "colours/pack_looks.h"
#include "colours/projectile_hook.h"
#include "colours/projectiles.h"
#include "menu/red_moon.h"
#include "moves/new_moves_hook.h"
#include "online/play_online.h"

using namespace sf3tsoereborn::colours;

REX_EXTERN(sub_8230A300);
REX_EXTERN(sub_8230A170);
REX_EXTERN(sub_8222D8E8);
REX_EXTERN(sub_8232F0E0);

namespace {

constexpr uint32_t kStart = 0x83000000, kRoom = 0x1000000;
constexpr uint32_t kFighterOf = 0x83430FBC, kOutfitOf = 0x8343630C, kList = 0x83358608, kBlocks = 0x83389B60, kTable = 0x833771A0;
constexpr uint32_t kPlayersAt = 0x83A00000, kPlayerAt = 0x83A01000, kFileAt = 0x83A10000, kConnectionsAt = 0x83A20000, kSetAt = 0x83A30000;
constexpr uint32_t kSomebodyElses = 0x83F00000;
constexpr int kFileRows = 28, kEffectRow = 19;

std::vector<uint8_t> g_memory(kRoom);
uint8_t* const g_base = g_memory.data() - kStart;
rex::system::KernelState g_kernel;
bool g_shows = true;
int g_hidden = 0;
std::string g_friend;
std::array<Swaps, 2> g_swaps;
std::array<Changes, 2> g_own_rows;
Changes g_mine, g_my_sparks;
int g_taken = 0;

void Put(uint32_t at, uint32_t value) { for (int i = 0; i < 4; ++i) g_base[at + uint32_t(i)] = uint8_t(value >> (24 - 8 * i)); }
uint32_t Get(uint32_t at) { return uint32_t(g_base[at]) << 24 | uint32_t(g_base[at + 1]) << 16 | uint32_t(g_base[at + 2]) << 8 | g_base[at + 3]; }
uint32_t Player(uint32_t side) { return kPlayerAt + 0x800 * side; }

Colour OfFile(int row, int number) { return {uint8_t((row * 7 + number) % 32), uint8_t(row), uint8_t(number / 2)}; }
Colour OfSet(int outfit, int number) { return {uint8_t(31 - number / 2), uint8_t(20 + outfit), uint8_t((number * 5 + 9) % 32)}; }  // his own, or a colour pack's

void PutSet(uint32_t side, int outfit)
{
    Put(Player(side) + 0x2A8, 1);
    for (int i = 0; i < kColours; ++i) {
        const Colour c = OfSet(outfit, i);
        const uint8_t bytes[] = {0xFF, ToFull(c.red), ToFull(c.green), ToFull(c.blue)};
        std::copy_n(bytes, 4, g_base + Player(side) + 0x2AC + 4 * uint32_t(i));
    }
}
void PutOutfit(uint32_t side, int outfit) { g_base[kOutfitOf + side] = uint8_t(outfit), g_base[Player(side) + 0x3AC] = uint8_t(outfit); }

void Load(uint32_t side)
{
    const uint32_t file = kFileAt + 0x4000 * side, block = 5 + side;
    for (int row = 0; row < kFileRows; ++row)
        for (int i = 0; i < kColours; ++i) {
            const uint16_t value = ToGame(OfFile(row, i));
            const uint32_t at = file + uint32_t(2 * (row * kColours + i));
            g_base[at] = uint8_t(value), g_base[at + 1] = uint8_t(value >> 8);
        }
    Put(kBlocks + 12 * block, file), Put(kBlocks + 12 * block + 4, uint32_t(kFileRows * kColours * 2)), Put(kBlocks + 12 * block + 8, 1);  // 1: freed once it's copied
    PPCContext ctx{};
    ctx.r3.u64 = side, ctx.r4.u64 = block, ctx.r5.u64 = 1;
    sub_8230A300(ctx, g_base);
    Put(kBlocks + 12 * block, kSomebodyElses);
}

// All that a fighter is painted with: the full set as the game asks for it, and his rows of the table.
std::string Painted(uint32_t side)
{
    PPCContext ctx{};
    ctx.r4.u64 = kSetAt, ctx.r5.u64 = side;
    sub_8222D8E8(ctx, g_base);
    return std::string(reinterpret_cast<char*>(g_base + kSetAt), kFullSize) + std::string(reinterpret_cast<char*>(g_base + kTable + 0x800 * side), 0x800);
}
Colour Effect(uint32_t side, int number)
{
    const uint32_t at = kTable + 0x800 * side + 0x80 * uint32_t(kEffectRow - 15) + 2 * uint32_t(number);
    return FromGame(uint16_t(g_base[at] << 8 | g_base[at + 1]));
}
void Fight()
{
    PPCContext ctx{};
    sub_8230A170(ctx, g_base);
}

// `picks`: the outfit that both take after loading with the cursor on number 3
void Match(uint32_t own, bool shows, int fighter, bool same, int picks)
{
    g_shows = shows, g_friend.clear(), g_hidden = 0;
    const uint32_t other = own ^ 1;
    Put(0x83358554, 1), Put(0x8335E630, 1), Put(0x8335E62C, kConnectionsAt), Put(kConnectionsAt, kConnectionsAt + 0x100);
    g_base[kConnectionsAt + 0x134] = 1, Put(kConnectionsAt + 0x138, own), Put(kList, kPlayersAt);
    for (const uint32_t side : {0u, 1u}) {
        Put(kPlayersAt + 0x18 + 4 * side, Player(side)), Put(Player(side) + 4, side);
        g_base[kFighterOf + side] = uint8_t(side == own && !same ? 1 : fighter);
        PutOutfit(side, 3), PutSet(side, 3), Load(side);
    }
    // Then both pick, and what the other player made arrives after his file.
    for (const uint32_t side : {0u, 1u}) PutOutfit(side, picks), PutSet(side, picks);
    const int thrown = ThrownBy(fighter, "HADOKEN");
    g_friend = PackLook({fighter, {{kEffectRow, {{4, {1, 30, 2}}}}}, {{{thrown, 9}}, {}, {{SwapRow(thrown, 9), 90}}}, {}});
    Fight();
    const std::array first{Painted(0), Painted(1)};
    const auto swaps = g_swaps;
    CHECK(Get(kBlocks + 12 * 5) == kSomebodyElses && Get(kBlocks + 12 * 6 + 8) == 1);
    // Both are right: his pick, his effect and his projectile, or all of it original.
    const auto* const set = reinterpret_cast<const uint8_t*>(first[other].data());
    bool right = true;
    for (int i = 2; i < kColours; ++i) right &= i == kBelt || FromFull(set + 4 * i) == (shows ? OfSet(picks, i) : OfFile(picks, i));
    CHECK(right);
    CHECK(Effect(other, 4) == (shows ? Colour{1, 30, 2} : OfFile(kEffectRow, 4)));
    CHECK(Effect(own, 4) == OfFile(kEffectRow, 4));  // ours never has what the other one made, also when both are the same fighter
    CHECK(g_swaps[other].looks.size() == (shows ? 1u : 0u) && g_swaps[own].looks.empty());
    CHECK((g_hidden > 0) == !shows);  // it's said on the screen
    Load(0), Load(1), Fight();
    CHECK(first[0] == Painted(0) && first[1] == Painted(1) && swaps == g_swaps);
}

Colour InRow(uint32_t row, int number)
{
    const uint32_t at = kTable + 0x80 * row + 2 * uint32_t(number);
    return FromGame(uint16_t(g_base[at] << 8 | g_base[at + 1]));
}

// Rows that both share, and the hit sparks: whose are seen where.
void Shared(uint32_t own)
{
    constexpr int kUrien = 13, kSphere = 52;
    const uint32_t other = own ^ 1;
    Put(kConnectionsAt + 0x138, own);
    const Colour mine{31, 0, 0}, theirs{0, 31, 0}, plain{1, 2, 3};
    const Changes my_sphere{{kSphere, {{4, mine}}}}, their_sphere{{kSphere, {{4, theirs}}}};
    const auto fight = [&](int my_fighter, const Changes& my_effects, const Changes& their_effects, bool shows) {
        g_shows = shows, g_mine = my_effects, g_hidden = 0;
        g_friend = PackLook({kUrien, their_effects, {}, {{0, {{4, {0, 1, 1}}}}, {1, {{4, {0, 2, 2}}}}}});
        g_my_sparks = {{0, {{4, {9, 1, 1}}}}, {1, {{4, {9, 2, 2}}}}};
        g_base[kFighterOf + own] = uint8_t(my_fighter), g_base[kFighterOf + other] = kUrien;
        PPCContext ctx{};
        const uint16_t value = ToGame(plain);
        g_base[kTable + 0x80 * kSphere + 8] = uint8_t(value >> 8), g_base[kTable + 0x80 * kSphere + 9] = uint8_t(value);
        ctx.r5.u64 = 2, ctx.r6.u64 = 32;  // the shared colours load anew
        sub_8230A300(ctx, g_base);
        Load(0), Load(1), Fight();
        const int side = int(own), far = int(other);
        CHECK(InRow(16 * own + 7, 4) == (Colour{9, uint8_t(side + 1), uint8_t(side + 1)}));  // each side's sparks are of whoever plays it
        CHECK(InRow(16 * other + 7, 4) == (shows ? Colour{0, uint8_t(far + 1), uint8_t(far + 1)} : Colour{9, uint8_t(far + 1), uint8_t(far + 1)}));
        CHECK(InRow(16 * other + 7, 4) == InRow(16 * other + 15, 4) && (g_hidden > 0) == !shows);
    };
    // Two Uriens: each his own, whoever changed it, and the shared row is as the game has it
    fight(kUrien, my_sphere, their_sphere, true);
    CHECK(g_own_rows[own] == my_sphere && g_own_rows[other] == their_sphere && InRow(kSphere, 4) == plain);
    fight(kUrien, {}, their_sphere, true);
    CHECK(g_own_rows[own].empty() && g_own_rows[other] == their_sphere && InRow(kSphere, 4) == plain);
    fight(kUrien, my_sphere, {}, true);
    CHECK(g_own_rows[own] == my_sphere && g_own_rows[other].empty() && InRow(kSphere, 4) == plain);
    fight(kUrien, my_sphere, their_sphere, false);  // his are hidden, ours aren't
    CHECK(g_own_rows[own] == my_sphere && g_own_rows[other].empty() && InRow(kSphere, 4) == plain);
    // The same for both, or only one Urien: the shared row, as always
    fight(kUrien, my_sphere, my_sphere, true);
    CHECK(g_own_rows[own].empty() && g_own_rows[other].empty() && InRow(kSphere, 4) == mine);
    fight(1, {}, their_sphere, true);
    CHECK(g_own_rows[own].empty() && g_own_rows[other].empty() && InRow(kSphere, 4) == theirs);
    // A friend who made no sparks: this player's own for that side stay
    g_friend = PackLook({kUrien, {}, {}, {}});
    Fight();
    CHECK(InRow(16 * other + 7, 4) == (Colour{9, uint8_t(other + 1), uint8_t(other + 1)}) && g_taken > 0);
    g_mine = {}, g_my_sparks = {};
}

// Gill glows: the game paints the first 48 colours of both his rows again and again from steps of its own, and the player's colours have to be in
// every one of them. The step here has each colour of a side from the place after it, as the light runs down him, and one of the hair darker.
Colour OfGill(int row, int number)
{
    const int as = row >= kGillTurned ? OnTurnedGill(number) : number;
    return {uint8_t(as % 32), uint8_t(8 + row % kGillTurned), uint8_t(as / 2)};
}
Colour GillsStep(int row, int number)
{
    const bool side = (number >= 1 && number < 15) || (number >= 17 && number < 31);
    const Colour c = OfGill(row, side ? number + 1 : number);
    return number == 33 ? Colour{uint8_t(c.red / 2), uint8_t(c.green / 2), uint8_t(c.blue / 2)} : c;
}
void LoadGill(uint32_t side)
{
    const uint32_t file = kFileAt + 0x4000 * side, block = 5 + side;
    for (int row = 0; row < 2 * kGillTurned; ++row)
        for (int i = 0; i < kColours; ++i) {
            const uint16_t value = ToGame(OfGill(row, i));
            const uint32_t at = file + uint32_t(2 * (row * kColours + i));
            g_base[at] = uint8_t(value), g_base[at + 1] = uint8_t(value >> 8);
        }
    Put(kBlocks + 12 * block, file), Put(kBlocks + 12 * block + 4, uint32_t(kGillFile)), Put(kBlocks + 12 * block + 8, 0);
    PPCContext ctx{};
    ctx.r3.u64 = side, ctx.r4.u64 = block, ctx.r5.u64 = 1;
    sub_8230A300(ctx, g_base);
}
void Glow(uint32_t row)
{
    PPCContext ctx{};
    ctx.r5.u64 = kTable + 0x80 * row;
    sub_8232F0E0(ctx, g_base);
}
void GillGlows()
{
    Put(0x83358554, 0);  // not online: both are this PC's
    const Colour fire{1, 20, 2}, fire2{2, 21, 3}, hair{4, 6, 20}, far{9, 9, 9};
    for (const int outfit : {0, 1}) {
        g_mine = {{outfit, {{17, fire}, {18, fire2}, {33, hair}, {60, far}}}};
        for (const uint32_t side : {0u, 1u}) g_base[kFighterOf + side] = kGill, PutOutfit(side, outfit), LoadGill(side);
        g_mine = {};
        LoadGill(1);  // the second Gill is as the game has him
        for (const uint32_t row : {0u, 8u}) {
            const bool turned = row == 8;
            const int file_row = outfit + (turned ? kGillTurned : 0), first = turned ? 1 : 17;
            CHECK(InRow(row, first) == fire && InRow(row, 60) == far);  // as the file gives it, until the glow starts
            Glow(row), Glow(16 + row);
            // The light has moved on by one place, in his colours; what he didn't change is as the game painted it
            CHECK(InRow(row, first) == fire2 && InRow(row, first + 1) == GillsStep(file_row, first + 1) && InRow(row, first + 14) == GillsStep(file_row, first + 14));
            const Colour flared = InRow(row, 33);
            CHECK(flared.blue < hair.blue && flared.blue > 2 * flared.green && flared.green >= flared.red && flared != GillsStep(file_row, 33));  // his hair, darker
            CHECK(InRow(row, 34) == GillsStep(file_row, 34) && InRow(row, 60) == far);  // the glow stops at 47
            for (int i = 0; i < kGillGlows; ++i) CHECK(InRow(row, i) == GillsStep(file_row, i) || i == first || i == 33);
            for (int i = 0; i < kGillGlows; ++i) CHECK(InRow(16 + row, i) == GillsStep(file_row, i));
        }
    }
    // Another fighter in that place afterwards: nothing of Gill's is left to paint with
    g_mine = {{0, {{17, fire}}}};
    g_base[kFighterOf] = kGill, PutOutfit(0, 0), LoadGill(0);
    g_base[kFighterOf] = 2, Load(0);
    Glow(0);
    for (int i = 0; i < kGillGlows; ++i) CHECK(InRow(0, i) == GillsStep(0, i));
    g_mine = {};
}

}  // namespace

rex::system::KernelState* rex::system::kernel_state() { return &g_kernel; }
namespace sf3tsoereborn::online {
void OfferColours(std::string) {}
std::string FriendColours() { return g_friend; }
}  // namespace sf3tsoereborn::online
namespace sf3tsoereborn::moves {
void PrepareTaken(uint8_t*) { ++g_taken; }
}  // namespace sf3tsoereborn::moves
namespace sf3tsoereborn::menu {
bool RedMoonLoads() { return false; }
void MakeRed(std::span<uint8_t>) {}
}  // namespace sf3tsoereborn::menu
namespace sf3tsoereborn::colours {
Changes LoadChanges(int fighter) { return fighter == kHitSparks ? g_my_sparks : g_mine; }
ButtonSwaps LoadSwaps(int) { return {}; }
bool ShowsOther() { return g_shows; }
void SaidHidden() { ++g_hidden; }
uint32_t TableHere(uint8_t*) { return 0; }
int LookOfSlot(uint8_t*, uint32_t, int, uint32_t, int outfit) { return outfit; }
std::optional<LookWithoutPlayer> LookOfSideWithoutPlayer(uint8_t*, uint32_t) { return {}; }  // everybody here is signed in
Palette TablePalette(uint8_t*, uint32_t, int, uint32_t, int) { return {}; }
void PrepareBelt(uint8_t*, int, bool) {}
void PrepareOwnRows(PPCContext&, uint8_t*, int player, int, const Changes& rows) { g_own_rows[size_t(player)] = rows; }
void PrepareNewThrown(PPCContext&, uint8_t*, int, int) {}
void PrepareProjectiles(PPCContext&, uint8_t*, int player, int, const Swaps& swaps) { g_swaps[size_t(player)] = swaps; }
}  // namespace sf3tsoereborn::colours

// The game's own functions, as far as they matter here
REX_HOOK_RAW(__imp__sub_82221AB0) { (void)ctx, (void)base; }
REX_HOOK_RAW(__imp__sub_821E66B0) { (void)ctx, (void)base; }
REX_HOOK_RAW(__imp__sub_8230A170) { (void)ctx, (void)base; }
REX_HOOK_RAW(sub_8230B140) { (void)ctx, (void)base; }
REX_HOOK_RAW(sub_8230B1B0) { (void)ctx, (void)base; }
REX_HOOK_RAW(sub_8230B4E0) { (void)ctx, (void)base; }
REX_HOOK_RAW(sub_8230B5A0) { (void)ctx, (void)base; }
REX_HOOK_RAW(__imp__sub_8222D8E8)
{
    std::copy_n(base + Player(ctx.r5.u32) + 0x2AC, kFullSize, base + ctx.r4.u32);
    ctx.r3.u64 = 1;
}
REX_HOOK_RAW(__imp__sub_8232F0E0)  // a step of Gill's glow: 48 colours of the row, by where the row is
{
    const uint32_t at = ctx.r5.u32, side = (at - kTable) / 0x800;
    const int row = base[kOutfitOf + side] + ((at - kTable) % 0x800 ? kGillTurned : 0);
    for (int i = 0; i < kGillGlows; ++i) {
        const uint16_t value = ToGame(GillsStep(row, i));
        base[at + 2 * uint32_t(i)] = uint8_t(value >> 8), base[at + 2 * uint32_t(i) + 1] = uint8_t(value);
    }
}
REX_HOOK_RAW(__imp__sub_8230A300)  // the picked outfit twice (Gill: the second time turned around), and the effects
{
    if (uint8_t(ctx.r5.u32) != 1) return;  // the shared colours: the test puts them there itself
    const uint32_t side = ctx.r3.u32, file = Get(kBlocks + 12 * ctx.r4.u32), to = kTable + 0x800 * side;
    const auto row = [&](uint32_t from, uint32_t into) {
        for (uint32_t i = 0; i < 0x80; i += 2)
            base[to + 0x80 * into + i] = base[file + 0x80 * from + i + 1], base[to + 0x80 * into + i + 1] = base[file + 0x80 * from + i];
    };
    row(base[kOutfitOf + side], 0), row(base[kOutfitOf + side] + (base[kFighterOf + side] == kGill ? uint32_t(kGillTurned) : 0u), 8);
    for (uint32_t i = 0; i < 6; ++i) row(16 + i, 1 + i), row(16 + i, 9 + i);
}

int main()
{
    g_kernel.all = {g_base, 0x83B00000};
    for (const uint32_t own : {0u, 1u})
        for (const bool shows : {true, false})
            for (const int fighter : {2, 11, 14})
                for (const bool same : {false, true})
                    for (const int picks : {1, 3}) Match(own, shows, fighter, same, picks);
    for (const uint32_t own : {0u, 1u}) Shared(own);
    GillGlows();
    if (!g_failed) std::puts("first match OK");
    return g_failed != 0;
}
