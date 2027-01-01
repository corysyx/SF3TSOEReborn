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
#include <string>
#include <utility>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "colours/colour_screen.h"
#include "colours/colour_set.h"
#include "colours/fighter_picture.h"
#include "colours/fighters.h"
#include "colours/pack_looks.h"
#include "colours/pick_look.h"
#include "colours/projectile_hook.h"
#include "colours/projectiles.h"
#include "menu/red_moon.h"
#include "moves/new_moves_hook.h"
#include "online/link_wire.h"
#include "online/play_online.h"

namespace {

using namespace sf3tsoereborn::colours;

constexpr int kRyu = 2;
constexpr uint32_t kFighterOf = 0x83430FBC;  // one byte for each player
constexpr uint32_t kOutfitOf = 0x8343630C;   // the same
constexpr uint32_t kSetKept = 0x8343545C;    // the same: 1 when 0x8230B690 has kept the full set, and doesn't ask for it again
constexpr uint32_t kPlayers = 0x83358608;    // the list of players: eight places from +0x18
constexpr uint32_t kBlocks = 0x83389B60;     // the game's blocks of memory, 12 bytes for each: address, size, state
constexpr uint32_t kFreedAfter = 11;         // of a block: not 0 when the game gives the memory back as soon as it has copied
constexpr uint8_t kFighterFile = 1;          // the kind of colours that a fighter's file has
constexpr uint32_t kFighterFileSize = 0xE00;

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
    bool from_set = false; // it has them already: the other PC's player's, or a colour pack's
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
    // Nobody is signed in for him (player 2 in training): a pack's or a custom look's set is kept by the menu that it was picked in
    if (const auto kept = LookOfSideWithoutPlayer(base, side); kept && kept->look >= kLooksEach) {
        std::copy_n(kept->set.begin(), std::min(out.size(), kept->set.size()), out.begin());
        return true;
    }
    return false;
}

bool Close(Colour a, Colour b)  // the two kinds of colours aren't rounded the same way
{
    return std::abs(a.red - b.red) <= 1 && std::abs(a.green - b.green) <= 1 && std::abs(a.blue - b.blue) <= 1;
}

}  // namespace

std::optional<uint32_t> sf3tsoereborn::colours::OwnPlayer(const uint8_t* base) { return OwnSide(base); }

// What this one of the kLooks does to his projectiles.
Swaps SwapsOn(int fighter, int look) { return look >= 0 && look < kLooks ? LoadSwaps(fighter)[size_t(look)] : Swaps{}; }

// Which of the kLooks a player's full set was made for, by the player's place in memory: where he is in the fight can change.
struct SetFor { int fighter, outfit, look; };
std::map<uint32_t, SetFor> g_set_for;  // only the game's own thread uses it

// (player, fighter): fills in his full set, from the outfit and the pack that are set for him
REX_EXTERN(__imp__sub_82221AB0);
REX_HOOK_RAW(sub_82221AB0)
{
    constexpr uint32_t kPackSet = 0x294, kOutfitSet = 0x3AC;
    const uint32_t player = ctx.r3.u32, fighter = ctx.r4.u32 & 0xFF;
    const int outfit = *rex::memory::GuestPtr<uint8_t*>(base, player + kOutfitSet);
    const uint32_t slot = *rex::memory::GuestPtr<uint8_t*>(base, player + kPackSet + fighter);
    g_set_for[player] = {int(fighter), outfit, LookOfSlot(base, TableHere(base), int(fighter), slot, outfit)};
    __imp__sub_82221AB0(ctx, base);
}

// The look that a player on this PC wears; -1: a set of the game's that isn't one of the kLooks.
int LookWorn(const uint8_t* base, uint32_t side, int fighter, int outfit)
{
    const uint32_t players = Read(base, kPlayers);
    for (uint32_t place = 0; players && place < 8; ++place) {
        const uint32_t player = Read(base, players + 0x18 + 4 * place);
        if (!player || Read(base, player + 4) != side) continue;
        if (const auto found = g_set_for.find(player); found != g_set_for.end() && found->second.fighter == fighter && found->second.outfit == outfit) return found->second.look;
    }
    if (const auto kept = LookOfSideWithoutPlayer(const_cast<uint8_t*>(base), side); kept && kept->fighter == fighter && kept->outfit == outfit) return kept->look;
    return outfit < kLooksEach ? outfit : -1;
}

