// data/stages/<id>/moving.bin: what the stage's pictures are without what moves, and all pictures of what moves. Little end first throughout.
// The game shows the still stage without this file. While playing, the parts of the two pictures that change are put together anew from this and
// written over the game's own tiles; nothing of it is in what's kept for a match online.
//
//   "oMOV", u32 version (1 to 3), u32 length of the rest unpacked, then the rest as one zlib stream:
//   u8 rows[2][32 * 64]       for each square of 16 by 16 (far, near; from the left upper one, line by line): its row of 64 colours in bg130.bin
//   u16 still[2][512 * 1024]  the two pictures without what moves, 1555 as in bg130.bin (0: nothing there)
//   u8 front[512 * 1024 / 8]  only in version 3: a bit for each dot of the near `still` (the lowest for the first of eight) that's in front of the fighters
//   u16 count, then of each picture of something: u16 wide, u16 high, u16 dots[wide * high]  (0: nothing there; already mirrored, colours final)
//   u16 count, then of each thing, from the back to the front: u8 onto (0 far, 1 near), u8 behind (1: only seen through the holes of `still`; in version 3
//     also 2: in front of the fighters, and 3: each of its dots is in front where `front` says so, for what's drawn once more over something that passed),
//     u8 rounds (bits: first, second, all later ones), u8 when, u16 again, u16 steps, and of each step: u16 frames, i16 picture (-1: none), i16 left, i16 top
//     on the 1024 by 512 picture
//
// In front of the fighters (version 3, and only with a stage13.ppg that has the third picture, old_stage_file.h): the game draws that picture over them,
// and it moves with the near one. It has whatever dot of the near picture is on top and in front, and nothing elsewhere, so a railing is drawn twice: on the
// near picture as always, and once more in front. A square of it has the near one's row of colours, or no box in its tile when nothing is ever in front there.
//
// `when` is 0 in version 1. Its bits:
//   0x03  the steps start: 0 with the match, 1 with each round, 2 as a round is decided (K.O., both at once, or time over), and it isn't there before
//   0x04  it's gone from when the round is decided until the next one; not together with a start of 2
//   0x08  `left` counts from where the loser stood then (from the middle between the two when nobody won)
//   0x10  it comes, or goes, only when Ibuki lost; with a start of 2 or with 0x04
//   0x20  `left` counts from the middle of what could be seen then. 0x08 or 0x20, not both, only with a start of 2 and on the near picture.
//
// The rows of a square are chosen so that every colour that's ever on it is in its row, or one that's as near as can be. They have to be those of
// the squares in stage13.ppg, and `still` has to have all that's on that picture and doesn't move, also what the game's tiles make necessary.
//
// Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace sf3tsoereborn::menu {

inline constexpr int kLayers = 2, kLayerWide = 1024, kLayerHigh = 512, kSquareSide = 16, kSquaresAcross = 64, kSquaresOfLayer = 2048;
inline constexpr int kTileSide = 128, kTilesOfLayer = 32;  // 8 by 4
// The two pictures, and as a third set of tiles what of the near one is in front of the fighters. Squares and tiles count on through all three.
inline constexpr int kFarOne = 0, kNearOne = 1, kFrontOne = 2, kTileSets = 3;
inline constexpr size_t kMostOfMoving = 64 << 20;          // unpacked; what's bigger isn't one of ours

// A time in a match, in ticks of 1/60 s
struct StageMoment {
    uint32_t tick = 0;                // since the match began
    int round = 0;                    // from 0 on
    uint32_t in_round = 0;            // since the round began
    std::optional<uint32_t> decided = std::nullopt;  // since it was decided, if it is
    int loser = kLayerWide / 2;       // where the loser stood then, on the near picture
    int camera = kLayerWide / 2;      // and the middle of what could be seen of it
    bool ibuki_lost = false;
};

// Puts the pictures together. The numbers of colours are what the game's tiles have: a byte a dot, a place in the square's row, 0 for "nothing there".
class MovingPictures {
public:
    // The stage's three files as they are: moving.bin, stage13.ppg and bg130.bin. Nothing when they're broken or don't belong together, and `wrong` says why.
    // Without a moving.bin (empty) it's the still stage.
    static std::optional<MovingPictures> Read(std::span<const uint8_t> moving, std::span<const uint8_t> pictures, std::span<const uint8_t> colours,
                                              std::string& wrong);

    // Only what's different is put together anew. Changed() are then the squares that look different from before; the first time, from stage13.ppg.
    // A square is 2048 * layer + 64 * line + column, and layer 2 is what's in front of the fighters.
    void Go(const StageMoment& moment);
    void Go(uint32_t tick, int round) { Go(StageMoment{.tick = tick, .round = round, .in_round = tick}); }
    std::span<const uint16_t> Changed() const { return changed_; }
    void Again();  // back to stage13.ppg, as if just read

    const uint8_t* Square(uint16_t square) const;  // its first dot; the next line is kLayerWide further
    std::array<uint8_t, kTileSide * kTileSide> Tile(int layer, int tile) const;  // as stage13.ppg has it unpacked

    size_t Things() const { return things_.size(); }
    std::array<bool, kTileSets * kTilesOfLayer> TilesTouched() const;  // the only ones that can ever change
    bool HasFront() const { return has_front_; }  // stage13.ppg has the third picture
    // Which step a thing is at, or -1. For tests.
    int StepOf(size_t thing, uint32_t tick) const;

private:
    struct Picture {
        int wide, high;
        size_t dots;  // where they begin in `dots_`
    };
    struct Step {
        uint32_t until;  // the tick after its last
        int16_t picture, left, top;
    };
    enum Start : uint8_t { kWithMatch, kWithRound, kDecided };
    enum Front : uint8_t { kBehindFighters, kInFront, kAsStill };
    struct Thing {
        uint8_t onto;
        bool behind;
        Front front;
        uint8_t rounds;
        Start start;
        bool ends, by_loser, by_camera, for_ibuki;
        uint16_t again;
        std::vector<Step> steps;
        int now = -1;   // the step that's shown
        int apart = 0;  // and how far to the right
    };
    struct Box { int left, top, right, bottom; };

    bool ReadMoving(std::span<const uint8_t> moving, std::string& wrong);
    Box Around(const Thing& thing, int step) const;  // cut off at the picture's edges
    template <class What> void EachSquare(const Thing& thing, int step, What&& what) const;
    void PutTogether(uint16_t square);  // into `changed_` if it looks different now, and so its square in front of the fighters
    bool FrontStill(size_t dot) const { return front_still_[dot / 8] >> (dot % 8) & 1; }  // a dot of the near picture
    uint8_t Number(uint8_t row, uint16_t dot);

    std::vector<uint8_t> rows_;             // of each square of all three; 0xFF where the game has no tile, or the tile no box
    std::vector<uint8_t> front_still_;      // a bit for each dot of the near `still_`
    bool has_front_ = false;
    std::vector<uint16_t> still_, dots_;    // both layers; all pictures
    std::vector<Picture> pictures_;
    std::vector<Thing> things_;
    std::vector<uint16_t> colours_;         // 64 rows of 64
    std::vector<uint8_t> shown_, own_;      // the numbers of all three: now, and as the tiles came
    std::array<std::unique_ptr<std::array<uint8_t, 0x8000>>, 64> numbers_;  // of each colour in a row, 0: not looked for yet
    std::vector<uint8_t> marked_;           // squares to put together
    std::vector<uint16_t> touched_;         // all where something ever is
    std::vector<uint16_t> to_do_, changed_;
    bool begun_ = false;
};

}  // namespace sf3tsoereborn::menu
