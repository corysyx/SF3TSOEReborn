// A part of one of the game's XMA songs as a file of its own, which the game plays like one of its pieces. Standard library only.
//
// A song that is one file can only begin again at its very start (docs/add-ons.md, "One file with a loop inside"). Where such a file has a start
// and then a part that goes round, the two are written as pieces `_00` and `_01` on the player's PC, from the player's own file, and the song's
// entry in the game's list says "in pieces, 1 repeats". Nothing is decoded or encoded: whole frames are copied, so what's heard is the same to the
// sample.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace sf3tsoereborn::menu {

inline constexpr uint32_t kXmaFrame = 512;     // samples in a frame: a part begins on one
inline constexpr uint32_t kXmaStep = 128;      // and the game counts what it plays of a file in steps of this many samples

// `length` samples from sample `from`, counted as they're heard: 0 is the first sample that the game plays of the whole file. `from` has to be a
// multiple of kXmaFrame, `length` of kXmaStep and not 0. Nothing when the file isn't XMA2 as the game's songs are, or hasn't got that much.
std::optional<std::vector<uint8_t>> XmaPart(std::span<const uint8_t> file, uint32_t from, uint32_t length);

// A song's start and the part that goes round
struct XmaPieces {
    std::vector<uint8_t> start, round;
};
// After sample `from + length - 1` comes sample `from`. Nothing as above, and when a piece would be shorter than a second: the game only asks
// for the next piece when one begins, and it has to be read before that one ends.
std::optional<XmaPieces> LoopPieces(std::span<const uint8_t> file, uint32_t from, uint32_t length);

// A number for a file's bytes (FNV-1a), to know a file that was measured from any other of the same size
uint64_t FileMark(std::span<const uint8_t> file);

}  // namespace sf3tsoereborn::menu
