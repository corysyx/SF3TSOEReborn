// One of the two PCs. Real here: colour_hook.cpp, pick_look_hook.cpp, projectile_hook.cpp, pack_looks.cpp, play_online.cpp and the whole link.
// Made here: the game around them. It's written after the game's own code, read in a disassembly, not run; the addresses say where.
#include "pc.h"

#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <thread>
#include <vector>

#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/system/kernel_state.h>

#include "colours/colour_screen.h"
#include "colours/effects.h"
#include "colours/fighter_picture.h"
#include "colours/fighters.h"
#include "colours/pick_look.h"
#include "menu/red_moon.h"
#include "menu/stage_choice.h"
#include "moves/move_screen.h"
#include "online/live_intercept.h"
#include "online/live_player.h"
#include "online/live_socket.h"
#include "online/play_online.h"
#include "online/router.h"

using namespace two_pcs;
using namespace sf3tsoereborn;
using namespace sf3tsoereborn::colours;
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

REX_EXTERN(sub_8230A300);
REX_EXTERN(sub_8230A170);
REX_EXTERN(sub_8222D8E8);
REX_EXTERN(sub_82221AB0);
REX_EXTERN(sub_821E66B0);
REX_EXTERN(sub_822DC5C0);
REX_EXTERN(sub_822EF440);
REX_EXTERN(sub_8230B5A0);
REX_EXTERN(sub_8232F0E0);
REX_EXTERN(sub_82219EF8);

namespace sf3tsoereborn::online { extern uint16_t g_game_port, g_address_server; }

