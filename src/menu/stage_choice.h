// More stages on the game's own STAGE SELECT page, after the game's own: the red moon (red_moon.h), which everybody has, and those of New
// Generation and 2nd Impact, the old ones. All of them are called old stages here. The game keeps the stage
// that's shown in one byte. For an old stage that byte has a value of ours, so it's saved, and online wound back and played again, with the
// rest of that page; only as the fight is made does it become the game's stage 13, or 14 for the red moon. stage_plate_hook.cpp ties this to the game.
// Standard library only.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "menu/stage_plate.h"

namespace sf3tsoereborn::menu {

struct StageChoice {
    std::string id;    // of the stage: old_stages_list.h
    PlateLines plate;  // what the page says
};

// The stages that can be picked on this PC, those that are made and whole. The red moon is always there and isn't in this. From any thread. Each time
// that two PCs connect, the friend is told about those that are there at that moment.
void SetStageChoices(std::vector<StageChoice> choices);
// The id of the one that the match being made, or the one that's on, was picked for. Nothing for all of the game's own stages, the jungle too.
// It's known before the game starts to load the stage, and stays for a rematch.
std::optional<std::string> PickedOldStage();
// A bit for each stage that can be picked, for the friend's PC
uint64_t StagesHere();

// Everything from here on is for the hook and the tests.

// The number of a stage, the same on every PC for ever: it's in that byte, and it's the bit in StagesHere. Nothing for one that isn't known.
std::optional<int> NumberOf(std::string_view id);
uint64_t StageBits(const std::vector<StageChoice>& choices);
std::vector<StageChoice> WithRedMoon(std::vector<StageChoice> choices);
uint8_t GamesStageFor(int number);  // the one that it's put on

inline constexpr uint8_t kPlaceOfOldStages = 13, kRandomStage = 20;
inline constexpr uint8_t kFirstOldStage = 0x40;  // and a number, up to 62: the game reads the byte with a sign
inline constexpr int kMostStages = 63;
constexpr bool IsOldStage(uint8_t kept) { return kept >= kFirstOldStage && kept < kFirstOldStage + kMostStages; }
constexpr int OldStageOf(uint8_t kept) { return kept - kFirstOldStage; }
constexpr uint8_t KeepOldStage(int number) { return uint8_t(kFirstOldStage + number); }

// A step to the right or left on that page: RANDOM, the game's stages, then those in `there` (the red moon, 2nd Impact's, New Generation's), and RANDOM again.
struct StageStep {
    uint8_t before;                // what the byte has to be when the game makes its own step
    std::optional<uint8_t> after;  // and what it is then; nothing: what the game made of it
};
StageStep StepBefore(uint8_t now, bool right, uint64_t there);
// What the game's own step came to, for one that began at `now`: past the last of its stages come ours.
uint8_t StepAfter(uint8_t now, bool right, uint8_t games, uint64_t there);

// RANDOM: the game's own stages and those in `there` are one list, and each is as likely as any other. (The game's own draw has 20 numbers and
// makes 18 of 17, which is no stage, so that one comes twice as often.) `number` is any 32 bits: online the one that both PCs' games drew, so
// both get the same stage, and `there` has only what both have. `last` doesn't come again, if there's another. Gives what the byte has for it.
inline constexpr uint8_t kGamesStages = 20, kNoStage = 17;
uint8_t DrawStage(uint32_t number, uint64_t there, std::optional<uint8_t> last = std::nullopt);

}  // namespace sf3tsoereborn::menu
