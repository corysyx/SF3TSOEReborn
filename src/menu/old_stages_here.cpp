#include "menu/old_stages_here.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <vector>

#include <rex/logging.h>

#include "menu/old_stage_file.h"
#include "menu/old_stages.h"
#include "menu/old_stages_moving.h"
#include "menu/stage_choice.h"

namespace sf3tsoereborn::menu {
namespace {

std::atomic<size_t> g_here = 0, g_still = 0;
std::mutex g_lock;
std::filesystem::path g_data;  // under the lock

}  // namespace

void LookForOldStages(const std::filesystem::path& data)
{
    std::vector<StageChoice> choices;
    std::string bad;
    size_t still = 0;
    for (const OldStage& stage : OldStages()) {
        const auto folder = StageFolder(data, stage.id);
        std::error_code error;
        if (!std::filesystem::exists(folder, error)) continue;
        std::string wrong;
        const auto files = ReadOldStage(folder, wrong);
        const auto pictures = files ? LookThrough(files->pictures) : std::nullopt;
        // The first piers were made without all of the far picture, or without its speed
        if (!pictures || pictures->tiles != kAllTiles || !pictures->speed) {
            bad += " " + std::string(stage.id) + " (" + (files ? "an older one" : wrong) + ")";
            continue;
        }
        // Made before the stages could move
        if (std::ranges::find(MovingStages(), stage.id, &MovingStage::id) != MovingStages().end() && !std::filesystem::exists(folder / "moving.bin", error)) ++still;
        choices.push_back({std::string(stage.id), {std::string(stage.lines[0]), std::string(stage.lines[1]), std::string(stage.lines[2])}});
    }
    REXLOG_INFO("[stages] {} of {} old stages can be picked{}{}", choices.size(), OldStages().size(), bad.empty() ? "" : "; to be made again:", bad);
    g_here = choices.size();
    g_still = still;
    if (still) REXLOG_INFO("[stages] {} stand still until they're made again", still);
    {
        const std::lock_guard hold(g_lock);
        g_data = std::filesystem::absolute(data);
    }
    SetStageChoices(std::move(choices));
}

size_t OldStagesHere() { return g_here; }
size_t OldStagesThere() { return OldStages().size(); }
size_t OldStagesStill() { return g_still; }

std::optional<StageOfMatch> OldStageOfMatch()
{
    const auto id = PickedOldStage();
    if (!id) return {};
    const auto all = OldStages();
    const auto stage = std::ranges::find(all, std::string_view(*id), &OldStage::id);
    if (stage == all.end()) return {};
    const std::lock_guard hold(g_lock);
    return StageOfMatch{stage->game, stage->fighter, StageFolder(g_data, stage->id)};
}

// Which is whose was found by comparing each with the songs on a Double Impact disc, whose program has a list of the fighters' songs. The two
// packs have all of them, played a little slower and lower.
std::string SongOfStage(int game, std::string_view fighter)
{
    struct Own { std::string_view fighter, first, second; };
    constexpr Own kOwn[] = {
        {"Alex", "NYC_A", "NYC_A"},   {"Ken", "SHI_A", "NYC_B"},    {"Ryu", "SHI_A", "SHI_A"},   {"Sean", "BRA_A", "BRA_A"},   {"Oro", "BRA_B", "BRA_B"},
        {"Yun", "HON_A", "HON_A"},    {"Yang", "HON_A", "HON_B"},   {"Dudley", "LON_A", "LON_A"}, {"Necro", "ROS_A", "ROS_A"}, {"Ibuki", "KYO_A", "KYO_A"},
        {"Elena", "AFR_A", "AFR_A"},  {"Gill", "GRE_A", "GRE_A"},   {"No fighter", "GRE_A", {}},  {"Hugo", {}, "GEM_A"},       {"Urien", {}, "MEX_A"},
        {"Akuma", {}, "YAM_A"},
    };
    const auto own = std::ranges::find(kOwn, fighter, &Own::fighter);
    if (own == std::end(kOwn) || (game != 1 && game != 2)) return {};
    const auto song = game == 1 ? own->first : own->second;
    return song.empty() ? std::string() : (game == 1 ? "DLC_MP_01_" : "DLC_MP_02_") + std::string(song);
}

}  // namespace sf3tsoereborn::menu
