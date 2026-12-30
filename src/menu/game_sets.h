// The three sets of 3rd Strike's songs that are among the game's own files, for the music menu: as in the arcade, arranged (as on the
// Dreamcast), and the Online Edition's own. The game's list has the last two; of the arcade's it has the files alone. Standard library only.
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <vector>

#include "menu/dlc_files.h"

namespace sf3tsoereborn::menu {

enum SongSet : int { kGamesOption, kNewGeneration, kSecondImpact, kArcade, kArranged, kOnlineEdition };  // the first: what the game's own options say
inline constexpr int kSongSets = 5;  // that can be chosen: 1 to 5. 1 and 2 are the music packs

std::vector<Song> ArrangedSongs(std::span<const Song> game);
std::vector<Song> OnlineEditionSongs(std::span<const Song> game);
bool IsOnlineEditions(const Song& song);
// Three of its songs have a piece with nothing in it, which would be a gap. Those are copied to data/music/arcade without it, once.
// Nothing when a file isn't there.
std::optional<std::vector<Song>> ArcadeSongs(const std::filesystem::path& game_files, const std::filesystem::path& data);
std::filesystem::path ArcadeFolder(const std::filesystem::path& data);  // goes on top of the game's files

}  // namespace sf3tsoereborn::menu
