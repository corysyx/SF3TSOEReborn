// The colour packs (DLC) as the game has them in memory. It reads every pack that's installed and keeps all of them, each in the first free
// place of a table with ten for each fighter: 0 the original colours, 1 a second set of the game's own, then the packs in the order they
// were opened. So a pack is found by the name it gives itself.
#pragma once

#include <cstdint>
#include <optional>

#include "colours/colour_editor.h"

namespace sf3tsoereborn::colours {

uint32_t PacksHere();  // bit 1: the first colour pack, bit 2: the second
// The colours of one of the kLooks that belongs to a pack. Nothing without it.
std::optional<Palette> PackPalette(int fighter, int look);

// A custom look isn't in the game's table. While one is set, this is in the place of the pack: from here on, and its column.
inline constexpr uint32_t kCustomSlot = 0xC0;
// Which of the kLooks a set in the table is, for this outfit; -1: one of the game's that isn't one of them.
int LookOfSlot(uint8_t* base, uint32_t table, int fighter, uint32_t slot, int outfit);

// In the game's table at this address: a pack's place for a fighter, or the other way round. Nothing when it isn't there.
std::optional<uint32_t> SlotOfPack(uint8_t* base, uint32_t table, int fighter, int pack);
std::optional<int> PackOfSlot(uint8_t* base, uint32_t table, int fighter, uint32_t slot);
Palette TablePalette(uint8_t* base, uint32_t table, int fighter, uint32_t slot, int outfit);
uint32_t TableHere(uint8_t* base);  // where it is, or 0

}  // namespace sf3tsoereborn::colours
