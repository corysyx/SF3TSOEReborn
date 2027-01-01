// The stages of Street Fighter III: New Generation and 2nd Impact in place of one of the game's, made from the player's own Double Impact disc
// (Dreamcast). Each takes the place of Urien's jungle for a match. Only its two pictures and its colours change; the walls, the floor and all that moves stay
// the game's, so a match online isn't touched by it. What there is and how it's made: old_stages_list.h. Standard library only.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "menu/old_stages_list.h"
#include "menu/old_stages_moving.h"

namespace sf3tsoereborn::menu {

using StageBytes = std::vector<uint8_t>;

// A file of the disc, from an image of its third track (2352 bytes a sector, or 2048). `path` as "SFNG2/B0C.PK".
std::optional<StageBytes> FromDisc(const std::filesystem::path& track, std::string_view path);
// The disc's third track in a folder and those in it, by what's in the file and not by its name. Or `folder` is that file itself.
std::optional<std::filesystem::path> FindDisc(const std::filesystem::path& folder);
// Where the disc was when the stages were last made from it: old-stages-disc.txt in the data folder has the file's whole name. AddStages() writes it, so that stages
// which lack something after an update can be made again without asking. Nothing when it was never written or the file has gone.
std::optional<std::filesystem::path> DiscOfLastTime(const std::filesystem::path& data);

// Making the older stages again by itself: once for each version of the stages and each disc. A stage that can't be made from that disc would otherwise
// have all of them made at every start. True when it hasn't been tried, and then it's noted in old-stages-tried.txt in the data folder.
bool FirstTry(const std::filesystem::path& data, const std::filesystem::path& disc);
// Saving a stage swaps its folder for a new one. Where the game was closed between the two steps, the one from before is put back.
void PutBackCutOffStages(const std::filesystem::path& data);

struct StageFiles {
    StageBytes pictures, colours;  // Stage/stage13.ppg and Colors/bg130.bin: how the stage looks as it starts
    StageBytes moving;             // moving.bin (old_stage_moving_file.h); empty when nothing moves
};
std::optional<StageFiles> MakePier(std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game);  // SFNG2/B0C.PK, SFNG2/SF3_2ND.BIN
// Elena's second place in 2nd Impact, by night. Its file isn't on the disc, so this is ours: New Generation's waterfall, which is nearly the same drawing, in the
// colours that 2nd Impact's program still has for it (old_stages_night.h). Not a stage that can be picked: rounds 2 and 3 of `2i-bridge-at-night`.
struct NightSources {
    std::span<const uint8_t> waterfall, first_game;  // SFNG/B09.PK, SFNG/SF3_1ST.BIN
    std::span<const uint8_t> bridge, second_game;    // SFNG2/B08.PK, SFNG2/SF3_2ND.BIN
};
const OldStage& NightWaterfall();
std::optional<StageFiles> MakeNightWaterfall(const NightSources& disc);
// The stage's own file, B*.PK, and the disc's program: SFNG/SF3_1ST.BIN or SFNG2/SF3_2ND.BIN. Nothing when they aren't what they should be.
std::optional<StageFiles> MakeStage(const OldStage& stage, std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game);
// The same with a list of what moves that isn't the stage's own; nullptr: nothing does
std::optional<StageFiles> MakeStage(const OldStage& stage, const MovingStage* moving, std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game);
// Whether its files have a third picture, for what's in front of the fighters: a railing, a post, rain (old_stage_file.h). Also when only another place
// of the same match has something there. By its folder's name; the waterfall at night counts too.
bool HasFrontPicture(std::string_view id);
// What there is to know about it, as stage.txt beside the two files: `name`, `line1` to `line3`, `far` with two 16.16 numbers in hex, and `made`: kMadeNow.
// That goes up when stages made before lack something, so that the player is told to make them again. 2: rounds and K.O.s; 3: the waterfall at night;
// 4: how the parrot lands in 2nd Impact, and what the girl in the shop and the sleeper in the cave do as a round starts in New Generation.
inline constexpr int kMadeNow = 4;
std::string StageText(const OldStage& stage);
StageBytes Pack(std::span<const uint8_t> plain);  // as zlib does

std::filesystem::path StageFolder(const std::filesystem::path& data, std::string_view id);  // goes on top of the game's files
// Makes one, or all of them, from the disc in `folder`. Says what went wrong, in words for the player; empty when it's there. `go_on` is asked
// before each one and stops it with false.
std::string AddStage(const std::filesystem::path& folder, const std::filesystem::path& data, const OldStage& stage);
std::string AddStages(const std::filesystem::path& folder, const std::filesystem::path& data, const std::function<bool(size_t done, size_t all)>& go_on = {});

}  // namespace sf3tsoereborn::menu
