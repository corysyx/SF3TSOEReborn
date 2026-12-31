// Two things that the pier needs from the game while it's in place of the jungle (stage 13). Pictures only: neither touches the fight.
//
// The jungle has one more picture standing between its two (from Stage/bg07.bin), and in the pier's colours that's a scrap of odd dots beside
// the boat. The object stays, with its number and all that it does, since online both PCs keep the same list; only its drawing is left out.
//
// The pier's far picture has five tiles more than the jungle's that it takes the place of. The game's table of which there are is in the part of
// its memory that can't be written to, so that is opened for as long as the stage loads.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <cstdint>
#include <cstring>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

namespace {

constexpr uint32_t kStage = 0x83388E63;     // a byte
constexpr uint32_t kFarTiles = 0x8210226C;  // of stage 13, a bit for each of the 32, the first on top
constexpr uint32_t kOfTheJungle = 0xFFFFFF38, kAll = 0xFFFFFFFF;
constexpr int kTiles = 62;  // in a file of ours with all of them; the jungle's has 57, and so have the first piers

// The files that the game has in its memory: where, how long, which kind, and whether the place is taken
constexpr uint32_t kFiles = 0x83389B60, kFile = 12, kPlaces = 64;
constexpr uint8_t kPictures = 0x12;

// Of an object
constexpr uint32_t kGroup = 8, kNumber = 9;
constexpr uint8_t kScenery = 0, kStandingPicture = 5;
constexpr uint32_t kStoreInUse = 0x83389F00;  // which of the places for drawn pictures is in use, and within one where that begins
constexpr uint32_t kStoreStart = 0x48;

bool g_pier = false;  // only the game's own thread uses it

uint8_t* At(uint8_t* base, uint32_t address) { return rex::memory::GuestPtr<uint8_t*>(base, address); }
uint32_t Read(const uint8_t* at) { return uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | at[3]; }

// Counted in what the game has loaded and not in the file: the player can make the stage again while the game runs.
int Tiles(uint8_t* base)
{
    for (uint32_t i = 1; i < kPlaces; ++i) {
        const uint8_t* file = At(base, kFiles + kFile * i);
        if (!file[11] || file[10] != kPictures) continue;
        const uint32_t start = Read(file), length = Read(file + 4);
        int tiles = 0;
        for (uint64_t at = 0; start && at + 8 <= length; ++tiles) {
            const uint8_t* piece = At(base, start + uint32_t(at));
            if (std::memcmp(piece, "pTEX", 4)) break;
            const uint32_t size = Read(piece + 4);
            if (size < 8) break;
            at += (uint64_t(size) + 3) / 4 * 4;
        }
        return tiles;
    }
    return 0;
}

bool Write(uint8_t* base, uint32_t value)
{
    auto* heap = REX_KERNEL_MEMORY()->LookupHeap(kFarTiles);
    if (!heap || !heap->Protect(kFarTiles, 4, rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite)) return false;
    for (int i = 0; i < 4; ++i) At(base, kFarTiles)[i] = uint8_t(value >> (24 - 8 * i));
    heap->Protect(kFarTiles, 4, rex::memory::kMemoryProtectRead);
    return true;
}

}  // namespace

// (): takes the stage's pictures out of the file that's loaded
REX_EXTERN(__imp__sub_822CD028);

REX_HOOK_RAW(sub_822CD028)
{
    g_pier = *At(base, kStage) == 13 && Read(At(base, kFarTiles)) == kOfTheJungle && Tiles(base) == kTiles;
    const bool told = g_pier && Write(base, kAll);
    if (told) {
        REXLOG_INFO("[stages] the pier, with all its tiles");
    } else if (g_pier) {
        REXLOG_ERROR("[stages] couldn't tell the game about the pier's tiles");
    }
    __imp__sub_822CD028(ctx, base);
    if (told) Write(base, kOfTheJungle);
}

// (place for drawn pictures, object, 0): draws a piece of scenery. Its one caller, 0x822EF190, doesn't look at what it returns.
REX_EXTERN(__imp__sub_822FFC70);

REX_HOOK_RAW(sub_822FFC70)
{
    const uint8_t* object = At(base, ctx.r4.u32);
    if (!g_pier || *At(base, kStage) != 13 || object[kGroup] != kScenery || object[kNumber] != kStandingPicture) return __imp__sub_822FFC70(ctx, base);
    // The first thing that it does, and the only one that the game keeps for a match online
    const uint32_t store = ctx.r3.u32 + kStoreStart;
    for (int i = 0; i < 4; ++i) At(base, kStoreInUse)[i] = uint8_t(store >> (24 - 8 * i));
}

#endif