namespace {

constexpr uint32_t kStart = 0x82000000, kEnd = 0x84400000;
constexpr uint32_t kFighterOf = 0x83430FBC, kOutfitOf = 0x8343630C, kSetKept = 0x8343545C, kList = 0x83358608, kMatchOn = 0x83358554, kConnections = 0x8335E62C,
                   kBlocks = 0x83389B60, kTable = 0x833771A0, kRow = 0x80, kPlayerNow = 0x83430F58, kStepOf = 0x83436520, kArtRow = 0x834357FC, kPickedOf = 0x834310A0,
                   kPlayed = 0x8343594E, kHumanOf = 0x82F073C3, kEachFighter = 0x474, kSparks = 0x820FF1C8;
constexpr std::array<uint32_t, 2> kPads{0x8343FDDC, 0x834404D0}, kPadsBefore{0x83437C32, 0x8343FDC8};
constexpr uint32_t kTimeUp = 0x83431011, kArtWaits = 0x83435550;
constexpr uint32_t kRecords = 0x820CCCF0, kRecordSize = 0x1C, kFiles = 0x820D7038, kFileSize = 0x14, kLoaded = 0x83376200;
// Ours, in memory that the hooks don't use
constexpr uint32_t kListAt = 0x83900000, kPlayerAt = 0x83901000, kEachPlayer = 0x1000, kConnectionsAt = 0x83904000, kUserAt = 0x83A00000, kTableAt = 0x83D00000, kSetsAt = 0x83D01000,
                   kFileAt = 0x83F80000, kEachFile = 0x20000, kSetOut = 0x83FC0000, kObject = 0x83FD0000, kPicturesAt = 0x83FD1000, kStack = 0x83FE0000, kHeap = 0x84000000;
constexpr uint32_t kSide = 4, kUserOf = 0x28, kPackOf = 0x294, kHasSet = 0x2A8, kSet = 0x2AC, kOutfit = 0x3AC, kCounts = 0x3AD, kTableOf = 0x2E6B10, kUserNumber = 77;

uint8_t* g_base = nullptr;
rex::system::KernelState g_kernel;
std::filesystem::path g_folder;
int g_place = 1;
int g_side = 0;                 // ours
bool g_online = false;
bool g_slow = false;            // the game's waits between picking a fighter and his Super Art
bool g_again = false;           // the frame is played again
int g_sounds = 0, g_sets_sent = 0;
std::array<int, 2> g_cursor{};  // the fighters under them
// Of all that the game saves for winding a match back (420 places, 0x821F8128), those that the character select here uses. The players themselves,
// with their outfit, their pack and their full set, aren't among them, and nothing of ours is.
constexpr std::array<std::array<uint32_t, 2>, 14> kSaved{{{0x83436520, 8}, {0x834357FC, 4}, {0x83430FBC, 2}, {0x8343630C, 2}, {0x834310A0, 4}, {0x83431011, 1},
                                                          {0x83435550, 2}, {0x8343FDDC, 2}, {0x834404D0, 2}, {0x83437C32, 2}, {0x8343FDC8, 2}, {0x8343544C, 2},
                                                          {0x82F0153C, 2}, {0x82F073C0, 0x8E8}}};
std::array<std::vector<uint8_t>, kKeptPlaces> g_kept;
std::array<Palette, 512> g_card{};           // the rows that the graphics card was given
std::array<Palette, 2> g_strip{}, g_cache{};
SeenProjectile g_drawn;

void Put(uint32_t at, uint32_t v) { for (int i = 0; i < 4; ++i) g_base[at + uint32_t(i)] = uint8_t(v >> (24 - 8 * i)); }
uint32_t Get(uint32_t at) { return uint32_t(g_base[at]) << 24 | uint32_t(g_base[at + 1]) << 16 | uint32_t(g_base[at + 2]) << 8 | g_base[at + 3]; }
void PutHalf(uint32_t at, uint32_t v) { g_base[at] = uint8_t(v >> 8), g_base[at + 1] = uint8_t(v); }
uint32_t Half(uint32_t at) { return uint32_t(g_base[at]) << 8 | g_base[at + 1]; }

// The game's messages. They go through the link's loopback address as the game's own packets do. The game sees to it itself that they arrive, in
// order; how it does that isn't copied, only the outcome: sent again until the other side has said that it has them.
class Messages {
public:
    void Open(int place)
    {
        place_ = place;
        for (int i = 0; i < 40 && !socket_; ++i) {
            socket_ = online::OpenSocket({online::PlaceIp(place), online::kGamePort});
            if (!socket_) std::this_thread::sleep_for(milliseconds(50));
        }
        if (!socket_) std::fprintf(stderr, "PC %d: no socket for the game\n", place), std::exit(3);
    }
    void Afresh(uint8_t match) { match_ = match, sent_ = got_ = 0, waiting_.clear(); }
    void Send(std::vector<uint8_t> body)
    {
        std::vector<uint8_t> all{'G', match_, 1, ++sent_};
        all.insert(all.end(), body.begin(), body.end());
        waiting_[sent_] = {std::move(all), {}};
    }
    bool AllArrived() const { return waiting_.empty(); }
    template <class F> void Serve(F&& take)
    {
        if (!socket_) return;
        std::array<uint8_t, 1500> buffer;
        while (const auto received = online::ReceiveNow(*socket_, buffer)) {
            if (received->size < 4 || buffer[0] != 'G' || buffer[1] != match_) continue;
            if (buffer[2] == 2) {
                std::erase_if(waiting_, [&](const auto& each) { return each.first <= buffer[3]; });
            } else {
                if (buffer[3] == uint8_t(got_ + 1)) ++got_, take(std::span<const uint8_t>(buffer).subspan(4, received->size - 4));
                Give(std::array<uint8_t, 4>{'G', match_, 2, got_});
            }
        }
        for (auto& [number, each] : waiting_)
            if (Clock::now() - each.at > milliseconds(40)) Give(each.bytes), each.at = Clock::now();
    }

private:
    struct Waiting { std::vector<uint8_t> bytes; Clock::time_point at; };
    void Give(std::span<const uint8_t> bytes) { online::SendPacket(*socket_, bytes, {online::PlaceIp(online::LinkPlace(place_)), online::kGamePort}); }
    std::optional<online::NativeSocket> socket_;
    int place_ = 0;
    uint8_t match_ = 0, sent_ = 0, got_ = 0;
    std::map<uint8_t, Waiting> waiting_;
};
Messages g_messages;

uint32_t PlayerObject(int place) { return kPlayerAt + kEachPlayer * uint32_t(place); }
uint32_t PlayerOn(uint32_t side)  // 0x8222BCC0, 0x8222BD08
{
    for (int place = 0; place < 2; ++place)
        if (Get(PlayerObject(place) + kSide) == side) return PlayerObject(place);
    return 0;
}
PPCContext Call()
{
    PPCContext ctx{};
    ctx.r1.u64 = kStack;
    return ctx;
}
Palette RowOfTable(uint32_t row)
{
    Palette out;
    for (uint32_t i = 0; i < uint32_t(kColours); ++i) out[i] = FromGame(uint16_t(Half(kTable + kRow * row + 2 * i)));
    return out;
}
void Give(uint32_t row, uint32_t count)
{
    PPCContext ctx = Call();
    ctx.r3.u64 = row, ctx.r4.u64 = count;
    sub_8230B5A0(ctx, g_base);
}

// 0x8230B690: what the fighter is painted with. The full set is asked for once and kept, until 0x8343545C is cleared: by our hook as a file
// loads, and by the game (0x822105A0) as each round starts.
void Paint(uint32_t side)
{
    if (!g_base[kSetKept + side] && g_base[kFighterOf + side] != 0) {
        PPCContext ctx = Call();
        ctx.r3.u64 = kListAt, ctx.r4.u64 = kSetOut, ctx.r5.u64 = side;
        sub_8222D8E8(ctx, g_base);
        g_base[kSetKept + side] = uint8_t(ctx.r3.u32);
        if (uint8_t(ctx.r3.u32))
            for (uint32_t i = 0; i < uint32_t(kColours); ++i) g_cache[side][i] = FromFull(g_base + kSetOut + 4 * i);
    }
    g_strip[side] = g_base[kSetKept + side] ? g_cache[side] : RowOfTable(16 * side);
}

void PutFile(uint32_t at, int rows, const auto& colour)
{
    for (int row = 0; row < rows; ++row)
        for (int i = 0; i < kColours; ++i) {
            const uint16_t v = ToGame(colour(row, i));
            g_base[at + uint32_t(2 * (row * kColours + i))] = uint8_t(v), g_base[at + uint32_t(2 * (row * kColours + i) + 1)] = uint8_t(v >> 8);
        }
}

// The colours of every outfit, in the game's table: 20 fighters by 10 sets (0x821E66B0). A pack goes in the first free place, in the order they were
// opened, so on every second PC the second pack is first.
void MakeTable(int packs)
{
    uint32_t at = kSetsAt;
    const auto add = [&](int fighter, int slot, const std::string& name, const auto& colour) {
        for (int outfit = 0; outfit < kLooksEach; ++outfit)
            for (int i = 0; i < kColours; ++i) {
                const Colour c = colour(outfit, i);
                const uint8_t bytes[] = {0xFF, ToFull(c.red), ToFull(c.green), ToFull(c.blue)};
                std::copy_n(bytes, 4, g_base + at + uint32_t(256 * outfit + 4 * i));
            }
        std::copy(name.begin(), name.end(), g_base + at + 0xA04);
        Put(at + 0xA14, uint32_t(name.size())), Put(at + 0xA18, 15);
        Put(kTableAt + 4 * uint32_t(10 * fighter + slot), at);
        at += 0xB70;
    };
    for (int f = 0; f < kFighters; ++f) {
        add(f, 0, "", [f](int o, int i) { return OfFile(f, o, i); });
        if (f == kGill) continue;
        add(f, 1, "Winning", [f](int o, int i) { return OfFile(f, 7 + o % 6, i); });
        int slot = 2;
        for (int n = 0; n < 2; ++n)
            if (const int pack = g_place % 2 ? n + 1 : 2 - n; packs >> pack & 1) add(f, slot++, "DLC_CP" + std::to_string(pack), [f, pack](int o, int i) { return OfPack(f, pack, o, i); });
    }
}

void StartGame(int packs)
{
    g_base = static_cast<uint8_t*>(std::calloc(kEnd - kStart + 64, 1)) - kStart;
    g_kernel.all = {g_base, kHeap, kEnd};
    MakeTable(packs);
    Put(kList, kListAt), Put(kListAt + 8, kListAt + 0x100), Put(kListAt + 12, kListAt + 0x104), Put(kListAt + 0x100, kUserAt), Put(kUserAt + kTableOf, kTableAt);
    for (int p = 0; p < 2; ++p) {
        Put(kListAt + 0x18 + 4 * uint32_t(p), PlayerObject(p));
        Put(PlayerObject(p) + kSide, uint32_t(p)), Put(PlayerObject(p) + kUserOf, kUserNumber);
        for (int i = 0; i < kColours; ++i) PutHalf(kSparks + uint32_t(2 * (p * kColours + i)), ToGame(OfSparks(p, i)));
    }
    // Every picture file: its first number and its size; and a record for each projectile's flight
    for (uint32_t f = 0; f < 32; ++f) PutHalf(kFiles + kFileSize * f, 0x800 * f), Put(kFiles + kFileSize * f + 8, 64), Put(kFiles + kFileSize * f + 12, 16);
    const auto thrown = AllThrown();
    for (size_t i = 0; i < thrown.size(); ++i) g_base[kRecords + kRecordSize * uint32_t(i) + 8] = *thrown[i].animations.begin();
    // As the game starts: default.bin into the rows from 32 on
    constexpr int kRows = 459;
    PutFile(kFileAt, kRows, [](int row, int i) { return row < 420 ? OfShared(kFirstShared + row, i) : Colour{}; });
    Put(kBlocks + 12 * 3, kFileAt), Put(kBlocks + 12 * 3 + 4, uint32_t(kRows) * kRow);
    PPCContext ctx = Call();
    ctx.r4.u64 = 3, ctx.r5.u64 = 2, ctx.r6.u64 = uint32_t(kFirstShared);
    sub_8230A300(ctx, g_base);
}

// 0x82327D78 and 0x822217C8: the outfit by the button that picked the fighter. When the other one has picked the same fighter and that outfit already, the
// game changes ours: 0, 1 and 2 for 3, 4 and 5, and the other way round, and 6 for 0; Gill's two for each other. Then 0x82219EF8 or, offline,
// 0x82221AB0 fills in the full set.
void GamePicks(uint32_t side, uint32_t button)
{
    const uint32_t own = PlayerOn(side), other = PlayerOn(side ^ 1), fighter = g_base[kFighterOf + side];
    if (!own) {  // 0x8222D838 gives -1 for a side that nobody is signed in for: one of the original outfits by the button, and no set
        uint32_t plain = button == 0x10 ? 0 : button == 0x20 ? 1 : button == 0x40 ? 2 : button == 0x100 ? 3 : button == 0x200 ? 4 : 5;
        if (fighter == 0) plain = button == 0x10 || button == 0x20 || button == 0x40 ? 0 : 1;
        g_base[kOutfitOf + side] = uint8_t(plain);
        return;
    }
    const uint32_t slot = g_base[own + kPackOf + fighter], count = g_base[own + kCounts + 10 * fighter + slot];
    uint32_t want = button == 0x10 ? 0 : button == 0x20 ? 1 : button == 0x40 ? 2 : button == 0x100 ? 3 : button == 0x200 ? 4 : 5;
    if (fighter == 0) want = button == 0x10 || button == 0x20 || button == 0x40 ? 0 : 1;
    const bool same = other && Half(kPickedOf + 2 * (side ^ 1)) && g_base[kFighterOf + (side ^ 1)] == fighter && g_base[other + kPackOf + fighter] == slot && g_base[other + kOutfit] == want;
    if (same) want = fighter == 0 ? want ^ 1 : want == count - 1 && count % 2 ? 0 : (count / 2 + want) % (count & ~1u);
    g_base[own + kOutfit] = uint8_t(want);
    g_base[kOutfitOf + side] = uint8_t(want + (slot == 1 ? 7 : 0));  // the second set of the game's own has rows of its own
    PPCContext ctx = Call();
    ctx.r3.u64 = own, ctx.r4.u64 = fighter;
    if (g_online) {
        sub_82219EF8(ctx, g_base);
    } else {
        sub_82221AB0(ctx, g_base);
    }
}

void NewMatch(int side, int settings, int number)
{
    g_side = side, g_online = true;
    g_messages.Afresh(uint8_t(number));
    Put(kMatchOn, 1), Put(kConnections, kConnectionsAt), Put(kConnections + 4, 1), Put(kConnectionsAt, kConnectionsAt + 0x100);
    g_base[kConnectionsAt + 0x134] = 1, Put(kConnectionsAt + 0x138, uint32_t(side));
    for (uint32_t p = 0; p < 2; ++p) {  // 0x8221ED30: a player who comes in has no set, no outfit and no pack; then his settings arrive (0x82208D10)
        const uint32_t at = PlayerObject(int(p));
        Put(at + kSide, p), Put(at + kHasSet, 0), Put(at + 0x478, 0), g_base[at + kOutfit] = 0;
        for (uint32_t f = 0; f < uint32_t(kFighters); ++f) {
            g_base[at + kPackOf + f] = f ? uint8_t(settings >> (8 * p)) : 0;
            for (uint32_t s = 0; s < 10; ++s) g_base[at + kCounts + 10 * f + s] = f ? s == 1 ? 6 : 7 : 2;
        }
        g_base[kHumanOf + kEachFighter * p] = 1;
    }
    g_base[kPlayed] = 1;
}

// 0x82309928 has the fighter's file and copies its colours
void LoadFile(uint32_t side)
{
    const uint32_t file = kFileAt + kEachFile * side, block = 5 + side;
    const int fighter = g_base[kFighterOf + side], rows = fighter == kGill ? 56 : 28;
    PutFile(file, rows, [&](int row, int i) { return row < 28 ? OfFile(fighter, row, i) : OfFile(fighter, row - 28, OnTurnedGill(i)); });
    Put(kBlocks + 12 * block, file), Put(kBlocks + 12 * block + 4, uint32_t(rows) * kRow);
    Put(kBlocks + 12 * block + 8, g_place % 2);  // given back at once, or still there: both have to come out the same
    PPCContext ctx = Call();
    ctx.r3.u64 = side, ctx.r4.u64 = block, ctx.r5.u64 = 1;
    sub_8230A300(ctx, g_base);
    std::memset(g_base + file, 0xEE, size_t(rows) * kRow);  // somebody else's now
    Paint(side);
}

void Fight()
{
    PPCContext ctx = Call();
    sub_8230A170(ctx, g_base);
    for (const uint32_t side : {0u, 1u}) g_base[kSetKept + side] = 0, Paint(side);  // 0x82319510 as the round starts
}

void SwapSides()
{
    for (int p = 0; p < 2; ++p) Put(PlayerObject(p) + kSide, Get(PlayerObject(p) + kSide) ^ 1);
    for (const uint32_t at : {kFighterOf, kOutfitOf}) std::swap(g_base[at], g_base[at + 1]);
}

Seen Look()
{
    Seen seen;
    for (uint32_t side = 0; side < 2; ++side) {
        // Gill glows all through a fight: the game paints both his rows again from steps of its own, and he's drawn with those
        for (const uint32_t row : {16 * side, 16 * side + 8}) {
            if (g_base[kFighterOf + side] != kGill) break;
            PPCContext ctx = Call();
            ctx.r5.u64 = kTable + kRow * row;
            sub_8232F0E0(ctx, g_base);
            Give(row, 1);
        }
        Paint(side);
        const int fighter = seen.fighter[side] = g_base[kFighterOf + side];
        seen.outfit[side] = g_base[kOutfitOf + side];
        seen.body[side] = g_strip[side];
        const auto thrown = AllThrown();
        size_t n = 0;
        for (size_t i = 0; i < thrown.size() && n < size_t(kMostShown); ++i) {
            if (thrown[i].fighter != fighter) continue;
            std::memset(g_base + kObject, 0, 0x400);
            const uint32_t animation = *thrown[i].animations.begin();
            g_base[kObject + 1] = 1, PutHalf(kObject + 0x08, 13), PutHalf(kObject + 0x208, animation), PutHalf(kObject + 0x21A, 7), PutHalf(kObject + 0x23E, 16 * side + 3);
            Put(kObject + 0x330, kRecords + kRecordSize * uint32_t(i)), PutHalf(kObject + 0x396, side), PutHalf(kObject + 0x398, uint32_t(fighter));
            for (uint32_t f = 0; f < 32; ++f) {
                const bool there = f == uint32_t(fighter) + 1 || f == uint32_t(kSharedPictures);
                Put(kLoaded + 12 * f, there ? 0x01000000u : 0), Put(kLoaded + 12 * f + 8, there ? kPicturesAt : 0);
            }
            g_drawn = {};
            PPCContext ctx = Call();
            ctx.r3.u64 = kObject;
            sub_822EF440(ctx, g_base);
            g_drawn.animation = int(animation);
            seen.thrown[side][n++] = g_drawn;
        }
        // Urien's sphere and thunder, Oro's junk, Sean's ball. Their pictures say in each square how many rows further on the colours are, and the
        // object's row is 0: so it's the shared row, unless the hook has another one. Low byte first, as in the game's files
        size_t k = 0;
        for (const Effect& effect : EffectsOf(fighter)) {
            if (effect.row < kFirstShared || k >= size_t(kMostThings)) continue;
            constexpr uint32_t kCount = 3;
            std::memset(g_base + kPicturesAt, 0, 64);
            for (uint32_t i = 0; i < kCount; ++i) g_base[kPicturesAt + 4 * i] = uint8_t(4 * kCount + 10 * i), g_base[kPicturesAt + 4 * kCount + 10 * i] = 1;
            const uint32_t number = uint32_t(k) + 1, file = uint32_t(fighter) + 1;
            g_base[kPicturesAt + 4 * kCount + 10 * number + 6] = uint8_t(effect.row);
            std::memset(g_base + kObject, 0, 0x400);
            g_base[kObject + 1] = 1, PutHalf(kObject + 0x08, k ? 5 : 13), PutHalf(kObject + 0x208, 0xFF), PutHalf(kObject + 0x21A, 0x800 * file + number);  // a projectile, or not
            Put(kObject + 0x330, kRecords), PutHalf(kObject + 0x396, side), PutHalf(kObject + 0x398, uint32_t(fighter));
            for (uint32_t f = 0; f < 32; ++f) Put(kLoaded + 12 * f, f == file ? 0x01000000u : 0), Put(kLoaded + 12 * f + 8, f == file ? kPicturesAt : 0);
            g_drawn = {};
            PPCContext ctx = Call();
            ctx.r3.u64 = kObject;
            sub_822EF440(ctx, g_base);
            const int row = (g_drawn.row + effect.row) & 0x1FF;
            seen.things[side][k++] = {effect.row, row, g_card[size_t(row)]};
        }
    }
    std::copy_n(g_card.begin(), seen.rows.size(), seen.rows.begin());
    std::copy_n(g_card.begin() + kFirstFree, seen.free.size(), seen.free.begin());
    return seen;
}

}  // namespace