// (all the full sets, fighter, colour pack or 0, outfit, 64 colours out). The one place where a full set comes from. It's asked
// when a fighter is picked. Online that's only for our own player, and once more for the message that brings the set to the
// other PC (0x8220A000, "PlayerColors"). So the player's own colours go in here, and the game itself sends them on.
REX_EXTERN(__imp__sub_821E66B0);

REX_HOOK_RAW(sub_821E66B0)
{
    const int fighter = uint8_t(ctx.r4.u32), outfit = uint8_t(ctx.r6.u32);
    const uint32_t table = ctx.r3.u32, slot = uint8_t(ctx.r5.u32), set = ctx.r7.u32;
    if (slot >= kCustomSlot) ctx.r5.u64 = 0;  // a custom look starts from the original colours
    __imp__sub_821E66B0(ctx, base);
    if (!set || !table || fighter >= kFighters) return;
    const int look = LookOfSlot(base, table, fighter, slot, outfit);
    const std::span<uint8_t> full{rex::memory::GuestPtr<uint8_t*>(base, set), kFullSize};
    // The packs don't know that Ryu's belt has a colour of its own here. As in his own outfits it's left alone, which means black.
    if (fighter == kRyu && slot != 0 && slot < kCustomSlot && outfit < kLooksEach) ApplyFull({{kBelt, TablePalette(base, table, fighter, 0, outfit)[size_t(kBelt)]}}, full);
    const Changes changes = LoadChanges(fighter);
    // The game's message has only the outfit, so the rest goes by our own link. Also when nothing is changed: that ends what was before.
    sf3tsoereborn::online::OfferColours(PackLook({fighter, fighter == kGill ? Changes{} : changes, SwapsOn(fighter, look), LoadChanges(kHitSparks)}));
    const auto found = look < 0 ? changes.end() : changes.find(RowOfLook(look));
    if (found == changes.end()) return;
    ApplyFull(found->second, full);
    REXLOG_INFO("[colours] picked fighter {}, {}: {} colours of our own{}", fighter, LookName(fighter, look), found->second.size(),
                OwnSide(base) ? ", for the other player too" : "");
}

static_assert(kMostSent <= sf3tsoereborn::online::kMostColours);

