#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include "colours/pack_looks.h"

#include <string>

#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "colours/fighters.h"

namespace sf3tsoereborn::colours {
namespace {

constexpr uint32_t kPlayers = 0x83358608;                  // the list of players
constexpr uint32_t kUsers = 0x08, kUsersEnd = 0x0C;        // in it, the list of those who are signed in on this PC
constexpr uint32_t kTableOf = 0x2E6B10;                    // of one of them: where his table of colours is
constexpr uint32_t kSlots = 10, kPackName = 0xA04, kNameLength = 0x10, kNameRoom = 0x14;

// Not base + at: on Windows the last part of the game's memory lies a little further on.
uint32_t Read(uint8_t* base, uint32_t at)
{
    const uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(base, at);
    return uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
}
uint32_t SetsAt(uint8_t* base, uint32_t table, int fighter, uint32_t slot) { return Read(base, table + 4 * (kSlots * uint32_t(fighter) + slot)); }

std::string NameOf(uint8_t* base, uint32_t sets)
{
    const uint32_t at = sets + kPackName, length = Read(base, at + kNameLength), room = Read(base, at + kNameRoom);
    if (length == 0 || length > 32) return {};
    const auto* const text = rex::memory::GuestPtr<const char*>(base, room < 16 ? at : Read(base, at));
    return {text, length};
}

uint8_t* Memory()
{
    auto* const kernel = rex::system::kernel_state();
    return kernel && kernel->memory() ? kernel->memory()->virtual_membase() : nullptr;
}

}  // namespace

std::optional<uint32_t> SlotOfPack(uint8_t* base, uint32_t table, int fighter, int pack)
{
    if (pack == 0) return 0;
    if (!table || fighter < 0 || fighter >= kFighters) return std::nullopt;
    const std::string name = "DLC_CP" + std::to_string(pack);
    for (uint32_t slot = 1; slot < kSlots; ++slot)
        if (const uint32_t sets = SetsAt(base, table, fighter, slot); sets && NameOf(base, sets) == name) return slot;
    return std::nullopt;
}

std::optional<int> PackOfSlot(uint8_t* base, uint32_t table, int fighter, uint32_t slot)
{
    if (slot == 0) return 0;
    for (int pack = 1; pack < kPacks; ++pack)
        if (SlotOfPack(base, table, fighter, pack) == slot) return pack;
    return std::nullopt;
}

int LookOfSlot(uint8_t* base, uint32_t table, int fighter, uint32_t slot, int outfit)
{
    if (slot >= kCustomSlot) return slot < kCustomSlot + uint32_t(kLooksEach) ? kCustomPack * kLooksEach + int(slot - kCustomSlot) : -1;
    const auto pack = PackOfSlot(base, table, fighter, slot);
    return pack && outfit < LooksOf(fighter, *pack) ? *pack * kLooksEach + outfit : -1;
}

Palette TablePalette(uint8_t* base, uint32_t table, int fighter, uint32_t slot, int outfit)
{
    Palette palette{};
    const uint32_t sets = SetsAt(base, table, fighter, slot);
    if (!sets) return palette;
    for (int i = 1; i < kColours; ++i)
        palette[size_t(i)] = FromFull(rex::memory::GuestPtr<const uint8_t*>(base, sets + uint32_t(kFullSize) * uint32_t(outfit) + 4 * uint32_t(i)));
    return palette;
}

uint32_t TableHere(uint8_t* base)
{
    const uint32_t players = base ? Read(base, kPlayers) : 0;
    if (!players) return 0;
    const uint32_t first = Read(base, players + kUsers), end = Read(base, players + kUsersEnd);
    uint32_t any = 0;
    for (uint32_t at = first; first && at < end && at < first + 4 * 16; at += 4) {
        const uint32_t user = Read(base, at), table = user ? Read(base, user + kTableOf) : 0;
        if (!table) continue;
        if (SlotOfPack(base, table, 1, 1) || SlotOfPack(base, table, 1, 2)) return table;
        any = table;
    }
    return any;
}

uint32_t PacksHere()
{
    uint8_t* const base = Memory();
    const uint32_t table = TableHere(base);
    uint32_t packs = 0;
    for (int pack = 1; table && pack < kPacks; ++pack)
        if (SlotOfPack(base, table, 1, pack)) packs |= 1u << pack;
    return packs;
}

std::optional<Palette> PackPalette(int fighter, int look)
{
    uint8_t* const base = Memory();
    const uint32_t table = TableHere(base);
    const int pack = look / kLooksEach;
    const auto slot = pack > 0 && pack < kPacks ? SlotOfPack(base, table, fighter, pack) : std::nullopt;
    if (!slot) return std::nullopt;
    return TablePalette(base, table, fighter, *slot, look % kLooksEach);
}

}  // namespace sf3tsoereborn::colours

#else

#include "colours/pack_looks.h"

namespace sf3tsoereborn::colours {
uint32_t PacksHere() { return 0; }
std::optional<Palette> PackPalette(int, int) { return std::nullopt; }
}  // namespace sf3tsoereborn::colours

#endif
