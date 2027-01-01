// A song as plain 16-bit sound in a file that the game plays under its own `Sound/BGM/<name>.xma` names. Standard library only.
//
// The game never looks at the kind of sound in a song's file: its loader (sub_824B77D8) copies the `fmt ` chunk as it is, and its XAudio2 has a voice
// for plain sound next to the one for XMA. So nothing has to be encoded, and nothing of the game is changed. docs/add-ons.md, "Plain songs".
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace sf3tsoereborn::menu {

inline constexpr uint32_t kSongRate = 44100;    // what the game's own songs have; its music goes through a mixer made for this rate
inline constexpr uint32_t kMostPieces = 27;     // the game has the names _00 to _1A, and reads past its table for more
inline constexpr size_t kPlainHead = 80;        // bytes before the first sample

// Stereo sound, left and right in turn, so two numbers are one sample here.
using Sound = std::vector<int16_t>;

// The whole of one file: RIFF, a `fmt ` chunk of 0x34 bytes as the game's loader copies it, `data` with the high byte of each number first (the
// Xbox 360's order; the other way round plays as noise). An odd number at the end is left out.
std::vector<uint8_t> PlainFile(std::span<const int16_t> stereo);

// How many samples a file from PlainFile holds, for the menu's lengths; nothing for anything else. `head` is the file's first 60 bytes or more.
std::optional<uint32_t> PlainSamples(std::span<const uint8_t> head);

// `to - from` samples of `stereo` (which has `rate` samples a second) as `count` samples at the game's rate, so with a step of (to - from) / count.
// `from` and `to` may have fractions; outside the sound is silence. A step of 1 copies.
Sound Resampled(std::span<const int16_t> stereo, double from, double to, size_t count);

// Where a song goes round: after sample `to` comes sample `from`, in samples of the sound as it's handed in.
struct Loop {
    uint64_t from = 0, to = 0;
};

struct PlainSong {
    std::vector<std::vector<uint8_t>> pieces;  // <name>_00.xma, <name>_01.xma ... (PieceName)
    uint32_t first = 0, last = 0;               // for the game's list of songs, kind 1: the pieces that repeat
    uint32_t samples = 0;                       // once through, at the game's rate
};
// Cuts a song into pieces for a list entry of kind 1: the game plays 0 to `last` and then `first` to `last` for ever, each piece right behind the one
// before it. Without a loop, or with one that makes no sense, the whole song repeats. `rate` is what `stereo` has; the pieces have kSongRate.
// Nothing for no sound or a rate that can't be.
std::optional<PlainSong> PlainPieces(std::span<const int16_t> stereo, double rate, std::optional<Loop> loop = {});

// "_00" to "_1A", as the game puts them behind a song's name
std::string PieceName(uint32_t piece);

}  // namespace sf3tsoereborn::menu
