// Puts the player's own colours on the fighters. The game has every outfit twice, and both are covered here:
//   The fighter's colour file, in 15-bit colour. 0x8230A300 copies the picked outfit from it as the fight loads.
//   A set of 64 full colours for each player, from 0x8222D8E8. When there is one, 0x8230B690 copies it straight onto the strip
//   that the fighter is painted with, and the file's colours are never seen. That's the normal case.
// The game's own files on disk never change.

// The hit sparks have their colours inside the game's program, a set for each player: 0x8230A170 copies them.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <utility>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "colours/colour_screen.h"
#include "colours/colour_set.h"
#include "colours/fighter_picture.h"
#include "colours/fighters.h"
#include "colours/projectile_hook.h"
#include "moves/pick_moves.h"
#include "online/play_online.h"

namespace {

using namespace sf3tsoereborn::colours;

constexpr int kRyu = 2;
constexpr uint32_t kFighterOf = 0x83430FBC;  // one byte for each player
constexpr uint32_t kOutfitOf = 0x8343630C;   // the same
constexpr uint32_t kSetKept = 0x8343545C;    // the same: 1 when 0x8230B690 has kept the full set, and doesn't ask for it again
constexpr uint32_t kPlayers = 0x83358608;    // the list of players: eight places from +0x18

uint32_t Read(const uint8_t* base, uint32_t at)
{
    return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
}

// Which of the two fighters is played on this PC, in an online match. As 0x82219EF8 finds it: the first connection is our own,
// with our place in the list of players; a player's +4 is 0 or 1 in the fight. Nothing offline.
std::optional<uint32_t> OwnSide(const uint8_t* base)
{
    constexpr uint32_t kMatch = 0x83358554, kConnections = 0x8335E62C, kPlaces = 8;
    if (!Read(base, kMatch) || !Read(base, kConnections + 4)) return {};
    const uint32_t list = Read(base, kConnections), own = list ? Read(base, list) : 0;
    if (!own || own == list || !base[own + 0x34]) return {};
    const uint32_t place = Read(base, own + 0x38), players = Read(base, kPlayers);
    if (place >= kPlaces || !players) return {};
    const uint32_t player = Read(base, players + 0x18 + 4 * place), side = player ? Read(base, player + 4) : 2;
    return side < 2 ? std::optional(side) : std::nullopt;
}

// What each player wears in this fight, kept from loading: the second step is asked for in the middle of a fight.
struct Worn {
    int fighter = -1, outfit = -1;
    std::map<int, Colour> colours;
    bool other = false;    // online, the other PC's player: these colours came from there
    bool hidden = false;   // but the player doesn't want to see them: `colours` has the normal ones
    bool painted = false;  // the full set has been used; only for the log
};
std::mutex g_mutex;
std::array<Worn, 2> g_worn;

// A player's full set, from the player's own data: 0x8222D8E8 without the game's extras.
bool ReadFullSet(uint8_t* base, uint32_t side, std::span<uint8_t> out)
{
    const uint32_t players = Read(base, kPlayers);
    for (uint32_t place = 0; players && place < 8; ++place) {
        const uint32_t player = Read(base, players + 0x18 + 4 * place);
        if (!player || Read(base, player + 4) != side) continue;
        if (!Read(base, player + 0x2A8)) return false;
        std::copy_n(rex::memory::GuestPtr<uint8_t*>(base, player + 0x2AC), out.size(), out.begin());
        return true;
    }
    return false;
}

bool Close(Colour a, Colour b)  // the two kinds of colours aren't rounded the same way
{
    return std::abs(a.red - b.red) <= 1 && std::abs(a.green - b.green) <= 1 && std::abs(a.blue - b.blue) <= 1;
}

}  // namespace

// The first colour of a full set is the one that's never seen. For a fighter who has new moves it says whether the player wants them:
// the game's own message takes it to the other PC along with the rest.
namespace {

constexpr uint8_t kSays[] = {'N', 'M'};
constexpr size_t kSaysAt = 1, kAnswerAt = 3;
void SayChoice(uint8_t* set, int fighter)
{
    if (!sf3tsoereborn::moves::NewMovesOf(fighter)) return;
    std::ranges::copy(kSays, set + kSaysAt);
    set[kAnswerAt] = sf3tsoereborn::moves::ThePick().Wants(fighter);
}
bool Says(const uint8_t* set) { return std::equal(std::begin(kSays), std::end(kSays), set + kSaysAt); }

}  // namespace

std::optional<uint32_t> sf3tsoereborn::colours::OwnPlayer(const uint8_t* base) { return OwnSide(base); }

std::optional<bool> sf3tsoereborn::colours::OnlineChoice(uint8_t* base, int player)
{
    if (!OwnSide(base)) return {};
    std::array<uint8_t, kFullSize> set;
    if (!ReadFullSet(base, uint32_t(player), set) || !Says(set.data())) return true;
    return set[kAnswerAt] != 0;
}