// ---- what the hooks and play_online.cpp ask the rest of the program ----

rex::system::KernelState* rex::system::kernel_state() { return &g_kernel; }
std::filesystem::path rex::filesystem::GetExecutableFolder() { return g_folder; }

namespace sf3tsoereborn::online {
bool Enabled() { return true; }
int ThisPlayer() { return g_place; }
std::string ThisPlayerName() { return "Player" + std::to_string(g_place); }
bool SeveralCopies() { return false; }
std::optional<OpenedPort> OpenRouterPort(uint16_t, uint32_t) { return std::nullopt; }
}  // namespace sf3tsoereborn::online
namespace sf3tsoereborn::menu {
bool RedMoonLoads() { return false; }
void MakeRed(std::span<uint8_t>) {}
uint64_t StagesHere() { return 0; }
}  // namespace sf3tsoereborn::menu
namespace sf3tsoereborn::demo { void Picking() {} }
namespace sf3tsoereborn::menu { bool FramePlayedAgain() { return g_again; } }
namespace sf3tsoereborn::moves {
std::string PackedCustoms() { return {}; }
void PicksAgain(int) {}
bool HasNewMoves(int, uint32_t) { return false; }
Custom ChosenBy(const uint8_t*, int) { return {}; }
}  // namespace sf3tsoereborn::moves
namespace sf3tsoereborn::colours {
Changes LoadChanges(int fighter) { return ReadChanges(g_folder, fighter); }
ButtonSwaps LoadSwaps(int fighter) { return ReadSwaps(g_folder, fighter); }
bool ShowsOther() { return !std::filesystem::exists(g_folder / "data" / "colours" / "hide-other-player.txt"); }
void SaidHidden() {}  // not in every version of colour_screen.h
std::vector<uint8_t> RyuWithOwnBelt() { return {}; }
std::filesystem::path GameFiles() { return g_folder.parent_path() / "game"; }
}  // namespace sf3tsoereborn::colours

