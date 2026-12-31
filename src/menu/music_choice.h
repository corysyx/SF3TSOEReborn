// Which songs play: for each stage, each old stage, the character select and the main menu one song or several, from anywhere in the game. What is
// chosen, the list of songs that comes of it, and the menu. Standard library only.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "menu/dlc_files.h"
#include "menu/game_sets.h"

namespace sf3tsoereborn::menu {

inline constexpr int kMusicPlaces = 19;  // Song::place: 16 stages, two for the character select, the main menu
inline constexpr int kOtherSongs = 6;    // after the five sets: the bonus games, the endings and so on. Song::place is their number there

// One line of the song list
struct SongRef {
    uint8_t set = 0;   // a SongSet, or kOtherSongs
    uint8_t from = 0;  // whose song it is: a place, or a song's number
    uint8_t part = 0;  // 0: as that stage has them, each round its own. Else only its first, second, ...
    // Not the default one: Microsoft's library of 2026 (14.51) searches such types by their size, and stops at one of 3 bytes: "unexpected size".
    constexpr bool operator==(const SongRef& other) const { return set == other.set && from == other.from && part == other.part; }
};
using SongList = std::vector<SongRef>;  // with more than one it's a playlist: another one each match

struct MusicChoice {
    std::array<SongList, kMusicPlaces> places;    // empty: the normal song
    std::map<std::string, SongList, std::less<>> old;  // by the old stage's id
    bool operator==(const MusicChoice&) const = default;
};
std::string ToText(const MusicChoice& choice);       // "0=1 14=3:13,4:0 ng-hot-spring=2:4". A set alone is the place's own song of it, as in older versions
MusicChoice MusicChoiceFrom(std::string_view text);  // what can't be read is left out

using MusicPacksSongs = std::map<int, std::vector<Song>>;  // by the number of the set
bool HasMusic(const MusicPacksSongs& packs, int pack, int place);
int OwnSongs(int place);  // where a set has a place's own songs: the character select has two places and one song
// The game's songs that belong to no stage. Left out: the two logos' sounds.
std::vector<Song> OtherSongs(const std::vector<Song>& game);
std::vector<Song> SongsOf(const MusicPacksSongs& packs, const SongRef& ref);  // none: its pack isn't there any more
std::optional<SongRef> FindSong(const MusicPacksSongs& packs, std::string_view name);  // of the two music packs
SongList Playable(const MusicPacksSongs& packs, const SongList& list);

// Whose turn it is in each playlist: all of them once, in any order, then again. Never the same one twice in a row.
class Turns {
public:
    size_t Now(const std::string& place, size_t songs) const;
    void Next(const std::string& place, size_t songs, uint32_t random);

private:
    struct Turn {
        size_t songs = 0, now = 0;
        std::vector<size_t> left;
    };
    std::map<std::string, Turn> turns_;
};

// The game's songs, with the chosen ones in their places
std::vector<Song> ChosenSongs(std::vector<Song> game, const MusicPacksSongs& packs, const MusicChoice& choice, const Turns& turns = {});
// The same, with one place's songs for good: an old stage's
std::vector<Song> WithSongs(std::vector<Song> game, int place, std::vector<Song> songs);
// The place whose song has this number in the game's list, or -1
int PlaceOfSong(const std::vector<Song>& game, uint32_t number);
const char* SetName(int set);

// A song as the menu lists it
struct SongRow {
    SongRef ref;
    std::string name, about;
};
std::vector<SongRow> SongRows(const MusicPacksSongs& packs, int set);
std::string SongName(const MusicPacksSongs& packs, const SongRef& ref);  // in short, with its set

// An old stage that this PC has
struct OldPlace {
    std::string id;
    int game = 0;  // 1 New Generation, 2 2nd Impact, 0 3rd Strike
    std::string name, fighter;
    std::optional<SongRef> normal;  // nothing without the pack: it has Mexico's then
    int like = -1;                  // a place whose song it has as long as nothing is chosen for it: the red moon has Akuma's
};

// The menu: first the places, in groups; then the songs for one of them, in groups too. "Everything" has only the five sets.
class MusicMenu {
public:
    struct Entry {
        std::string name, who;
        std::vector<int> places;  // the character select has two, "Everything" all of them, an old stage none
        std::string old;
        std::optional<SongRef> normal;  // an old stage's
        int like = -1;                  // OldPlace::like
    };
    struct Group {
        std::string name;
        std::vector<Entry> entries;
    };
    enum class Page { kPlaces, kSongs, kSets };
    enum class Wish { kNothing, kClose, kSave, kUse, kPlay, kStop };  // kUse: save, and let it be heard
    static constexpr int kRows = 9;  // the places are in two columns
    static constexpr std::array<int, kOtherSongs> kSetOrder{kArcade, kArranged, kOnlineEdition, kSecondImpact, kNewGeneration, kOtherSongs};

    // `own`: which set the game's own options say, for the places where nothing is chosen
    MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now, const std::array<uint8_t, kMusicPlaces>& own = {}, const std::vector<OldPlace>& old = {});
    void SetOwn(const std::array<uint8_t, kMusicPlaces>& own) { own_ = own; }
    Wish Press(uint32_t buttons);  // of colours::Presses

    Page Shown() const { return page_; }
    const MusicChoice& Choice() const { return choice_; }
    const std::vector<Group>& Groups() const { return groups_; }
    int InGroup() const { return group_; }
    int At() const { return at_; }
    const Entry& Here() const { return groups_[size_t(group_)].entries[size_t(at_)]; }
    SongList InUse(const Entry& entry) const;  // with the normal song when nothing's chosen; empty: not known
    std::optional<SongRef> Normal(const Entry& entry) const;
    bool Changed(const Entry& entry) const;    // something is chosen for it
    int SetInUse() const;                      // for everything: the set that all have, or -1
    bool Asking() const { return asking_; }    // Y once more puts everything back

    int Set() const { return set_; }           // the group of songs, 1 to 6; or for everything the set that the cursor is on
    bool HasSet(int set) const { return !rows_[size_t(set)].empty(); }
    const std::vector<SongRow>& Rows() const { return rows_[size_t(set_)]; }
    int Row() const { return row_; }
    std::string NameOf(const SongRef& ref) const { return SongName(packs_, ref); }
    const std::optional<SongRef>& Playing() const { return playing_; }

private:
    SongList Chosen(const Entry& entry) const;  // as it was saved, with songs that aren't there now
    SongList Untouched(const Entry& entry) const;  // what it has when nothing's chosen for it
    void Put(const Entry& entry, SongList list);
    void ToGroup(int step);
    void ToSet(int step);
    Wish PressPlaces(uint32_t buttons);
    Wish PressSongs(uint32_t buttons);
    Wish PressSets(uint32_t buttons);
    Wish Listen(const SongRef& ref);
    Wish Quiet(Wish other);

    MusicPacksSongs packs_;
    std::array<std::vector<SongRow>, kOtherSongs + 1> rows_;
    std::vector<Group> groups_;
    MusicChoice choice_;
    std::array<uint8_t, kMusicPlaces> own_;
    std::optional<SongRef> playing_;
    Page page_ = Page::kPlaces;
    int group_ = 0, at_ = 0, set_ = 1, row_ = 0;
    bool asking_ = false;
};

}  // namespace sf3tsoereborn::menu
