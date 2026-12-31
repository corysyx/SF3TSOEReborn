// BUTTON RELEASE on the game's own CONTROLS page (tidy_screens.h puts the row there). It's the same setting as "Button release input" in Esc, Controls:
// that of the player whose controller the page is for.
#pragma once

#include <cstdint>
#include <filesystem>

struct PPCContext;

namespace sf3tsoereborn::menu {

// Where the player's settings are saved
void SaveControlsPageIn(std::filesystem::path settings);

// Right before the game puts a value among those for a screen (0x824D4000), with the same registers: for the CONTROLS page this puts ours there too.
void AddToControlsPage(const PPCContext& asked, uint8_t* base);

}  // namespace sf3tsoereborn::menu
