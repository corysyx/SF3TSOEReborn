// Runs the game on the fast graphics card on PCs that have two.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace sf3tsoereborn {

// Windows keeps a graphics choice per program, as text like "GpuPreference=2;" (2 = high performance).
// Returns the text to save, or nothing when a choice is already there: the player's own choice always wins.
inline std::optional<std::wstring> FastCardPreference(std::wstring_view saved) {
  if (saved.find(L"GpuPreference=") != std::wstring_view::npos) return std::nullopt;
  std::wstring text(saved);
  if (!text.empty() && text.back() != L';') text += L';';
  return text + L"GpuPreference=2;";
}

// Call before anything touches graphics. The first time the game runs from a folder on Windows, this saves the choice
// and starts the game again, because Windows only reads it when a program starts. Does nothing on other systems.
void UseFastGraphicsCard();

// How many MB of pictures the engine may keep on the graphics card, for a card with that much memory (0: not known). By itself it stops at 768,
// which the HD menu pictures go over. It then lets go of old ones, and for a frame shows one of those where the game has put a fighter since:
// red squares, or nothing. At most half of the card, and no more than the engine takes.
constexpr int PictureRoom(uint64_t card_mb)
{
    if (!card_mb) return 1536;
    const uint64_t half = card_mb / 2;
    return half < 768 ? 768 : half > 6144 ? 6144 : int(half);
}

// Of the card with the most, in MB; 0 where that can't be told
uint64_t GraphicsMemory();

}  // namespace sf3tsoereborn
