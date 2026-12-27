// Puts the player's own colours on the fighters. The game has every outfit twice, and both are covered here:
//   The fighter's colour file, in 15-bit colour. 0x8230A300 copies the picked outfit from it as the fight loads.
//   A set of 64 full colours for each player, from 0x8222D8E8. When there is one, 0x8230B690 copies it straight onto the strip
//   that the fighter is painted with, and the file's colours are never seen. That's the normal case.
// The game's own files on disk never change.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <span>
#include <utility>

#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

#include "colours/colour_set.h"

namespace {

using namespace sf3tsoereborn::colours;

// data/colours/02.txt is Ryu's, and so on. Read each time a fight loads, so a change shows in the next one.
Changes LoadChanges(int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    const auto path = rex::filesystem::GetExecutableFolder() / "data" / "colours" / name;
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    std::string problem;
    const auto changes = FromText(text, &problem);
    if (!changes) REXLOG_WARN("[colours] {} has a mistake at {}; using the game's own colours", name, problem);
    return changes.value_or(Changes{});
}

constexpr uint32_t kFighterOf = 0x83430FBC;  // one byte for each player
constexpr uint32_t kOutfitOf = 0x8343630C;   // the same
constexpr uint32_t kSetKept = 0x8343545C;    // the same: 1 when 0x8230B690 has kept the full set, and doesn't ask for it again

// What each player wears in this fight, kept from loading: the second step is asked for in the middle of a fight.
struct Worn {
    int fighter = -1, outfit = -1;
    std::map<int, Colour> colours;
    bool painted = false;  // the full set has been changed; only for the log
};
std::mutex g_mutex;
std::array<Worn, 2> g_worn;

}  // namespace

REX_EXTERN(__imp__sub_8230A300);
// (player 0 or 1, memory block, what kind of colours, a place)
REX_HOOK_RAW(sub_8230A300)
{
    constexpr uint8_t kFighterFile = 1;
    constexpr uint32_t kBlocks = 0x83389B60;     // 12 bytes for each: address, size, state
    constexpr uint32_t kFighterFileSize = 0xE00;

    const auto read = [base](uint32_t at) {
        return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    };
    const int player = int16_t(ctx.r3.u32), block = int16_t(ctx.r4.u32);
    if (uint8_t(ctx.r5.u32) == kFighterFile && (player == 0 || player == 1) && block >= 1) {
        const int fighter = base[kFighterOf + player];
        const uint32_t file = read(kBlocks + 12 * uint32_t(block)), size = read(kBlocks + 12 * uint32_t(block) + 4);
        const int outfit = base[kOutfitOf + player];
        Worn worn{fighter, outfit, {}, false};
        // Gill (0) is left out for now: his file is laid out differently.
        if (fighter > 0 && fighter < kFighters && file && size >= kFighterFileSize) {
            const Changes changes = LoadChanges(fighter);
            // Not base + file: on Windows the last part of the game's memory lies a little further on.
            Apply(changes, {rex::memory::GuestPtr<uint8_t*>(base, file), kFighterFileSize});
            if (const auto found = changes.find(outfit); found != changes.end()) worn.colours = found->second;
            REXLOG_INFO("[colours] player {}: fighter {}, outfit {}, {} colours changed", player + 1, fighter, outfit,
                        worn.colours.size());
        }
        base[kSetKept + player] = 0;
        const std::lock_guard lock(g_mutex);
        g_worn[size_t(player)] = std::move(worn);
    }
    __imp__sub_8230A300(ctx, base);
}

// (the list of players, 64 colours out, player 0 or 1): 1 when it gave a set. Each colour is four bytes: opaque, red, green, blue.
REX_EXTERN(__imp__sub_8222D8E8);

REX_HOOK_RAW(sub_8222D8E8)
{
    const uint32_t set = ctx.r4.u32, player = ctx.r5.u32;
    __imp__sub_8222D8E8(ctx, base);
    if (player > 1 || !set || uint8_t(ctx.r3.u32) != 1) return;

    const std::lock_guard lock(g_mutex);
    Worn& worn = g_worn[player];
    if (worn.fighter != base[kFighterOf + player] || worn.outfit != base[kOutfitOf + player]) return;
    uint8_t* const colours = rex::memory::GuestPtr<uint8_t*>(base, set);
    for (const auto& [number, colour] : worn.colours) {
        uint8_t* const at = colours + 4 * number;
        at[0] = 0xFF;
        at[1] = ToFull(colour.red);
        at[2] = ToFull(colour.green);
        at[3] = ToFull(colour.blue);
    }
    if (!worn.colours.empty() && !std::exchange(worn.painted, true))
        REXLOG_INFO("[colours] player {}: {} colours changed in the full set", player + 1, worn.colours.size());
}

#endif
