// Puts the player's own colours on the fighters. The game gets an outfit in two steps, and both are covered here:
//   0x8230A300 copies the picked outfit from the fighter's colour file, once, as the fight loads.
//   0x82210600 may then give a full set of 64 colours that replaces it, also each time the fighter stops flashing.
// After loading, the result is checked, and put right if the changes aren't in it.
// The game's own files on disk never change.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <span>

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

// What each player wears in this fight, kept from loading: the second step is asked for in the middle of a fight.
struct Worn {
    int fighter = -1, outfit = -1;
    std::map<int, Colour> colours;
};
std::mutex g_mutex;
std::array<Worn, 2> g_worn;

}  // namespace

REX_EXTERN(__imp__sub_8230A300);
REX_EXTERN(sub_8230B5A0);  // (first row, count): sends rows of the colours in use to the graphics card

namespace {

// The colours in use, 0x800 bytes for each player, with the outfit in the first row and again 0x400 further on. High byte first.
void CheckWorn(int player, const Worn& worn, const PPCContext& ctx, uint8_t* base)
{
    if (worn.colours.empty()) return;
    const uint32_t row = 0x833771A0 + 0x800 * uint32_t(player);
    size_t right = 0;
    for (const auto& [number, colour] : worn.colours) {
        const uint16_t value = ToGame(colour);
        right += base[row + 2 * number] == uint8_t(value >> 8) && base[row + 2 * number + 1] == uint8_t(value);
    }
    REXLOG_INFO("[colours] player {}: {} of {} changes were in place after loading", player + 1, right, worn.colours.size());
    if (right == worn.colours.size()) return;
    for (const auto& [number, colour] : worn.colours) {
        const uint16_t value = ToGame(colour);
        for (const uint32_t copy : {row, row + 0x400}) {
            base[copy + 2 * number] = uint8_t(value >> 8);
            base[copy + 2 * number + 1] = uint8_t(value);
        }
    }
    PPCContext call = ctx;
    call.r3.u64 = 16 * uint32_t(player);
    call.r4.u64 = 16;
    sub_8230B5A0(call, base);
}

}  // namespace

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
        Worn worn{fighter, outfit, {}};
        // Gill (0) is left out for now: his file is laid out differently.
        if (fighter > 0 && fighter < kFighters && file && size >= kFighterFileSize) {
            const Changes changes = LoadChanges(fighter);
            // Not base + file: on Windows the last part of the game's memory lies a little further on.
            Apply(changes, {rex::memory::GuestPtr<uint8_t*>(base, file), kFighterFileSize});
            if (const auto found = changes.find(outfit); found != changes.end()) worn.colours = found->second;
            REXLOG_INFO("[colours] player {}: fighter {}, outfit {}, {} colours changed", player + 1, fighter, outfit,
                        worn.colours.size());
        }
        {
            const std::lock_guard lock(g_mutex);
            g_worn[size_t(player)] = worn;
        }
        __imp__sub_8230A300(ctx, base);
        CheckWorn(player, worn, ctx, base);
        return;
    }
    __imp__sub_8230A300(ctx, base);
}

// (player 0 or 1, 64 two-byte colours out): 1 when it gave a set. A first colour of 0xFFFF means it has none after all.
REX_EXTERN(__imp__sub_82210600);

REX_HOOK_RAW(sub_82210600)
{
    const uint32_t player = ctx.r3.u32, set = ctx.r4.u32;
    __imp__sub_82210600(ctx, base);
    if (player > 1 || !set || uint8_t(ctx.r3.u32) != 1) return;
    uint8_t* const colours = rex::memory::GuestPtr<uint8_t*>(base, set);
    if (colours[0] == 0xFF && colours[1] == 0xFF) return;

    const std::lock_guard lock(g_mutex);
    const Worn& worn = g_worn[player];
    if (worn.fighter != base[kFighterOf + player] || worn.outfit != base[kOutfitOf + player]) return;
    for (const auto& [number, colour] : worn.colours) {
        const uint16_t value = ToGame(colour);  // high byte first here, unlike in the files
        colours[2 * number] = uint8_t(value >> 8);
        colours[2 * number + 1] = uint8_t(value);
    }
}

#endif
