// Puts the player's own colours on the fighters. The game loads a fighter's colour file and then calls 0x8230A300 to copy
// the outfit the player picked from it. The changes go into the loaded file just before that copy, so the game's own files
// on disk never change, and everything after works as it always does.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>

#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>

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

}  // namespace

REX_EXTERN(__imp__sub_8230A300);

// (player 0 or 1, memory block, what kind of colours, a place)
REX_HOOK_RAW(sub_8230A300)
{
    constexpr uint8_t kFighterFile = 1;
    constexpr uint32_t kFighterOf = 0x83430FBC;  // one byte for each player
    constexpr uint32_t kOutfitOf = 0x8343630C;   // the same
    constexpr uint32_t kBlocks = 0x83389B60;     // 12 bytes for each: address, size, state
    constexpr uint32_t kFighterFileSize = 0xE00;

    const auto read = [base](uint32_t at) {
        return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    };
    const int player = int16_t(ctx.r3.u32), block = int16_t(ctx.r4.u32);
    if (uint8_t(ctx.r5.u32) == kFighterFile && (player == 0 || player == 1) && block >= 1) {
        const int fighter = base[kFighterOf + player];
        const uint32_t file = read(kBlocks + 12 * uint32_t(block)), size = read(kBlocks + 12 * uint32_t(block) + 4);
        // Gill (0) is left out for now: his file is laid out differently.
        if (fighter > 0 && fighter < kFighters && file && size >= kFighterFileSize) {
            const Changes changes = LoadChanges(fighter);
            Apply(changes, {base + file, kFighterFileSize});
            const int outfit = base[kOutfitOf + player];
            const auto worn = changes.find(outfit);
            REXLOG_INFO("[colours] player {}: fighter {}, outfit {}, {} colours changed", player + 1, fighter, outfit,
                        worn == changes.end() ? 0 : worn->second.size());
        }
    }
    __imp__sub_8230A300(ctx, base);
}

#endif