// (all the full sets, fighter, colour pack or 0, outfit, 64 colours out). The one place where a full set comes from. It's asked
// when a fighter is picked. Online that's only for our own player, and once more for the message that brings the set to the
// other PC (0x8220A000, "PlayerColors"). So the player's own colours go in here, and the game itself sends them on.
REX_EXTERN(__imp__sub_821E66B0);

REX_HOOK_RAW(sub_821E66B0)
{
    const int fighter = uint8_t(ctx.r4.u32), pack = uint8_t(ctx.r5.u32), outfit = uint8_t(ctx.r6.u32);
    const uint32_t set = ctx.r7.u32;
    __imp__sub_821E66B0(ctx, base);
    if (set) SayChoice(rex::memory::GuestPtr<uint8_t*>(base, set), fighter);
    if (!set || pack != 0 || fighter < 1 || fighter >= kFighters) return;
    const Changes changes = LoadChanges(fighter);
    Changes effects = changes;  // with what this button does to his projectiles, as long as they look like themselves
    if (outfit < kButtons)
        for (const auto& [row, colours] : OwnLookColours(LoadSwaps(fighter)[size_t(outfit)])) effects[row] = colours;
    // The game's message has no room for the effects, so they go by our own link. Also when there are none: that ends the old ones.
    sf3tsoereborn::online::OfferColours(PackEffects(fighter, effects));
    const auto found = changes.find(outfit);
    if (found == changes.end()) return;
    ApplyFull(found->second, {rex::memory::GuestPtr<uint8_t*>(base, set), kFullSize});
    REXLOG_INFO("[colours] picked fighter {}, outfit {}: {} colours of our own{}", fighter, outfit, found->second.size(),
                OwnSide(base) ? ", for the other player too" : "");
}

// What the effects of this fighter have to be changed to, for a player on this side. `other`: played on the other PC.
Changes EffectsFor(int fighter, bool other)
{
    if (other) {
        if (!ShowsOther()) return {};
        const auto theirs = UnpackEffects(sf3tsoereborn::online::FriendColours());
        return theirs && theirs->fighter == fighter ? theirs->changes : Changes{};
    }
    Changes changes = LoadChanges(fighter);
    std::erase_if(changes, [](const auto& each) { return each.first < kFirstEffect; });
    return changes;
}

// The table of two-byte colours in use, and what the game does with it.
REX_EXTERN(sub_8230B1B0);  // a two-byte colour with the game's brightness setting
REX_EXTERN(sub_8230B5A0);  // (row, count) sends rows of the table to the graphics card
constexpr uint32_t kTable = 0x833771A0, kRowSize = 0x80;

// Changes a row of the table. Other steps of the game may follow, so only call it when a hooked function is done.
void ChangeRow(PPCContext& ctx, uint8_t* base, uint32_t row, const std::map<int, Colour>& colours)
{
    for (const auto& [number, colour] : colours) {
        ctx.r3.u64 = ToGame(colour);
        sub_8230B1B0(ctx, base);
        const uint32_t value = ctx.r3.u32, at = kTable + row * kRowSize + 2 * uint32_t(number);
        base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value);
    }
}
void SendRow(PPCContext& ctx, uint8_t* base, uint32_t row)
{
    ctx.r3.u64 = row;
    ctx.r4.u64 = 1;
    sub_8230B5A0(ctx, base);
}

// Rows from 32 on come from default.bin and are shared: the junk that Oro throws, Urien's sphere, the marks of a block. They stay from
// one fight to the next, so the original ones are kept here and put back when nobody wants them changed any more.
struct SharedRows {
    std::array<Changes, 2> players;
    std::map<int, std::array<uint8_t, kRowSize>> originals;
};
SharedRows g_shared;  // only the game's own thread uses it

void PaintShared(PPCContext& ctx, uint8_t* base)
{
    Changes wanted;
    for (const Changes& each : {g_shared.players[0], g_shared.players[1], LoadChanges(kHitSparks)})
        for (const auto& [row, colours] : each)
            if (row >= kFirstShared && row < kEndShared) wanted.try_emplace(row, colours);  // player 1 goes first
    for (const auto& [row, original] : g_shared.originals) {
        std::ranges::copy(original, base + kTable + uint32_t(row) * kRowSize);
        if (!wanted.contains(row)) SendRow(ctx, base, uint32_t(row));
    }
    std::erase_if(g_shared.originals, [&](const auto& each) { return !wanted.contains(each.first); });
    for (const auto& [row, colours] : wanted) {
        const auto [kept, fresh] = g_shared.originals.try_emplace(row);
        if (fresh) std::copy_n(base + kTable + uint32_t(row) * kRowSize, kRowSize, kept->second.begin());
        ChangeRow(ctx, base, uint32_t(row), colours);
        SendRow(ctx, base, uint32_t(row));
    }
    if (!wanted.empty()) REXLOG_INFO("[colours] {} shared effects changed", wanted.size());
}

