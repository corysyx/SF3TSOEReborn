// A row of colours that the game has put on the graphics card: where its dots are, and how they can be written. Each row is a texture of its own,
// made by 0x823714A0: 256 by 1, of which only the first colours count. It fills it from the file through 0x82382E60, four bytes a colour:
// see-through, red, green, blue.
//
// A write has to come from the thread that draws, between two pictures: see menu/old_stage_moving_here.cpp. The engine is told of it by hand.
#pragma once

#include <cstdint>
#include <optional>

#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>
#include <rex/thread/mutex.h>

namespace sf3tsoereborn::menu {

inline constexpr uint32_t kPage = 0x1000;
inline constexpr uint32_t kHow = 0x1C;  // of a texture: how the graphics card is told about it
// By a row's number, what the game made for it: 0x4C bytes each, the first a pointer to where the texture is. Nothing while the number is free.
inline constexpr uint32_t kRowsMade = 0x83333460, kRowMade = 0x4C, kMostRowsMade = 1088;

inline uint32_t WordAt(const uint8_t* base, uint32_t address)
{
    const auto* at = rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), address);
    return uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | at[3];
}

// How the graphics card is told about a texture. The dots' address has the format below it.
struct Told {
    uint32_t dots, format, lines, size;
};
inline Told HowTold(const uint8_t* base, uint32_t texture)
{
    const uint32_t place = WordAt(base, texture + kHow + 4);
    return {place & ~(kPage - 1), place & 0xFF, WordAt(base, texture + kHow), WordAt(base, texture + kHow + 8)};
}

// The same memory without the engine's guard, which would take a write for the game's own and a read for nothing at all
inline uint8_t* WithoutGuard(uint32_t address)
{
    auto* memory = REX_KERNEL_MEMORY();
    const uint32_t physical = memory->GetPhysicalAddress(address);
    return physical == UINT32_MAX ? nullptr : memory->TranslatePhysical(physical);
}

// Before the write, with the exact place: by itself the engine would take everything around it, up to 256 KB, for changed too
inline void TellOfWrite(uint32_t address, uint32_t length)
{
    REX_KERNEL_MEMORY()->TriggerPhysicalMemoryCallbacks(rex::thread::global_critical_region::AcquireDirect(), address, length, true, true);
}

struct Row {
    uint32_t dots = 0;          // as the game writes to it
    uint8_t* memory = nullptr;  // the same without the engine's guard
};
// Nothing unless it's a texture just as the game makes a row's
inline std::optional<Row> RowOfColours(const uint8_t* base, uint32_t number)
{
    if (!number || number > kMostRowsMade) return {};
    const uint32_t made = WordAt(base, kRowsMade + kRowMade * number), texture = made ? WordAt(base, made) : 0;
    if (!texture) return {};
    const Told how = HowTold(base, texture);
    // 8 bits each of see-through, red, green, blue, the big end first; 256 by 1
    if ((how.lines & 0xFFC00003) != (8u << 22 | 2) || how.format != 0x86 || how.size != 255) return {};
    const Row row{how.dots, WithoutGuard(how.dots)};
    if (!row.memory) return {};
    return row;
}

}  // namespace sf3tsoereborn::menu
