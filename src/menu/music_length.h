// How long the game's songs are, from the start of each of their files. Standard library only.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "menu/dlc_files.h"

namespace sf3tsoereborn::menu {

inline constexpr size_t kXmaHead = 60;  // so much of a file is read
// Nothing for what isn't one of the game's sound files: XMA, or plain sound as menu/plain_song.h writes it
std::optional<double> XmaSeconds(std::span<const uint8_t> head);

// In seconds by the song's name; one with a file missing isn't in it. `folders` have a Sound/BGM each. It opens some hundreds of files, so not on
// the game's own thread.
using SongLengths = std::map<std::string, int, std::less<>>;
SongLengths LengthsOf(const std::map<int, std::vector<Song>>& packs, const std::vector<std::filesystem::path>& folders);

}  // namespace sf3tsoereborn::menu