REX_EXTERN(__imp__sub_8230A300);
// (player 0 or 1, memory block, what kind of colours, a place)
REX_HOOK_RAW(sub_8230A300)
{
    constexpr uint8_t kFighterFile = 1;
    constexpr uint32_t kBlocks = 0x83389B60;     // 12 bytes for each: address, size, state
    constexpr uint32_t kFighterFileSize = 0xE00;

    const auto read = [base](uint32_t at) { return Read(base, at); };
    constexpr uint32_t kFreedAfter = 11;         // of a block: not 0 when the game gives the memory back as soon as it has copied
    std::array<uint8_t, kFighterFileSize> as_it_was;
    bool own_belt = false;
    int own_fighter = -1;  // to get his projectiles ready
    uint8_t* put_back = nullptr;
    const int player = int16_t(ctx.r3.u32), block = int16_t(ctx.r4.u32);
    const uint8_t kind = uint8_t(ctx.r5.u32);
    const bool shared = kind == 2 && uint16_t(ctx.r6.u32) == kFirstShared;  // default.bin, all of it
    if (kind == kFighterFile && (player == 0 || player == 1) && block >= 1) {
        const int fighter = base[kFighterOf + player];
        const uint32_t file = read(kBlocks + 12 * uint32_t(block)), size = read(kBlocks + 12 * uint32_t(block) + 4);
        const int outfit = base[kOutfitOf + player];
        const auto own = OwnSide(base);
        Worn worn{fighter, outfit, {}, own && *own != uint32_t(player), false, false};
        g_shared.players[size_t(player)].clear();
        own_fighter = worn.other ? 0 : fighter;  // the other player's stay as they are
        // Gill (0) is left out for now: his file is laid out differently.
        if (fighter > 0 && fighter < kFighters && file && size >= kFighterFileSize) {
            // Not base + file: on Windows the last part of the game's memory lies a little further on.
            const std::span<uint8_t> colours{rex::memory::GuestPtr<uint8_t*>(base, file), kFighterFileSize};
            if (!worn.other) {
                Changes changes = LoadChanges(fighter);  // each time, so that a change shows in the next fight
                std::erase_if(changes, [](const auto& each) { return each.first >= kFirstEffect; });
                Apply(changes, colours);
                if (const auto found = changes.find(outfit); found != changes.end()) worn.colours = found->second;
            } else if (outfit < kOutfits) {
                // The other player's set is here already. Where it isn't as in the file, it's a colour of their own.
                std::array<uint8_t, kFullSize> full{};
                const bool there = ReadFullSet(base, uint32_t(player), full), shown = ShowsOther();
                for (int i = 1; there && i < kColours; ++i) {
                    const size_t at = (size_t(outfit) * kColours + size_t(i)) * 2;
                    const Colour theirs = FromFull(&full[4 * size_t(i)]), normal = FromGame(uint16_t(colours[at] | colours[at + 1] << 8));
                    if (!Close(theirs, normal)) worn.colours[i] = shown ? theirs : normal;
                }
                Apply({{outfit, worn.colours}}, colours);
                worn.hidden = !shown;
            }
            if (fighter == kRyu) {
                // His pictures may have the belt in a colour of its own; where nobody chose one, it's as black as before.
                own_belt = worn.colours.contains(kBelt);
                const auto black = worn.colours.find(kBlack);
                const size_t at = (size_t(outfit) * kColours + kBlack) * 2;
                worn.colours.try_emplace(kBelt, black != worn.colours.end() ? black->second : FromGame(uint16_t(colours[at] | colours[at + 1] << 8)));
                // Both players' Ryus have the same pictures, so all his sets need it, also where only the other one has a belt of his own.
                for (int row = 0; row < kOutfits; ++row) {
                    const size_t from = (size_t(row) * kColours + kBlack) * 2;
                    Apply({{row, {{kBelt, row == outfit ? worn.colours.at(kBelt) : FromGame(uint16_t(colours[from] | colours[from + 1] << 8))}}}}, colours);
                }
                for (const int flash : {16, 18, 22, 23, 24, 25}) {  // the same for both players, so it can stay
                    const size_t from = (size_t(flash) * kColours + kBlack) * 2;
                    Apply({{flash, {{kBelt, FromGame(uint16_t(colours[from] | colours[from + 1] << 8))}}}}, colours);
                }
            }
            // The effects are the same rows for both players, so with the same fighter twice one player's mustn't stay in the file.
            const Changes effects = EffectsFor(fighter, worn.other);
            if (!effects.empty()) {
                if (!base[kBlocks + 12 * uint32_t(block) + kFreedAfter]) {
                    std::ranges::copy(colours, as_it_was.begin());
                    put_back = colours.data();
                }
                Apply(effects, colours);
                g_shared.players[size_t(player)] = effects;
                REXLOG_INFO("[colours] player {}: {} effects changed{}", player + 1, effects.size(), worn.other ? " by the other player" : "");
            }
            REXLOG_INFO("[colours] player {}: fighter {}, outfit {}, {} colours changed{}", player + 1, fighter, outfit,
                        worn.colours.size(), !worn.other ? "" : worn.hidden ? " by the other player, not shown" : " by the other player");
        }
        base[kSetKept + player] = 0;
        const std::lock_guard lock(g_mutex);
        g_worn[size_t(player)] = std::move(worn);
    }
    __imp__sub_8230A300(ctx, base);
    if (put_back) std::ranges::copy(as_it_was, put_back);
    if (shared) g_shared.originals.clear();  // they're fresh
    if (shared || kind == kFighterFile) PaintShared(ctx, base);
    if (own_fighter >= 0) PrepareBelt(base, player, own_belt);
    if (own_fighter >= 0) PrepareNewThrown(ctx, base, player, base[kFighterOf + player]);
    if (own_fighter >= 0) PrepareProjectiles(ctx, base, player, own_fighter < kFighters ? own_fighter : 0, base[kOutfitOf + player]);
}

