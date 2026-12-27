// Runs the game on the fast graphics card on PCs that have two.
#pragma once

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

}  // namespace sf3tsoereborn