// How a player's effects and projectiles look. `other`: played on the other PC.
SentLook LookOf(int fighter, int worn, bool other)
{
    if (other) {
        const std::string packed = sf3tsoereborn::online::FriendColours();
        auto theirs = UnpackLook(packed);
        if (!ShowsOther()) {
            if (theirs && theirs->fighter == fighter && !(theirs->effects.empty() && theirs->swaps.looks.empty())) {
                SaidHidden();
                REXLOG_INFO("[colours] the other player has {} effects and {} projectiles of their own, not shown", theirs->effects.size(), theirs->swaps.looks.size());
            }
            return {};
        }
        if (theirs && theirs->fighter == fighter) return std::move(*theirs);
        REXLOG_WARN("[colours] the other player's effects and projectiles {}; they look as normal", theirs ? "are of another fighter" : packed.empty() ? "didn't arrive" : "couldn't be read");
        return {};
    }
    SentLook look{fighter, LoadChanges(fighter), SwapsOn(fighter, worn), {}};
    std::erase_if(look.effects, [](const auto& each) { return !IsEffectRow(each.first); });
    return look;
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

Changes SharedOf(uint32_t player)
{
    Changes shared = g_shared.players[player];
    std::erase_if(shared, [](const auto& each) { return each.first < kFirstShared || each.first >= kEndShared; });
    return shared;
}
// The same fighter twice, and not the same changes: one set of rows can't do for both, so each has his own (PrepareOwnRows).
bool EachHisOwn(const uint8_t* base) { return base[kFighterOf] == base[kFighterOf + 1] && SharedOf(0) != SharedOf(1); }

void PaintShared(PPCContext& ctx, uint8_t* base)
{
    Changes wanted;
    const bool apart = EachHisOwn(base);
    for (const Changes& each : {apart ? Changes{} : g_shared.players[0], apart ? Changes{} : g_shared.players[1], LoadChanges(kHitSparks)})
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

// What a fighter's colours were made from as his file was loaded, and the file, to do it again.
struct Loaded {
    int fighter = -1;
    uint32_t block = 0, place = 0;
    std::vector<uint8_t> file;
    std::string from;
};
constexpr uint32_t kMostFile = 0x4000;  // Gill's is the longest, half as long as this
std::array<Loaded, 2> g_loaded;  // only the game's own thread uses it

// Everything that decides how this player's fighter is painted. Another answer: he has to be painted again.
std::string PaintedFrom(const uint8_t* base, uint32_t player)
{
    const int fighter = base[kFighterOf + player], outfit = base[kOutfitOf + player];
    const auto own = OwnSide(base);
    const bool other = own && *own != player;
    std::string from{char(fighter), char(outfit), char(other), char(ShowsOther()), char(other ? -1 : LookWorn(base, player, fighter, outfit))};
    std::array<uint8_t, kFullSize> full{};
    if (ReadFullSet(const_cast<uint8_t*>(base), player, full)) from.append(reinterpret_cast<const char*>(full.data()), full.size());
    if (other) from += sf3tsoereborn::online::FriendColours();
    return from;
}

// Gill's two rows as his file has them, and with what this player changed: his glow is painted from the game's own steps (GlowInHisColours).
struct GillsRows {
    bool changed = false;
    std::array<GlowRow, 2> normal{}, his{};  // as he stands, and turned around
};
std::array<GillsRows, 2> g_gills;  // only the game's own thread uses it

std::array<GlowRow, 2> GlowRowsOf(std::span<const uint8_t> file, int outfit)
{
    std::array<GlowRow, 2> rows{};
    for (size_t turned = 0; turned < 2; ++turned)
        for (size_t i = 0; i < size_t(kGillGlows); ++i) {
            const size_t at = ((size_t(outfit) + turned * size_t(kGillTurned)) * kColours + i) * 2;
            rows[turned][i] = FromGame(uint16_t(file[at] | file[at + 1] << 8));
        }
    return rows;
}

REX_EXTERN(__imp__sub_8230A300);
// (player 0 or 1, memory block, what kind of colours, a place)
REX_HOOK_RAW(sub_8230A300)
{
    const auto read = [base](uint32_t at) { return Read(base, at); };
    std::array<uint8_t, kFighterFileSize> as_it_was;
    bool own_belt = false;
    std::optional<SentLook> look;  // to get his projectiles ready
    uint8_t *put_back = nullptr, *row_back = nullptr;
    std::array<uint8_t, 2 * size_t(kColours)> row_as_it_was;
    uint8_t* gill_back = nullptr;
    std::vector<uint8_t> gill_as_he_was;
    const int player = int16_t(ctx.r3.u32), block = int16_t(ctx.r4.u32);
    const uint8_t kind = uint8_t(ctx.r5.u32);
    const bool shared = kind == 2 && uint16_t(ctx.r6.u32) == kFirstShared;  // default.bin, all of it
    // A stage's own rows go to 300 and on. Nothing else ever writes those: a dark screen is drawn darker, and round 2 has the same ones.
    // They aren't among what's kept for a match online either, so there's nothing to wind back.
    constexpr uint32_t kFirstOfStage = 300;
    uint8_t* stage_back = nullptr;
    std::array<uint8_t, sf3tsoereborn::menu::kAkumasColours> stage_as_it_was;
    if (kind == 2 && uint16_t(ctx.r6.u32) == kFirstOfStage && block >= 1 && sf3tsoereborn::menu::RedMoonLoads()) {
        const uint32_t file = read(kBlocks + 12 * uint32_t(block)), size = read(kBlocks + 12 * uint32_t(block) + 4);
        if (file && size == stage_as_it_was.size()) {
            const std::span<uint8_t> colours{rex::memory::GuestPtr<uint8_t*>(base, file), size};
            std::ranges::copy(colours, stage_as_it_was.begin());
            if (!base[kBlocks + 12 * uint32_t(block) + kFreedAfter]) stage_back = colours.data();
            sf3tsoereborn::menu::MakeRed(colours);
            REXLOG_INFO("[stages] Akuma's stage gets its red moon");
        } else {
            REXLOG_WARN("[stages] the colours of Akuma's stage aren't as expected ({} bytes); they stay green", size);
        }
    }
    if (kind == kFighterFile && (player == 0 || player == 1) && block >= 1) {
        const int fighter = base[kFighterOf + player];
        const uint32_t file = read(kBlocks + 12 * uint32_t(block)), size = read(kBlocks + 12 * uint32_t(block) + 4);
        const int outfit = base[kOutfitOf + player];
        const auto own = OwnSide(base);
        Loaded& loaded = g_loaded[size_t(player)];
        loaded = {fighter, uint32_t(block), ctx.r6.u32, {}, PaintedFrom(base, uint32_t(player))};
        if (file && size >= kFighterFileSize && size <= kMostFile) {
            const uint8_t* const bytes = rex::memory::GuestPtr<uint8_t*>(base, file);
            loaded.file.assign(bytes, bytes + size);
        }
        Worn worn{fighter, outfit, {}, own && *own != uint32_t(player)};
        g_shared.players[size_t(player)].clear();
        g_gills[size_t(player)] = {};
        look.emplace();
        const int wears = worn.other ? -1 : LookWorn(base, uint32_t(player), fighter, outfit);
        const bool freed = file && base[kBlocks + 12 * uint32_t(block) + kFreedAfter];
        if (fighter == kGill && file && size >= kGillFile && outfit < kGillLooks) {
            // He's painted from the file, which has him twice, and as soon as he stands from the steps of his glow (sub_8232F0E0 below), which
            // need both rows with and without the changes. The full set is only how the other player's colours get here.
            const std::span<uint8_t> colours{rex::memory::GuestPtr<uint8_t*>(base, file), kGillFile};
            if (!freed) gill_as_he_was.assign(colours.begin(), colours.end()), gill_back = colours.data();
            GillsRows& rows = g_gills[size_t(player)];
            rows.normal = GlowRowsOf(colours, outfit);
            if (!worn.other) {
                const Changes changes = LoadChanges(fighter);
                if (const auto found = wears < 0 ? changes.end() : changes.find(RowOfLook(wears)); found != changes.end()) worn.colours = found->second;
                Apply(WithTurnedGill({{outfit, worn.colours}}), colours);
            } else if (std::array<uint8_t, kFullSize> full{}; ShowsOther() && ReadFullSet(base, uint32_t(player), full)) {
                const uint32_t table = TableHere(base);
                const Palette normal = TablePalette(base, table, fighter, 0, outfit);
                for (int i = 1; table && i < kColours; ++i)
                    if (const Colour theirs = FromFull(&full[4 * size_t(i)]); !Close(theirs, normal[size_t(i)])) worn.colours[i] = theirs;
                Apply(WithTurnedGill({{outfit, worn.colours}}), colours);
            }
            rows.his = GlowRowsOf(colours, outfit);
            rows.changed = rows.his != rows.normal;
            REXLOG_INFO("[colours] player {}: Gill, outfit {}, {} colours changed{}", player + 1, outfit, worn.colours.size(), worn.other ? " by the other player" : "");
        }
        if (fighter != kGill && fighter < kFighters && file && size >= kFighterFileSize) {
            // Not base + file: on Windows the last part of the game's memory lies a little further on.
            const std::span<uint8_t> colours{rex::memory::GuestPtr<uint8_t*>(base, file), kFighterFileSize};
            if (!worn.other && wears >= 0 && wears < kLooksEach) {
                Changes changes = LoadChanges(fighter);  // each time, so that a change shows in the next fight
                std::erase_if(changes, [](const auto& each) { return each.first >= kLooksEach; });
                Apply(changes, colours);
                if (const auto found = changes.find(outfit); found != changes.end()) worn.colours = found->second;
            } else if (outfit < kOutfits) {
                // The set is here already: the other player's, or a colour pack's with the player's own changes in it. Where it isn't as in
                // the file, the file gets the same colours, for what's drawn with those. They're only for this player, so not for longer.
                worn.from_set = true;
                std::array<uint8_t, kFullSize> full{};
                const bool there = ReadFullSet(base, uint32_t(player), full), shown = !worn.other || ShowsOther();
                for (int i = 1; there && i < kColours; ++i) {
                    const size_t at = (size_t(outfit) * kColours + size_t(i)) * 2;
                    const Colour theirs = FromFull(&full[4 * size_t(i)]), normal = FromGame(uint16_t(colours[at] | colours[at + 1] << 8));
                    if (!Close(theirs, normal)) worn.colours[i] = shown ? theirs : normal;
                }
                const auto row = colours.subspan(size_t(outfit) * 2 * kColours, row_as_it_was.size());
                std::ranges::copy(row, row_as_it_was.begin());
                if (!freed) row_back = row.data();
                Apply({{outfit, worn.colours}}, colours);
                worn.hidden = !shown;
                if (worn.hidden && !worn.colours.empty()) SaidHidden();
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
            look = LookOf(fighter, wears, worn.other);
            const Changes& effects = look->effects;
            if (!effects.empty()) {
                if (!freed) {
                    std::ranges::copy(colours, as_it_was.begin());
                    put_back = colours.data();
                }
                Apply(effects, colours);
                g_shared.players[size_t(player)] = effects;
                REXLOG_INFO("[colours] player {}: {} effects changed{}", player + 1, effects.size(), worn.other ? " by the other player" : "");
            }
            REXLOG_INFO("[colours] player {}: fighter {}, outfit {}, {} colours changed{}", player + 1, fighter, outfit,
                        worn.colours.size(), !worn.other ? wears >= kLooksEach ? " in a look of its own" : "" : worn.hidden ? " by the other player, not shown" : " by the other player");
        }
        base[kSetKept + player] = 0;
        const std::lock_guard lock(g_mutex);
        g_worn[size_t(player)] = std::move(worn);
    }
    __imp__sub_8230A300(ctx, base);
    if (put_back) std::ranges::copy(as_it_was, put_back);
    if (row_back) std::ranges::copy(row_as_it_was, row_back);
    if (gill_back) std::ranges::copy(gill_as_he_was, gill_back);
    if (stage_back) std::ranges::copy(stage_as_it_was, stage_back);
    if (shared) g_shared.originals.clear();  // they're fresh
    if (shared || kind == kFighterFile) PaintShared(ctx, base);
    if (!look) return;
    const int fighter = base[kFighterOf + player];
    PrepareBelt(base, player, own_belt);
    PrepareNewThrown(ctx, base, player, fighter);
    PrepareProjectiles(ctx, base, player, fighter, look->swaps);
}

// (Gill's glow, its steps, a row of the table): paints colours 0 to 47 of the row with the step that the glow is at. Every four frames for both
// of his rows, and once when he's knocked out; nothing else paints them in a fight. The step itself is in the glow's own memory and isn't touched,
// so the fight and winding back are as before: this only puts the player's colours into what was just painted.
REX_EXTERN(__imp__sub_8232F0E0);

REX_HOOK_RAW(sub_8232F0E0)
{
    constexpr uint32_t kEach = 0x800, kTurnedRow = 0x400;  // a player's rows, and how far on his turned one is
    const uint32_t at = ctx.r5.u32;
    __imp__sub_8232F0E0(ctx, base);
    if (at < kTable || at >= kTable + 2 * kEach || (at - kTable) % kTurnedRow) return;
    const uint32_t player = (at - kTable) / kEach;
    const size_t turned = (at - kTable) % kEach ? 1 : 0;
    const GillsRows& rows = g_gills[player];
    if (!rows.changed || base[kFighterOf + player] != kGill) return;
    GlowRow step;
    for (size_t i = 0; i < step.size(); ++i) step[i] = FromGame(uint16_t(base[at + 2 * i] << 8 | base[at + 2 * i + 1]));
    const GlowRow painted = step;
    GlowInHisColours(rows.normal[turned], rows.his[turned], step);
    for (size_t i = 1; i < step.size(); ++i) {
        if (step[i] == painted[i]) continue;
        const uint16_t value = ToGame(step[i]);
        base[at + 2 * i] = uint8_t(value >> 8), base[at + 2 * i + 1] = uint8_t(value);
    }
}

// (the list of players, 64 colours out, player 0 or 1): 1 when it gave a set. Each colour is four bytes: opaque, red, green, blue.
REX_EXTERN(__imp__sub_8222D8E8);

REX_HOOK_RAW(sub_8222D8E8)
{
    const uint32_t set = ctx.r4.u32, player = ctx.r5.u32;
    __imp__sub_8222D8E8(ctx, base);
    // The game has none for a side that nobody is signed in for, and paints him from his file: the seven original outfits. With a pack's or a
    // custom look picked for him (player 2 in training), his set is given from here, and the game goes on as for anybody who has one.
    if (player <= 1 && set && uint8_t(ctx.r3.u32) == 0 && base[kFighterOf + player] != kGill) {
        if (const auto kept = LookOfSideWithoutPlayer(base, player); kept && kept->look >= kLooksEach) {
            std::ranges::copy(kept->set, rex::memory::GuestPtr<uint8_t*>(base, set));
            ctx.r3.u64 = 1;
        }
    }
    if (player > 1 || !set || uint8_t(ctx.r3.u32) != 1) return;

    const std::lock_guard lock(g_mutex);
    Worn& worn = g_worn[player];
    if (worn.fighter != base[kFighterOf + player] || worn.outfit != base[kOutfitOf + player]) return;
    if (worn.from_set && !worn.hidden) {  // they're in the set as it is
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

// A fighter's file loads while the cursor is still on some look, and the look is picked after that. Only a rematch loads it again. Left like
// that, the first fight has what the file gives (Gill whole, the others' shadows and effects, Ryu's belt, whether the other player is hidden)
// for the wrong look, and the rematch suddenly the right one. So as a fight starts the game copies the file once more, if anything is new.
void LoadAgain(const PPCContext& ctx, uint8_t* base, uint32_t player)
{
    static uint32_t room = 0;
    const Loaded loaded = g_loaded[player];  // a copy: loading writes it anew
    if (loaded.fighter != base[kFighterOf + player] || loaded.file.empty() || loaded.from == PaintedFrom(base, player)) return;
    if (!room) room = rex::system::kernel_state()->memory()->SystemHeapAlloc(kMostFile, 0x1000);
    if (!room) {
        REXLOG_WARN("[colours] no memory to paint player {} again", player + 1);
        return;
    }
    std::ranges::copy(loaded.file, rex::memory::GuestPtr<uint8_t*>(base, room));
    // The block that the file came in may be somebody else's by now, so it's only ours for this moment.
    uint8_t* const block = base + kBlocks + 12 * loaded.block;
    std::array<uint8_t, 12> as_it_was;
    std::copy_n(block, as_it_was.size(), as_it_was.begin());
    for (int i = 0; i < 4; ++i) block[i] = uint8_t(room >> (24 - 8 * i)), block[4 + i] = uint8_t(uint32_t(loaded.file.size()) >> (24 - 8 * i));
    block[kFreedAfter] = 0;
    PPCContext call = ctx;
    call.r3.u64 = player, call.r4.u64 = loaded.block, call.r5.u64 = kFighterFile, call.r6.u64 = loaded.place;
    sub_8230A300(call, base);
    std::ranges::copy(as_it_was, block);
}

std::string g_fight_with;  // how the other player looks in this fight, as it was sent

// The projectiles too are got ready for the look that each player has now. The other player's has arrived by then.
void PrepareForFight(PPCContext& ctx, uint8_t* base)
{
    for (uint32_t player = 0; player < 2; ++player) LoadAgain(ctx, base, player);
    sf3tsoereborn::moves::PrepareTaken(base);  // Ryu's belt may be another one now, and with it his pictures for moves of the others
    PaintShared(ctx, base);
    const auto own = OwnSide(base);
    g_fight_with = own ? sf3tsoereborn::online::FriendColours() : std::string();
    for (uint32_t player = 0; player < 2; ++player) {
        const int fighter = base[kFighterOf + player], outfit = base[kOutfitOf + player];
        if (fighter >= kFighters) continue;
        const bool other = own && *own != player;
        const SentLook look = LookOf(fighter, other ? -1 : LookWorn(base, player, fighter, outfit), other);
        PrepareProjectiles(ctx, base, int(player), fighter, look.swaps);
        PrepareOwnRows(ctx, base, int(player), fighter, EachHisOwn(base) ? SharedOf(player) : Changes{});
    }
}

// Painting in the middle of a fight could cost a frame, so what comes that late waits. It's sent as the fighter is picked, four times a second,
// so it should never happen.
void sf3tsoereborn::colours::SeeLateColours(const uint8_t* base)
{
    if (!OwnSide(base)) return;
    std::string now = sf3tsoereborn::online::FriendColours();
    if (now.empty() || now == g_fight_with) return;
    g_fight_with = std::move(now);
    const auto theirs = UnpackLook(g_fight_with);
    if (theirs && theirs->fighter == base[kFighterOf + (*OwnSide(base) ^ 1)])
        REXLOG_WARN("[colours] the other player's colours arrived after the fight began; they show from the next match on");
}

// Puts the sparks' colours into the table, in row 7 and row 15 of each player, and gives them to the graphics card. Each fight starts with it.
REX_EXTERN(__imp__sub_8230A170);
REX_EXTERN(sub_8230B140);  // (first colour, 64 colours) for what's drawn in another way
REX_EXTERN(sub_8230B4E0);  // sends those

REX_HOOK_RAW(sub_8230A170)
{
    constexpr uint32_t kRowsEach = 16, kOther = 0x200;
    __imp__sub_8230A170(ctx, base);
    const Changes changes = LoadChanges(kHitSparks);
    // Each side has the sparks of whoever plays it. If the other player made none, this player's own for that side stay, as offline.
    const auto own = OwnSide(base);
    const auto theirs = own ? UnpackLook(sf3tsoereborn::online::FriendColours()) : std::nullopt;
    for (uint32_t player = 0; player < 2; ++player) {
        const bool sent = own && *own != player && theirs && theirs->sparks.contains(int(player));
        if (sent && !ShowsOther()) SaidHidden();
        const Changes& from = sent && ShowsOther() ? theirs->sparks : changes;
        const auto found = from.find(int(player));
        if (found == from.end()) continue;
        const uint32_t first = kRowsEach * player + 7, second = first + 8;
        for (const uint32_t row : {first, second}) ChangeRow(ctx, base, row, found->second);
        ctx.r3.u64 = kColours + kOther * player;
        ctx.r4.u64 = kTable + second * kRowSize;
        sub_8230B140(ctx, base);
        sub_8230B4E0(ctx, base);
        for (const uint32_t row : {first, second}) SendRow(ctx, base, row);
        REXLOG_INFO("[colours] hit sparks of player {}: {} colours changed{}", player + 1, found->second.size(), &from == &changes ? "" : " by the other player");
    }
    PrepareForFight(ctx, base);
}

#endif
