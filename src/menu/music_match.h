// The music of one match: whose theme comes first, what training plays instead, and the song of the page after a match. Decided once, as the game
// asks for the match's first song, from what the game says then. Only this PC hears it, and nothing here is part of the fight. Standard library
// only; the game's side is in music_screen.cpp.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "menu/music_choice.h"

namespace sf3tsoereborn::menu {

inline constexpr uint32_t kWinSong = 54;  // "55_Win" in the game's list: the page after a match asks for it (sub_82387F30)
enum FightMode : int { kArcadeMode, kVersusMode, kOnlineMode, kTrainingMode, kParryTrainingMode, kReplayMode };  // the game's byte at 0x83435412

// What the game says as a match's first song is asked for
struct MatchFacts {
    int mode = kVersusMode;
    int first = -1, second = -1;    // the two fighters, by the game's numbers
    std::optional<int> own;         // in a match online: which of the two is played on this PC; nothing when watching
    int human = -1, computer = -1;  // arcade: the player's side and the computer's
    bool two = false;               // two people play: in arcade somebody joined
    bool operator==(const MatchFacts&) const = default;
};
// Which of the two is mine, 0 or 1: online my own side, in arcade the human against the computer. Nothing: both or neither (two on one PC, a replay,
// watching, training, or numbers that make no sense), and then player 1 comes first.
std::optional<int> MineOf(const MatchFacts& facts);

// What a match plays by, kept until the next one begins
struct MatchMusic {
    int place = -1;   // whose songs in the game's list the match has: the stage's, or in arcade against Q his
    std::string key;  // that place as the choice knows it: its number, or the id of the old stage that the match is on
    int like = -1;    // as in PlanOf
    bool training = false;              // training and parry training: the songs chosen for training come first
    std::vector<std::string> fighters;  // whose themes count, mine first (ThemesOf); with MusicOptions::theirs MatchPlan turns them round
    bool operator==(const MatchMusic&) const = default;
};
MatchMusic MusicOf(const MatchFacts& facts, int place, std::string_view key, int like = -1);

// In this order: training's songs in training, the first fighter's theme that can be heard where the place lets themes in (mine, or with the
// player's option PLAY: THEIRS the other one's; two on one PC: player 1's, or player 2's), the place's songs or
// playlist. No songs: its normal song.
Plan MatchPlan(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options,
               const MatchMusic& match);
// The page after a match. Its turns are its own, also with a playlist that stages have: it's heard at another time than they are.
Plan WinPlan(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options);
// The game's songs with the chosen one where "55_Win" is. That page's song is heard once, and so is a chosen one that is by nature (CONTINUE,
// GAME OVER, and 55_Win itself, which stays just as it is); any other goes round until the page is over. No songs: as it was.
std::vector<Song> WithWinSong(std::vector<Song> game, const MusicPacksSongs& packs, const std::vector<Song>& songs);

// A match begins with this plan: its songs move on, and so do those that are heard after it (the character select's, the main menu's, the page's
// after a match). Each once, also when two of them share their turns. True: some song is another one now.
bool NextMatch(Turns& turns, const Plan& plan);

// The song of a round is asked for while that very number still plays and goes round (training starts over): the game lets it go on then, so
// nothing may change under it, and no turn moves. `asked` and `heard` are the game's numbers, `round`: what plays was begun as one that goes round.
constexpr bool GoesOn(uint32_t asked, uint32_t heard, bool round) { return round && asked == heard; }
// The page after a match is over, and its song could go on. Arcade and versus fade the music out themselves then; after a match online and a
// replay nothing does, so there a chosen song is stopped. Never the game's own: that one ends by itself.
constexpr bool StopsAfterWin(int mode, bool chosen) { return chosen && mode != kArcadeMode && mode != kVersusMode; }

}  // namespace sf3tsoereborn::menu
