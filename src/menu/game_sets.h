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

// A song of the game that is one file with a loop inside: its start, and then the part that goes round. As one file the game can only begin it
// again at its very start. Measured on the file with this size and this mark (FileMark); samples as in menu/xma_pieces.h.
struct OneFileLoop {
    uintmax_t size;
    uint64_t mark;
    uint32_t from, length;
};
// `whole` as the game's list would have it, or, when its file in `game_files` is the one that was measured, as two pieces of our own under
// `name` in ArcadeFolder(data): made from the player's file, written once, and looked at again at each start. Kind 1, and piece 1 repeats.
Song WithLoop(const Song& whole, const OneFileLoop& loop, const std::string& name, const std::filesystem::path& game_files,
              const std::filesystem::path& data);

}  // namespace sf3tsoereborn::menu
