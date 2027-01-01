// The two files of an old stage as the game takes them in place of stage 13's, and what we add to one of them: how fast its far picture moves.
// Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace sf3tsoereborn::menu {

// How far the far picture goes for each dot that the near one goes, 65536 for as far
struct FarSpeed {
    int32_t x = 0xC000, y = 0xE000;  // stage 13's own
    bool operator==(const FarSpeed&) const = default;
};
// How much further than stage 13's the far picture has to go, from where the near one is and where it began. A fight there begins at 512. All other screens
// (who won, who lost, picking a fighter) have 0 there and still draw things on the far picture's layer, like the winner and what he says: those stay where they are.
struct FarStep {
    int across = 0, up = 0;
    bool operator==(const FarStep&) const = default;
};
FarStep FarShift(FarSpeed speed, FarStep now, FarStep began);

// The game stops reading a .ppg at "pEND" and never looks at what comes after it. These 16 bytes go right behind it: "oSTG", the speed across,
// the speed up (both with the big end first), how deep the picture in front of the fighters is (0: there's none), and three zeros.
inline constexpr size_t kFarMark = 16;
std::array<uint8_t, kFarMark> FarMark(FarSpeed speed, uint8_t front = 0);

// Depths are the old games' own, and this game's too: a bigger one is further back. The far picture has 94, the near one 84, and the fighters of this
// game 48 (0x58 of their records). What the old games have at 2 to 23 (a railing, a post, rain) is in front of whoever fights; nothing of theirs is
// between that and 67.
inline constexpr uint8_t kFightersDepth = 48, kUsualFront = 20;

struct StagePictures {
    int tiles = 0;
    std::vector<uint32_t> starts;   // where each tile's piece is
    std::optional<FarSpeed> speed;  // when the 16 bytes are there
    uint8_t front = 0;              // the depth of the third picture, the one in front of the fighters; 0: the file has none
};
// Nothing when the pieces don't end with "pEND" inside `file`: the game would read on into memory and crash.
std::optional<StagePictures> LookThrough(std::span<const uint8_t> file);

// All of the tiles that two layers can have (32 and 30), and those of stage 13's own file, which the first piers have too. A stage with something in front
// of the fighters has a third picture right after: what of the near one is in front, on tiles of its own, as many as the near one has.
inline constexpr int kAllTiles = 62, kOwnTiles = 57, kFrontTiles = 30;
// Whether it's all that an old stage needs: both pictures whole, and the third one if and only if the 16 bytes say so
bool IsWhole(const StagePictures& pictures);
// What the game sets aside, by a list of its own and not by the size of the file. A longer one would be written over what lies behind it.
inline constexpr size_t kPicturesRoom = 300116, kColoursRoom = 8192;

struct OldStageFiles {
    std::vector<uint8_t> pictures, colours;
};
// Stage/stage13.ppg and Colors/bg130.bin of a folder: both, and such that the game can take them. Otherwise nothing, and `wrong` says why.
std::optional<OldStageFiles> ReadOldStage(const std::filesystem::path& folder, std::string& wrong);

}  // namespace sf3tsoereborn::menu