// (the list of players, 64 colours out, player 0 or 1): 1 when it gave a set. Each colour is four bytes: opaque, red, green, blue.
REX_EXTERN(__imp__sub_8222D8E8);

REX_HOOK_RAW(sub_8222D8E8)
{
    const uint32_t set = ctx.r4.u32, player = ctx.r5.u32;
    __imp__sub_8222D8E8(ctx, base);
    if (player > 1 || !set || uint8_t(ctx.r3.u32) != 1) return;
    if (uint8_t* const first = rex::memory::GuestPtr<uint8_t*>(base, set); Says(first)) std::fill_n(first + kSaysAt, 3, uint8_t{0});

    const std::lock_guard lock(g_mutex);
    Worn& worn = g_worn[player];
    if (worn.fighter != base[kFighterOf + player] || worn.outfit != base[kOutfitOf + player]) return;
    if (worn.other && !worn.hidden) {  // theirs are in the set as it came
        if (const auto belt = worn.colours.find(kBelt); worn.fighter == kRyu && belt != worn.colours.end())
            ApplyFull({*belt}, {rex::memory::GuestPtr<uint8_t*>(base, set), kFullSize});
        return;
    }
    ApplyFull(worn.colours, {rex::memory::GuestPtr<uint8_t*>(base, set), kFullSize});
    if (!worn.colours.empty() && !std::exchange(worn.painted, true))
        REXLOG_INFO("[colours] player {}: {} colours changed in the full set", player + 1, worn.colours.size());
}

constexpr uint32_t kSparks = 0x820FF1C8;  // two sets of 64, big end first

std::array<std::array<Colour, kColours>, 2> sf3tsoereborn::colours::BuiltInSparks()
{
    std::array<std::array<Colour, kColours>, 2> sparks{};
    uint8_t* const base = rex::system::kernel_state()->memory()->virtual_membase();
    for (size_t i = 0; i < 2 * size_t(kColours); ++i)
        sparks[i / kColours][i % kColours] = FromGame(uint16_t(base[kSparks + 2 * i] << 8 | base[kSparks + 2 * i + 1]));
    return sparks;
}

// Puts the sparks' colours into the table, in row 7 and row 15 of each player, and gives them to the graphics card.
REX_EXTERN(__imp__sub_8230A170);
REX_EXTERN(sub_8230B140);  // (first colour, 64 colours) for what's drawn in another way
REX_EXTERN(sub_8230B4E0);  // sends those

REX_HOOK_RAW(sub_8230A170)
{
    constexpr uint32_t kRowsEach = 16, kOther = 0x200;
    __imp__sub_8230A170(ctx, base);
    const Changes changes = LoadChanges(kHitSparks);
    for (uint32_t player = 0; player < 2; ++player) {
        const auto found = changes.find(int(player));
        if (found == changes.end()) continue;
        const uint32_t first = kRowsEach * player + 7, second = first + 8;
        for (const uint32_t row : {first, second}) ChangeRow(ctx, base, row, found->second);
        ctx.r3.u64 = kColours + kOther * player;
        ctx.r4.u64 = kTable + second * kRowSize;
        sub_8230B140(ctx, base);
        sub_8230B4E0(ctx, base);
        for (const uint32_t row : {first, second}) SendRow(ctx, base, row);
        REXLOG_INFO("[colours] hit sparks of player {}: {} colours changed", player + 1, found->second.size());
    }
}

#endif