// ---- the game's own functions ----

REX_HOOK_RAW(__imp__sub_821E66B0)
{
    const uint32_t row = ctx.r3.u32 + 40 * (ctx.r4.u32 & 0xFF), of = Get(row + 4 * (ctx.r5.u32 & 0xFF)), sets = of ? of : Get(row);
    std::copy_n(base + sets + 256 * (ctx.r6.u32 & 0xFF), 256, base + ctx.r7.u32);
}
REX_HOOK_RAW(__imp__sub_82221AB0)
{
    const uint32_t player = ctx.r3.u32, fighter = ctx.r4.u32 & 0xFF;
    PPCContext call = ctx;
    call.r3.u64 = kTableAt, call.r5.u64 = base[player + kPackOf + fighter], call.r6.u64 = base[player + kOutfit], call.r7.u64 = kStack - 0x800;
    sub_821E66B0(call, base);
    std::copy_n(base + kStack - 0x800, 256, base + player + kSet);
    Put(player + kHasSet, 1), Put(player + 0x478, 0);
}
// Only for our own player: the same, and the message "PlayerColors" (0x8220A000), which asks for the set once more
REX_HOOK_RAW(sub_82219EF8)
{
    const uint32_t player = ctx.r3.u32, fighter = ctx.r4.u32 & 0xFF;
    if (!g_online || player != PlayerObject(g_side)) return;
    PPCContext call = ctx;
    sub_82221AB0(call, base);
    call = ctx;
    call.r3.u64 = kTableAt, call.r5.u64 = base[player + kPackOf + fighter], call.r6.u64 = base[player + kOutfit], call.r7.u64 = kStack - 0x800;
    sub_821E66B0(call, base);
    std::vector<uint8_t> message{uint8_t(g_side)};
    message.insert(message.end(), base + kStack - 0x800, base + kStack - 0x700);
    g_messages.Send(std::move(message));
    ++g_sets_sent;
}
REX_HOOK_RAW(sub_8222A5F8) { ctx.r3.u64 = kListAt; }
REX_HOOK_RAW(sub_8222B5B0) { ctx.r3.u64 = kUserAt; }
REX_HOOK_RAW(sub_82494A18) { ctx.r3.u64 = g_online; }
REX_HOOK_RAW(sub_822AAF50) { ctx.r3.u64 = 0; }
REX_HOOK_RAW(sub_822AA2A0) { ++g_sounds; }
REX_HOOK_RAW(sub_8230B1B0) {}  // the brightness as it is
REX_HOOK_RAW(sub_8230B140) {}
REX_HOOK_RAW(sub_8230B4E0) { for (const uint32_t side : {0u, 1u}) Paint(side); }
REX_HOOK_RAW(sub_8230B5A0) { for (uint32_t row = ctx.r3.u32; row < ctx.r3.u32 + ctx.r4.u32 && row < g_card.size(); ++row) g_card[row] = RowOfTable(row); }
REX_HOOK_RAW(__imp__sub_8222D8E8)
{
    const uint32_t player = PlayerOn(ctx.r5.u32);
    const bool there = player && Get(player + kHasSet);
    if (there) std::copy_n(base + player + kSet, 256, base + ctx.r4.u32);
    ctx.r3.u64 = there;
}
REX_HOOK_RAW(__imp__sub_8230A170)
{
    for (uint32_t p = 0; p < 2; ++p)
        for (const uint32_t row : {16 * p + 7, 16 * p + 15}) std::copy_n(base + kSparks + kRow * p, kRow, base + kTable + kRow * row), Give(row, 1);
    for (const uint32_t side : {0u, 1u}) Paint(side);
}
// A step of Gill's glow: colours 0 to 47 of one of his rows, from the game's own. This one is the step that has them as his file does.
REX_HOOK_RAW(__imp__sub_8232F0E0)
{
    const uint32_t at = ctx.r5.u32, side = (at - kTable) / (16 * kRow);
    const bool turned = (at - kTable) % (16 * kRow) != 0;
    for (int i = 0; i < kGillGlows; ++i) {
        const uint16_t value = ToGame(OfFile(kGill, base[kOutfitOf + side], turned ? OnTurnedGill(i) : i));
        base[at + 2 * uint32_t(i)] = uint8_t(value >> 8), base[at + 2 * uint32_t(i) + 1] = uint8_t(value);
    }
}
// The rows of a file into the table: a fighter's outfit twice (Gill's second one is him turned around), his effects twice, 22 to 25 further on;
// or all of default.bin
REX_HOOK_RAW(__imp__sub_8230A300)
{
    const uint32_t side = ctx.r3.u32, block = kBlocks + 12 * ctx.r4.u32, file = Get(block);
    const auto row = [&](uint32_t from, uint32_t to) {
        for (uint32_t i = 0; i < kRow; i += 2)
            base[kTable + kRow * to + i] = base[file + kRow * from + i + 1], base[kTable + kRow * to + i + 1] = base[file + kRow * from + i];
        Give(to, 1);
    };
    if (ctx.r5.u32 == 2) {
        for (uint32_t i = 0; i < Get(block + 4) / kRow; ++i) row(i, ctx.r6.u32 + i);
        return;
    }
    for (const uint32_t to : {16 * side, 16 * side + 8}) {
        row(base[kOutfitOf + side] + (base[kFighterOf + side] == kGill && to % 16 ? uint32_t(kGillTurned) : 0u), to);
        for (uint32_t i = 0; i < 6; ++i) row(16 + i, to + 1 + i);
    }
    for (uint32_t i = 0; i < 4; ++i) row(22 + i, 502 + 4 * side + i);
}
REX_HOOK_RAW(__imp__sub_822EF440)
{
    const uint32_t at = ctx.r3.u32, picture = Half(at + 0x21A);
    const bool sized = Half(at + 0x24E) != 0;
    g_drawn = {-1, int(picture / 0x800), int(picture % 0x800), int(Half(at + 0x23E) & 0x1FF), sized ? int(Half(at + 0x250)) : -1, Get(kLoaded + 12 * (picture / 0x800) + 8) != 0};
    ctx.r3.u64 = 2;
}
// One frame of picking for one player: 2 a fighter, 3 waiting, 4 a Super Art, 5 ready. With the waits (0x822DC968, 0x822DCF90, 0x822DCD28): the
// fighter is the one under the cursor as the button goes down, or as the time runs out, and his outfit is decided then; the step goes on some
// frames later, and again once his plates have come in.
REX_HOOK_RAW(__imp__sub_822DC5C0)
{
    const uint32_t p = Half(kPlayerNow), pressed = Half(kPads[p]) & ~Half(kPadsBefore[p]);
    uint8_t& step = base[kStepOf + 4 * p];
    const uint32_t picks = step != 2 || Half(kPickedOf + 2 * p) ? 0 : base[kTimeUp] ? 0x10 : pressed & kPickAttack;
    if (picks) {
        base[kFighterOf + p] = uint8_t(g_cursor[p]);
        GamePicks(p, picks & (0 - picks));
        PutHalf(kPickedOf + 2 * p, g_slow ? 1 : 0x8000);
    } else if (step == 2 && Half(kPickedOf + 2 * p) && Half(kPickedOf + 2 * p) < 0x8000) {
        PutHalf(kPickedOf + 2 * p, Half(kPickedOf + 2 * p) + 0x2000);
    }
    if (step == 3) {
        if (base[kArtWaits + p]) --base[kArtWaits + p];
        else step = 4;
    } else if (step == 4 && (pressed & kPickAttack)) {
        step = 5;
    } else if (step == 2 && Half(kPickedOf + 2 * p) >= 0x8000) {
        step = 3, base[kArtWaits + p] = g_slow ? 3 : 0;
    }
}

