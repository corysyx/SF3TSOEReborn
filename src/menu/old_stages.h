// A stage of Street Fighter III: 2nd Impact in place of one of the game's, made from the player's own Double Impact disc (Dreamcast). A first
// test: Ken's San Francisco pier in place of Urien's jungle. Only its two pictures and its colours change; the walls, the floor and all that
// moves stay the game's, so a match online isn't touched by it. Standard library only.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

using StageBytes = std::vector<uint8_t>;

// A file of the disc, from an image of its third track (2352 bytes a sector, or 2048). `path` as "SFNG2/B0C.PK".
std::optional<StageBytes> FromDisc(const std::filesystem::path& track, std::string_view path);
// The disc's third track in a folder and those in it, by what's in the file and not by its name
std::optional<std::filesystem::path> FindDisc(const std::filesystem::path& folder);

struct StageFiles {
    StageBytes pictures, colours;  // Stage/stage13.ppg and Colors/bg130.bin
};
std::optional<StageFiles> MakePier(std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game);  // SFNG2/B0C.PK, SFNG2/SF3_2ND.BIN
StageBytes Pack(std::span<const uint8_t> plain);  // as zlib does

std::filesystem::path PierFolder(const std::filesystem::path& data);  // goes on top of the game's files
// The first ones that were made (30 December) had no end mark, and the game crashed as the fight began. Puts it there.
void MendPier(const std::filesystem::path& data);
// Whether its far picture has all 32 tiles, as those made from 31 December on. old_stages_hook.cpp tells the game.
bool PierIsWhole(const std::filesystem::path& data);
bool HasPier(const std::filesystem::path& data);
bool PierOn(const std::filesystem::path& data);  // it's there, and the player wants it
void UsePier(const std::filesystem::path& data, bool on);  // from the next start of the game on
// Says what went wrong, in words for the player; empty when it's there.
std::string AddPier(const std::filesystem::path& folder, const std::filesystem::path& data);

}  // namespace sf3tsoereborn::menu
