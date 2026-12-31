// What moves on the old stages, as numbers only: which piece of the disc's lists, where, and for how long. old_stages_list.h has what stands
// still. The numbers are from runs of the disc's own program.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "menu/old_stages_list.h"

namespace sf3tsoereborn::menu {

inline constexpr int16_t kNothingShown = -1;

// When something is there, besides `rounds`: `when` in moving.bin (old_stage_moving_file.h). 0: its steps start with the match.
enum : uint8_t {
    kEachRound = 1,    // they start anew with each round
    kDecided = 2,      // they start as the round is decided, by a K.O. or by time, and it isn't there before
    kUntilDecided = 4, // it's gone from then on until the next round
    kFromLoser = 8,    // with kDecided: x counts from where the loser stands then
    kIbukiLost = 16,   // with kDecided or kUntilDecided: only when it's Ibuki who has lost
    kFromCamera = 32   // with kDecided: x counts from the middle of what the camera shows then
};

struct MovingStep {
    uint16_t frames;  // of 1/60 s
    int16_t which;    // a piece of the list, or a place in `boxes`; kNothingShown: gone for now
    int16_t x, y;     // of its own 0, 0 on the picture of 1024 by 512 (of a box: its left upper corner)
    uint8_t scale = 0;  // of 64, for something that comes nearer; 0: that of the whole thing
};
struct MovingBox {    // a part of the disc's sheets, for pictures that move as a whole (flames, water)
    uint8_t sheet;
    int16_t from_x, from_y, wide, high;
};
struct MovingThing {
    uint8_t onto, depth, list;  // as in Thing. A bigger depth than its picture's: behind it, seen through its holes only
    uint16_t row;
    bool mirrored, many_colours, one_row;
    uint8_t rounds;             // bit 0 for round 1, 1 for round 2, 2 for round 3 and later
    std::span<const MovingBox> boxes;  // when it's made of these and not of pieces
    uint16_t again;             // after the last step it goes on with this one
    std::span<const MovingStep> steps;
    uint8_t scale = 64;         // of 64: how big its pieces are drawn, from their own 0, 0. For what's far away or drives off
    uint8_t when = 0;
    // The steps that count for the stage's colours, when not all of them do: each is one of `steps`, at the same place. The rows of colours are
    // chosen for the whole stage at once, so a step more would shift colours everywhere a little. Something that's added later isn't in here.
    std::span<const MovingStep> counted = {};
};
struct MovingStage {
    std::string_view id;                  // OldStage::id
    std::span<const uint16_t> instead;    // places in its recipe's `things` that don't stand there any more, as they're in here now
    std::span<const uint8_t> instead_boxes;  // the same for the recipe's `boxes`: these are covered by boxes that move
    std::span<const MovingThing> things;  // from the back to the front
};

std::span<const MovingStage> FirstMovingStages();   // New Generation: old_stages_moving_ng.cpp
std::span<const MovingStage> SecondMovingStages();  // 2nd Impact: old_stages_moving_2i.cpp
std::span<const MovingStage> MovingStages();        // both

}  // namespace sf3tsoereborn::menu