// ---- the PC itself ----

std::string two_pcs::ReadText(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
Changes two_pcs::ReadChanges(const std::filesystem::path& folder, int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    auto changes = FromText(ReadText(folder / "data" / "colours" / (fighter == kHitSparks ? "hit-sparks.txt" : fighter == kLifeBars ? "life-bars.txt" : name)));
    if (changes && fighter == 2) NoSkinOnBelt(*changes);
    return changes.value_or(Changes{});
}
ButtonSwaps two_pcs::ReadSwaps(const std::filesystem::path& folder, int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    return SwapsFromText(ReadText(folder / "data" / "colours" / "projectiles" / name), fighter).value_or(ButtonSwaps{});
}

static bool WriteExactly(int pipe, const void* from, size_t size)
{
    for (const char* at = static_cast<const char*>(from); size;) {
        const ssize_t n = write(pipe, at, size);
        if (n <= 0) return false;
        at += n, size -= size_t(n);
    }
    return true;
}
bool two_pcs::ReadExactly(int pipe, void* to, size_t size)
{
    for (char* at = static_cast<char*>(to); size;) {
        const ssize_t n = read(pipe, at, size);
        if (n <= 0) return false;
        at += n, size -= size_t(n);
    }
    return true;
}
template <class T> static bool SendBoth(int pipe, const T& head, const std::string& text)
{
    const uint32_t size = uint32_t(text.size());
    return WriteExactly(pipe, &head, sizeof(head)) && WriteExactly(pipe, &size, sizeof(size)) && WriteExactly(pipe, text.data(), size);
}
bool two_pcs::SendText(int pipe, const Order& order, const std::string& text) { return SendBoth(pipe, order, text); }

void two_pcs::RunPc(int pipe, int place, const std::filesystem::path& folder, int packs, uint16_t address_server, uint16_t game_port)
{
    g_place = place, g_folder = folder;
    online::g_game_port = game_port, online::g_address_server = address_server;
    StartGame(packs);
    g_messages.Open(place);
    online::Link alone;  // for a link that says it's another version
    const auto options = [&](const Order& order) {
        online::LinkOptions out;
        out.identity = online::CopyIdentity(place);
        out.game = {online::PlaceIp(place), online::kGamePort};
        out.stand_in = {online::PlaceIp(online::LinkPlace(place)), online::kGamePort};
        out.port = 0;
        out.version = uint32_t(order.a);
        out.offer_reply_after = milliseconds(300);
        out.give_up_finding = milliseconds(700);
        if (!order.b) out.address_servers.clear();
        return out;
    };
    for (;;) {
        g_messages.Serve([](std::span<const uint8_t> body) {  // 0x822041D8
            if (body.size() != 257 || body[0] > 1) return;
            const uint32_t player = PlayerObject(body[0]);
            std::copy(body.begin() + 1, body.end(), g_base + player + kSet);
            Put(player + kHasSet, 1), Put(player + 0x478, 0);
        });
        pollfd waits{pipe, POLLIN, 0};
        if (poll(&waits, 1, 3) <= 0) continue;
        Order order;
        uint32_t size = 0;
        if (!ReadExactly(pipe, &order, sizeof(order)) || !ReadExactly(pipe, &size, sizeof(size))) break;
        std::string text(size, '\0');
        if (!ReadExactly(pipe, text.data(), size)) break;
        Answer answer;
        std::string says;
        const auto state = [&](const online::LinkStatus& status) {
            answer.state = int(status.state);
            says = status.message + "\n" + status.code + "\n" + status.reply_code;
        };
        using What = Order::What;
        switch (order.what) {
        case What::kHost: online::HostOnline(); break;
        case What::kJoin: says = online::JoinOnline(text).value_or(""); break;
        case What::kReply: says = online::EnterOnlineReply(text).value_or(""); break;
        case What::kLeave: online::StopOnline(milliseconds(1500)), alone.Stop(milliseconds(1500)); break;
        case What::kState: state(online::OnlineStatus()); break;
        case What::kHostAs: alone.Host(options(order)); break;
        case What::kJoinAs: says = alone.Join(text, options(order)).value_or(""); break;
        case What::kReplyAs: says = alone.EnterReply(text).value_or(""); break;
        case What::kStateAs: state(alone.Status()); break;
        case What::kMatch: NewMatch(order.a, order.b, order.c); break;
        case What::kMatchOver: g_online = false, Put(kMatchOn, 0), Put(kConnections + 4, 0); break;
        case What::kNobody: Put(PlayerObject(order.a) + kSide, order.b ? uint32_t(order.a) : 7); break;  // found by the side, so he's as good as gone
        case What::kSelect:
            g_slow = order.a != 0, g_base[kTimeUp] = 0;
            for (uint32_t p = 0; p < 2; ++p) {
                g_base[kStepOf + 4 * p] = 2;
                PutHalf(kArtRow + 2 * p, p + 1), PutHalf(kPickedOf + 2 * p, 0), PutHalf(kPads[p], 0), PutHalf(kPadsBefore[p], 0);
            }
            break;
        case What::kPick:
            g_cursor = {order.c & 0xFF, order.c >> 8 & 0xFF};
            g_base[kTimeUp] = (order.c & kTimeIsUp) != 0, g_again = (order.c & kAgain) != 0;
            PutHalf(kPads[0], uint32_t(order.a)), PutHalf(kPads[1], uint32_t(order.b));
            for (uint32_t p = 0; p < 2; ++p) {
                PutHalf(kPlayerNow, p);
                PPCContext ctx = Call();
                sub_822DC5C0(ctx, g_base);
            }
            for (uint32_t p = 0; p < 2; ++p) PutHalf(kPadsBefore[p], Half(kPads[p]));
            g_again = false;
            break;
        case What::kKeep:
        case What::kBack: {
            std::vector<uint8_t>& kept = g_kept[size_t(order.a) % g_kept.size()];
            if (order.what == What::kKeep) kept.clear();
            size_t at = 0;
            for (const auto& [place, size] : kSaved) {
                if (order.what == What::kKeep) kept.insert(kept.end(), g_base + place, g_base + place + size);
                else if (at + size <= kept.size()) std::copy_n(kept.begin() + std::ptrdiff_t(at), size, g_base + place);
                at += size;
            }
            break;
        }
        case What::kLoad: LoadFile(uint32_t(order.a)); break;
        case What::kFight: Fight(); break;
        case What::kSwapSides: SwapSides(); break;
        case What::kSee: answer.seen = Look(); break;
        case What::kArrived: answer.a = g_messages.AllArrived(), says = online::FriendColours(); break;
        case What::kQuit: online::StopOnline(milliseconds(500)); std::_Exit(0);
        }
        for (uint32_t p = 0; p < 2; ++p) answer.step[p] = g_base[kStepOf + 4 * p], answer.kept[p] = int(Half(kArtRow + 2 * p)), answer.outfit[p] = g_base[kOutfitOf + p];
        const auto menus = PickViews();
        for (size_t p = 0; p < 2; ++p)
            answer.menu_on[p] = menus[p].on, answer.menu_look[p] = menus[p].look, answer.menu_starts[p] = int(menus[p].start);
        answer.sounds = g_sounds, answer.sets_sent = g_sets_sent;
        if (!SendBoth(pipe, answer, says)) break;
    }
    std::_Exit(4);
}

// Only pictures of borrowed moves; nothing here draws them.
namespace sf3tsoereborn::moves {
void PrepareTaken(unsigned char*) {}
}  // namespace sf3tsoereborn::moves
