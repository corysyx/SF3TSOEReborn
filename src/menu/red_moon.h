// Shin Akuma's stage in 3rd Strike: Akuma's own under a red moon. The game has the pictures but not those colours, so ours are made from the green
// ones that it has, by a rule of our own. Nobody needs a disc or any file for it. Standard library only, but for the hook.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace sf3tsoereborn::menu {

inline constexpr std::string_view kRedMoon = "3s-red-moon";  // the stage's id (stage_choice.h)
inline constexpr uint8_t kAkumasStage = 14;
inline constexpr size_t kAkumasColours = 17 * 64 * 2;  // the size of Colors/bg140.bin

// The file's colours, 15 bits each, low byte first. Anything that isn't as long as that file stays as it is.
void MakeRed(std::span<uint8_t> colours);

// For the hook that copies colours (colour_hook.cpp): what the game loads now is Akuma's stage, and the match was picked for the red one.
bool RedMoonLoads();

}  // namespace sf3tsoereborn::menu
