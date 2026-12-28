// The add-ons (DLC) that a player owns: finds the packages of this game in a folder, unpacks them to where the game looks for them, and
// reads their songs. The game has no code for music packs without its title update, so those go to a folder of ours, and music_screen.h
// makes them play (docs/add-ons.md). Standard library only.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace sf3tsoereborn::menu {

// The add-on's title when the file is a package of one for this game.
std::optional<std::string> DlcTitle(const std::filesystem::path& package);
// All of them in a folder and the folders in it, each one once.
std::vector<std::filesystem::path> FindDlc(const std::filesystem::path& folder);

struct DlcResult {
    enum Kind { kInstalled, kThere, kFailed } kind = kFailed;
    std::string title;
    std::string why;  // it failed, in plain words
};
// `data` is the game's data folder. A half-finished copy never takes the place of a good one. The package is only read.
DlcResult InstallDlc(const std::filesystem::path& package, const std::filesystem::path& data);
// The titles of all that's installed.
std::vector<std::string> InstalledDlc(const std::filesystem::path& data);

// The music packs that are installed: 1, 2 or both.
std::vector<int> MusicPacks(const std::filesystem::path& data);
// The folder of one, which goes on top of the game's own files.
std::filesystem::path MusicFolder(const std::filesystem::path& data, int pack);

// The game's list of songs (Sound/MusicTable/Original.bin) and a pack's (DLC_MP_01.bin) are the same kind of file.
struct Song {
    std::string name;     // of the files in Sound/BGM
    uint32_t kind = 0;    // 1: in pieces, NAME_00.xma and on; else one file
    int32_t place = -1;   // the stage, 16 and 17 for the character select, 18 for the main menu, -1 for none
    uint32_t volume = 0, first = 0, last = 0;  // the pieces that repeat
    uint32_t id = 0;
    bool operator==(const Song&) const = default;
};
std::optional<std::vector<Song>> ReadSongs(std::span<const uint8_t> file);
std::vector<Song> GameSongs(const std::filesystem::path& game_files);  // empty when they can't be read
std::optional<std::vector<Song>> MusicPack(const std::filesystem::path& data, int pack);  // nothing when a song of it isn't there
std::vector<uint8_t> WriteSongs(std::span<const Song> songs);
// The game's songs with the pack's in their places. Each stage has three, one for each part of a match.
std::vector<Song> WithPack(std::vector<Song> game, std::span<const Song> pack);

}  // namespace sf3tsoereborn::menu
