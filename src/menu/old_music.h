// The music of Street Fighter III: New Generation and 2nd Impact that the two music packs don't have: openings' and fights' jingles, the endings, the
// staff rolls, the bonus game. Made on the player's PC from their own Double Impact disc (Dreamcast), as the old stages are, into data/music/old, and
// listed in the music menu under "Other music". Without the files nothing is different. Only this PC hears them: nothing of it is part of a match.
//
// On the disc a song is SFNG/M1NN.ADP or SFNG2/M2NN.ADP (NN in hex): no header, one byte for each stereo sample, the left channel in its high half,
// Yamaha's 4-bit ADPCM, played at 37296 samples a second. Where a song repeats from is in the disc's program: a list with 36 bytes for each song.
// docs/add-ons.md has how that was found. Standard library only.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "menu/dlc_files.h"
#include "menu/plain_song.h"

namespace sf3tsoereborn::menu {

struct OldSong {
    int game;          // 1 New Generation, 2 2nd Impact
    int number;        // NN of its file
    const char* name;  // as the menu says it
    bool brief;        // a few seconds: not for RANDOM, where it would only go round and round
};
std::span<const OldSong> OldSongs();  // those that the packs don't have, in the order of the disc's sound test
const char* OldGameName(int game);    // "New Generation"
// Its number in the set of other music (SongRef::from, Song::place): after the game's own, which end at 63
constexpr int OldSongPlace(const OldSong& song) { return (song.game == 1 ? 100 : 140) + song.number; }
const OldSong* OldSongAt(int place);                // nullptr: not one of them
std::string OldSongFile(const OldSong& song);       // in Sound/BGM, without what follows the name: "OLD_NG_14"
std::string OldSongOnDisc(const OldSong& song);     // "SFNG/M114.ADP"

inline constexpr uint32_t kDiscRate = 37296;

// Both channels, left first
std::vector<int16_t> DecodeDiscSong(std::span<const uint8_t> file);

// Twice as loud: the disc's songs are (-21 dB on average, the packs' -15). The few loudest samples are bent instead of cut off, so nothing crackles.
int16_t Louder(int16_t sample);

// From where a song repeats, in bytes of its file; nothing: it's heard once, or the program doesn't know it
struct DiscLoop {
    uint32_t start = 0;
    bool operator==(const DiscLoop&) const = default;
};
// `program` is SFNG/SF3_1ST.BIN or SFNG2/SF3_2ND.BIN (both have both games' songs), `file` as "m114.adp", `size` that of the song's file:
// when the list says another size it isn't the list that we know, and nothing is taken from it.
std::optional<DiscLoop> LoopOnDisc(std::span<const uint8_t> program, std::string_view file, size_t size);

// What the game gets for one song (plain_song.h writes the files). One that repeats: pieces, the start of the repeat on a cut. One that's heard once:
// one file when it's short, up to 20 seconds, which is as big as the game's own biggest files (3.5 MB). A longer one in pieces that repeat as a
// whole: the game reads a file whole and holds two, and nobody has tried it with one of 8 MB. In a menu's or a stage's place such a song would begin
// again at its end anyway (music_choice.cpp).
inline constexpr size_t kOnceSeconds = 20;
PlainSong MakeOldSong(std::span<const uint8_t> file, const std::optional<DiscLoop>& loop);
std::vector<std::string> FilesOf(const Song& song);  // in Sound/BGM: "OLD_NG_14.xma", or "OLD_2I_1B_00.xma" and on

std::filesystem::path OldMusicFolder(const std::filesystem::path& data);  // goes on top of the game's files
// Those that are made and whole, for the game's list; their `place` is OldSongPlace
std::vector<Song> OldMusicHere(const std::filesystem::path& data);
inline constexpr uint64_t kOldMusicRoom = 260u << 20;  // what making them needs on the disk: they are about 210 MB
// Makes all of them. `disc` gives a file of the disc by its path there, as old_stages.h reads them ("SFNG2/M21B.ADP"), or nothing. Says what went
// wrong, in words for the player; empty when they're there. `go_on` is asked before each one and stops it with false. All or none: they're made
// beside what's there and put in its place at the end, so a disc that can't be read, a full disk or stopping leaves everything as it was.
using DiscFile = std::function<std::optional<std::vector<uint8_t>>(std::string_view path)>;
inline constexpr const char* kOldMusicStopped = "Stopped. Nothing was changed.";
std::string AddOldMusic(const DiscFile& disc, const std::filesystem::path& data, const std::function<bool(size_t done, size_t all)>& go_on = {},
                        uint64_t room = kOldMusicRoom);
// The player doesn't want them any more. They only count as gone from now on: the running game still has them in its lists, and may ask for one or be
// playing it. RemoveOldMusic takes the files away as the game starts the next time, before it looks for them.
bool DropOldMusic(const std::filesystem::path& data);
bool OldMusicDropped(const std::filesystem::path& data);
bool RemoveOldMusic(const std::filesystem::path& data);  // false: they're still there

}  // namespace sf3tsoereborn::menu
