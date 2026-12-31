#include "menu/stage_choice.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "menu/red_moon.h"

namespace sf3tsoereborn::menu {
namespace {

constexpr int kRedMoonsNumber = 33;

// In the order of the page. The numbers go between PCs, so they're for good: the same as in old_stages_list.cpp (the host tests compare the two).
// A new stage gets one that was never used, up to 62.
struct Known { std::string_view id; int number; };
constexpr Known kKnown[] = {
    {kRedMoon, kRedMoonsNumber},
    // 2nd Impact
    {"2i-new-york-roof", 18}, {"san-francisco", 19}, {"2i-snowy-hot-spring", 20}, {"2i-hong-kong-street", 21}, {"2i-antique-shop", 22},
    {"2i-london", 23}, {"2i-laboratory-train", 24}, {"2i-beer-fair", 25}, {"2i-ninja-village", 26}, {"2i-bridge-at-night", 27},
    {"2i-hermit-cave", 28}, {"2i-sao-paulo", 29}, {"2i-desert-ruins", 30}, {"2i-egypt-shrine", 31}, {"2i-fuji-retreat", 32},
    // New Generation
    {"ng-new-york-alley", 0}, {"ng-new-york-christmas", 1}, {"ng-ryu-village", 2}, {"ng-hot-spring", 3}, {"ng-hong-kong-street", 4},
    {"ng-antique-shop", 5}, {"ng-london-night", 6}, {"ng-london-dusk", 7}, {"ng-laboratory", 8}, {"ng-beer-fair", 9}, {"ng-beer-fair-closed", 10},
    {"ng-ninja-village-day", 11}, {"ng-ninja-village-dusk", 12}, {"ng-ninja-village-night", 13}, {"ng-hanging-bridge", 14}, {"ng-waterfall", 15},
    {"ng-hermit-cave", 16}, {"ng-burning-ruins", 17},
};

constexpr bool EachHasItsOwn()
{
    uint64_t seen = 0;
    for (const Known& stage : kKnown) {
        if (stage.number < 0 || stage.number >= kMostStages || (seen >> stage.number & 1)) return false;
        seen |= uint64_t{1} << stage.number;
    }
    return true;
}
static_assert(EachHasItsOwn());

std::vector<uint8_t> List(uint64_t there)
{
    std::vector<uint8_t> list;
    for (const Known& stage : kKnown)
        if (there >> stage.number & 1) list.push_back(KeepOldStage(stage.number));
    return list;
}

}  // namespace

std::optional<int> NumberOf(std::string_view id)
{
    const auto found = std::ranges::find(kKnown, id, &Known::id);
    return found == std::end(kKnown) ? std::nullopt : std::optional(found->number);
}

uint64_t StageBits(const std::vector<StageChoice>& choices)
{
    uint64_t bits = 0;
    for (const StageChoice& choice : choices)
        if (const auto number = NumberOf(choice.id)) bits |= uint64_t{1} << *number;
    return bits;
}

std::vector<StageChoice> WithRedMoon(std::vector<StageChoice> choices)
{
    choices.insert(choices.begin(), {std::string(kRedMoon), {"JAPAN", "RED MOON", "SHIN AKUMA THIRD STRIKE"}});
    return choices;
}

uint8_t GamesStageFor(int number) { return number == kRedMoonsNumber ? kAkumasStage : kPlaceOfOldStages; }

// The game's step from RANDOM always works, whatever its own place in its list is, so each of ours is made of one from there: that way it also
// makes its sound.
StageStep StepBefore(uint8_t now, bool right, uint64_t there)
{
    const auto list = List(there);
    if (list.empty()) return {IsOldStage(now) ? kRandomStage : now, std::nullopt};
    if (now == kRandomStage) return {now, right ? std::nullopt : std::optional(list.back())};
    if (!IsOldStage(now)) return {now, std::nullopt};
    const auto at = std::ranges::find(list, now);
    if (at == list.end()) return {kRandomStage, kRandomStage};  // one that isn't in the list any more
    if (right) return {kRandomStage, at + 1 == list.end() ? kRandomStage : at[1]};
    return {kRandomStage, at == list.begin() ? std::nullopt : std::optional(at[-1])};  // left of RANDOM is the last of the game's
}

uint8_t StepAfter(uint8_t now, bool right, uint8_t games, uint64_t there)
{
    const StageStep step = StepBefore(now, right, there);
    if (step.after) return *step.after;
    const auto list = List(there);
    return right && step.before != kRandomStage && games == kRandomStage && !list.empty() ? list.front() : games;
}

uint8_t DrawStage(uint32_t number, uint64_t there, std::optional<uint8_t> last)
{
    std::vector<uint8_t> all;
    for (uint8_t stage = 0; stage < kGamesStages; ++stage)
        if (stage != kNoStage) all.push_back(stage);
    std::ranges::copy(List(there), std::back_inserter(all));
    if (last) std::erase(all, *last);  // the others stay as likely as each other
    return all[number % all.size()];
}

}  // namespace sf3tsoereborn::menu
