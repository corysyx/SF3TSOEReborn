#include "menu/old_stages_here.h"

#include <algorithm>
#include <atomic>
#include <fstream>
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

const RoundPlaces* PlacesOf(std::string_view id)
{
    const auto all = AllRoundPlaces();
    const auto places = std::ranges::find(all, id, &RoundPlaces::id);
    return places == all.end() ? nullptr : &*places;
}

int MadeBy(const std::filesystem::path& folder)
{
    std::ifstream in(folder / "stage.txt");
    for (std::string word; in >> word;)
        if (int number = 0; word == "made" && in >> number) return number;
    return 1;
}

}  // namespace

void LookForOldStages(const std::filesystem::path& data)
{
    PutBackCutOffStages(data);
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
        if (!pictures || !IsWhole(*pictures) || !pictures->speed) {
            bad += " " + std::string(stage.id) + " (" + (files ? "an older one" : wrong) + ")";
            continue;
        }
        // Made by a version that didn't have all of it yet
        const RoundPlaces* places = PlacesOf(stage.id);
        const auto missing = [&](std::string_view id) { return !std::filesystem::exists(StageFolder(data, id) / "Stage" / "stage13.ppg", error); };
        // Or without what's in front of the fighters, which is a third picture in the same file. Every place of a match has to have it then.
        const auto no_front = [&](std::string_view id) {
            std::string none;
            const auto other = id == stage.id ? files : ReadOldStage(StageFolder(data, id), none);
            const auto look = other ? LookThrough(other->pictures) : std::nullopt;
            return HasFrontPicture(id) && look && !look->front;
        };
        if (MadeBy(folder) < kMadeNow || (std::ranges::find(MovingStages(), stage.id, &MovingStage::id) != MovingStages().end() && !std::filesystem::exists(folder / "moving.bin", error)) ||
            (places && std::ranges::any_of(places->shown, missing)) || no_front(stage.id) || (places && std::ranges::any_of(places->shown, no_front)))
            ++still;
        choices.push_back({std::string(stage.id), {std::string(stage.lines[0]), std::string(stage.lines[1]), std::string(stage.lines[2])}});
    }
    REXLOG_INFO("[stages] {} of {} old stages can be picked{}{}", choices.size(), OldStages().size(), bad.empty() ? "" : "; to be made again:", bad);
    g_here = choices.size();
    g_still = still;
    if (still) REXLOG_INFO("[stages] {} are from an older version and lack something until they're made again", still);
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
    StageOfMatch match{stage->game, stage->fighter, StageFolder(g_data, stage->id), {}};
    if (const RoundPlaces* places = PlacesOf(stage->id))
        for (const std::string_view id : places->shown) match.by_round.push_back(StageFolder(g_data, id));
    return match;
}

}  // namespace sf3tsoereborn::menu
