// The old stages that this PC has: what the STAGE SELECT page offers (stage_choice.h), and which one a match is on.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

// Looks for those that are made and whole, and gives them to the page. As the game starts, and after making them. Any thread.
void LookForOldStages(const std::filesystem::path& data);
size_t OldStagesHere();  // how many
size_t OldStagesThere();  // how many there could be
size_t OldStagesStill();  // how many of those that are here lack something that moves, or another place, until they are made again

struct StageOfMatch {
    int game;  // 1 New Generation, 2 2nd Impact
    std::string_view fighter;
    std::filesystem::path folder;
    std::vector<std::filesystem::path> by_round;  // where round 1, 2, 3 and later are, when that's not all in `folder`
};
// The one that was picked for the match; nothing for the game's own stages.
std::optional<StageOfMatch> OldStageOfMatch();

// Its fighter's song in the music packs: DLC_MP_01 is New Generation's, DLC_MP_02 2nd Impact's. Empty when there's none.
std::string SongOfStage(int game, std::string_view fighter);

}  // namespace sf3tsoereborn::menu
