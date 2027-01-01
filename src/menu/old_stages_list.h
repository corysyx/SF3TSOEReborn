// The stages of New Generation and 2nd Impact that can be made from a Double Impact disc, and how: only numbers, no pictures. old_stages.cpp
// does the work.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace sf3tsoereborn::menu {

// The game moves two pictures: a far one, and a near one that goes along with the fighters. The old games had up to three, and some things moved
// at speeds between them. Each goes into the one of the two that it's nearest to.
enum : uint8_t { kFar = 0, kNear = 1 };

// A part of the disc's sheets of 1024 by 1024, and where it goes on the picture of 1024 by 512
struct Box {
    uint8_t onto;        // kFar or kNear
    uint8_t depth;       // more is further back
    uint8_t layer;       // which picture of the disc's it's from: 1 far, 2 near, 3 the furthest
    int16_t x, y, wide, high;
    uint8_t sheet;
    int16_t from_x, from_y;
};
// One of the file's lists of pieces: something that the disc's game draws by itself
struct Thing {
    uint8_t onto, depth, list;
    uint16_t which;      // in that list
    int16_t x, y;        // of its own 0, 0
    uint16_t row;        // goes on top of each piece's own row of colours
    bool mirrored;
    bool many_colours;   // 256 to a row, and packed another way
    bool one_row;        // `row` is that of all its pieces: one has a wrong one on the disc
};
// Colours in the disc's program: rows of 64. `sum` finds them on a disc that has them elsewhere.
struct ColourRows {
    uint32_t at;
    uint16_t first, rows;
    uint64_t sum;
};
// Where the disc has nothing and a mirrored edge isn't good enough: a part of the finished picture that goes into holes, or over what's there
enum : uint8_t {
    kMirrored = 1,
    kUpsideDown = 2,
    kOver = 4,   // over what's there, and not only into holes
    kOval = 8,   // only what's in the biggest oval of the part, so that it gets no straight edges
    kClear = 16  // makes a hole, for the far picture to be seen
};
struct Copy {
    uint8_t onto;
    int16_t x, y, wide, high, from_x, from_y;
    uint8_t how;
};

struct Recipe {
    std::string_view file;  // in SFNG or SFNG2
    uint8_t set;            // a file can have several sets of pictures
    std::span<const Box> boxes;
    std::span<const Thing> things;  // from the back to the front
    std::span<const ColourRows> colours;
    std::span<const Copy> copies;
    uint16_t known_square, known_row;  // a square of the picture that has the colours of one row, to find them by; 0, 0: not known
    int16_t left, right;               // where the near picture ends; what's beyond is a mirrored strip
    bool whole;                        // the strip has the things on it too, since they are the picture here
};

struct OldStage {
    // 0 to 62, for good: online, each player's game says which stages it has as a set of these. A new stage gets a number that was never used, and
    // one that's taken out takes its number with it.
    int number;
    std::string_view id;  // its folder's name
    int game;             // 1 New Generation, 2 2nd Impact
    std::string_view fighter, name;
    std::array<std::string_view, 3> lines;  // for the plate before a match
    uint32_t far_x, far_y;                  // how fast the far picture moves, as 16.16
    Recipe recipe;
};

std::span<const OldStage> OldStages();

// The old games change some places between rounds. Each place is a whole folder of its own, made like a stage's; one that's only for this isn't in OldStages().
struct RoundPlaces {
    std::string_view id;                    // the stage that's picked
    std::array<std::string_view, 3> shown;  // the folders in round 1 (always `id` itself), round 2, and from round 3 on. Three times itself: it's as in its first round in all.
};
std::span<const RoundPlaces> AllRoundPlaces();

// Its fighter's song in the music packs: DLC_MP_01 is New Generation's, DLC_MP_02 2nd Impact's. Empty when there's none.
std::string SongOfStage(int game, std::string_view fighter);

}  // namespace sf3tsoereborn::menu
