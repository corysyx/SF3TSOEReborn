// Which songs play: for each stage, each old stage, the character select and the main menu one song or several, from anywhere in the game. What is
// chosen, the list of songs that comes of it, and the menu. Standard library only.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "menu/dlc_files.h"
#include "menu/game_sets.h"
#include "menu/music_length.h"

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

// How a place's songs take turns, a new one each match. kRandom: any song of the game, whatever is chosen. kRepeatOne: always the first.
enum class Order : uint8_t { kShuffle, kInOrder, kRandom, kRepeatOne };
enum class Sort : uint8_t { kName, kPlace, kLength };
// What the player likes, in a file of its own: older versions don't know these words, and would lose them with the next change.
struct MusicOptions {
    std::map<std::string, Order, std::less<>> orders;  // by the place's number (the character select's is 16) or the old stage's id
    SongList favourites, never;                        // never: not in kShuffle and kRandom. No song is in both
    bool advanced = false;                             // how the places are shown
    Sort sort = Sort::kName;
    bool operator==(const MusicOptions&) const = default;
};
std::string ToText(const MusicOptions& options);                         // "music-options view=advanced order.14=random never=4:13,2:0:1"
std::optional<MusicOptions> MusicOptionsFrom(std::string_view text);     // nothing when it doesn't begin with that word

// The player's file. A new one is written next to it and takes its place when it's whole, and the one from before stays as "<file>.bak".
bool SaveMusicChoice(const std::filesystem::path& file, const MusicChoice& choice);
struct SavedMusic {
    enum { kNone, kFile, kBackup, kBroken } from = kNone;  // kBroken: there's nothing to read in it, nor in the one from before
    MusicChoice choice;
};
SavedMusic ReadMusicChoice(const std::filesystem::path& file);
bool SaveMusicOptions(const std::filesystem::path& file, const MusicOptions& options);
std::optional<MusicOptions> ReadMusicOptions(const std::filesystem::path& file);  // from the backup when it has to be; nothing: there are none

using MusicPacksSongs = std::map<int, std::vector<Song>>;  // by the number of the set
bool HasMusic(const MusicPacksSongs& packs, int pack, int place);
int OwnSongs(int place);  // where a set has a place's own songs: the character select has two places and one song
// The game's songs that belong to no stage. Left out: the two logos' sounds.
std::vector<Song> OtherSongs(const std::vector<Song>& game);
std::vector<Song> SongsOf(const MusicPacksSongs& packs, const SongRef& ref);  // none: its pack isn't there any more
std::optional<SongRef> FindSong(const MusicPacksSongs& packs, std::string_view name);  // of the two music packs
SongList Playable(const MusicPacksSongs& packs, const SongList& list);
// A fighter's own song in a set, or without a fighter that of a stage by its name. As a set would have it: its pack may not be there.
std::optional<SongRef> SongOfFighter(int set, std::string_view fighter, std::string_view stage);


// Every song that kRandom can pick: all but the short ones, which would only go round and round, and each of two that share a stage by itself
SongList Library(const MusicPacksSongs& packs);

// What a place plays from: its songs that can be heard now. None: its normal song.
struct Plan {
    std::string turns;  // whose turns they are: its own, or those of the place that it's like
    SongList songs;
    Order order = Order::kShuffle;
};
Plan PlanOf(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options, const std::string& place, int like = -1);

// Whose turn it is in each place, and who comes next. Its random numbers are its own.
class Turns {
public:
    explicit Turns(uint32_t seed = 1) : numbers_(seed) {}
    // The songs or the order may have changed. `plays`: it's heard already, as the main menu's is. True: it's another song now.
    bool Sync(const Plan& plan, bool plays = false);
    bool Next(const std::string& place);  // a match begins. True: it's another song now
    std::optional<SongRef> Now(const std::string& place) const;
    std::optional<SongRef> Upcoming(const std::string& place) const;  // in the next match

private:
    struct Turn {
        SongList songs, left;  // left: of kShuffle, before all come again
        Order order = Order::kShuffle;
        std::optional<SongRef> now, next;
        bool heard = false;  // if not, `now` is still to come
    };
    SongRef Pick(Turn& turn, const std::optional<SongRef>& after);
    std::map<std::string, Turn, std::less<>> turns_;
    std::minstd_rand numbers_;
};

// The game's songs, with the chosen ones in their places
std::vector<Song> ChosenSongs(std::vector<Song> game, const MusicPacksSongs& packs, const MusicChoice& choice, const MusicOptions& options = {},
                              const SongList& library = {}, const Turns& turns = Turns());
// One set for all of 3rd Strike's places that it has songs for, or with 0 the normal songs. The old stages keep theirs.
void UseSet(const MusicPacksSongs& packs, int set, MusicChoice& choice, MusicOptions& options);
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
std::string SongTitle(const MusicPacksSongs& packs, const SongRef& ref);  // 3rd Strike's have titles; else the same as SongName
const char* SetLabel(int set);                                            // "Arcade"
std::string SongLabel(const MusicPacksSongs& packs, const SongRef& ref);  // for a line of text: "Kobu, Arcade"

// The same in the list of all songs
struct Picked {
    SongRef ref;
    std::string name, from, who;  // "Kobu", "Japan Suzaku", "Ryu". A pack's songs have no titles: "Japan Suzaku", "Ryu"
    std::string key;              // what it's sorted by: small letters, and "The" doesn't count
    int place = 0;                // where the game, and the stage in it, come in the list
    std::vector<int> seconds;     // of each of its different songs, by the rounds; empty: not known
};

// An old stage that this PC has
struct OldPlace {
    std::string id;
    int game = 0;  // 1 New Generation, 2 2nd Impact, 0 3rd Strike
    std::string name, fighter;
    std::optional<SongRef> normal;  // nothing without the pack: it has Mexico's then
    int like = -1;                  // a place whose song it has as long as nothing is chosen for it: the red moon has Akuma's
    std::string country = {};       // as 3rd Strike calls its stage there, for one that's no fighter's
};

// The menu. The places come first, in groups, simple or advanced: in the simple view left and right change the version of a place's own song, in the
// advanced one a place has rows next to it. Then all songs for one of them, the five sets for "Everything", or where to copy a place's songs to.
class MusicMenu {
public:
    struct Entry {
        std::string name, who;
        std::vector<int> places;  // the character select has two, "Everything" all of them, an old stage none
        std::string old;
        std::optional<SongRef> normal;  // an old stage's
        int like = -1;                  // OldPlace::like
        std::string country;            // OldPlace::country
        bool Everything() const { return places.size() > 2; }
        std::string Key() const { return places.empty() ? old : Everything() ? "" : std::to_string(places[0]); }  // as in MusicOptions::orders
    };
    struct Group {
        std::string name;
        std::vector<Entry> entries;
    };
    enum class Page { kPlaces, kSongs, kSets, kCopy };
    enum class Wish { kNothing, kClose, kSave, kUse, kPlay, kStop };  // kUse: save, and let it be heard
    enum Tab { kAll, kFavourites, kThirdStrike, kSecond, kNew, kOther, kTabs };
    enum Row { kMusicRow, kOrderRow, kRowsHere };  // next to a place, in the advanced view

    // `own`: which set the game's own options say, for the places where nothing is chosen. `turns` is only asked what comes next, and has to stay.
    MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now, const std::array<uint8_t, kMusicPlaces>& own = {}, const std::vector<OldPlace>& old = {},
              const MusicOptions& options = {}, const Turns* turns = nullptr);
    void SetOwn(const std::array<uint8_t, kMusicPlaces>& own) { own_ = own; }
    void SetLengths(const SongLengths& lengths);  // once they're known
    // `buttons` as colours::Presses has them. `held`: what was down before. A song only changes when left or right is pressed anew, so that nobody
    // answers a question by holding on, or changes one while going down the list with a stick.
    Wish Press(uint32_t buttons, uint32_t held = 0);

    Page Shown() const { return page_; }
    const MusicChoice& Choice() const { return choice_; }
    const MusicOptions& Options() const { return options_; }
    bool Advanced() const { return options_.advanced; }
    const std::vector<Group>& Groups() const { return groups_; }
    int InGroup() const { return group_; }
    int At() const { return at_; }
    const Entry& Here() const { return groups_[size_t(group_)].entries[size_t(at_)]; }
    SongList InUse(const Entry& entry) const;  // with the normal song when nothing's chosen; empty: not known
    std::optional<SongRef> Normal(const Entry& entry) const;
    bool Changed(const Entry& entry) const;    // something is chosen for it
    SongList Versions(const Entry& entry) const;  // of its own song, in each set that has it and can play
    bool Own(const Entry& entry, const SongRef& ref) const;
    size_t Replacing() const { return replacing_; }  // left or right once more puts one song in the place of so many; 0: nothing to ask
    int Seen() const { return Advanced() ? 13 : 10; }  // places at once
    int First() const;                         // the first of the places that are seen
    int SetInUse() const;                      // for everything: the set that all have, or -1
    bool Asking() const { return asking_; }    // the same button once more: songs of the player's would be lost

    Order OrderHere(const Entry& entry) const;
    bool CanOrder(const Entry& entry) const;   // it has several songs, or plays any
    std::optional<SongRef> Upcoming(const Entry& entry) const;  // in the next match; nothing: not known
    size_t InRandom() const;                   // how many songs kRandom picks from
    bool InRows() const { return in_rows_; }   // the cursor is next to the place
    int AtRow() const { return at_row_; }

    int Set() const { return set_; }           // for everything: the set that the cursor is on
    bool HasSet(int set) const { return has_[size_t(set)]; }
    Tab AtTab() const { return tab_; }
    const std::vector<Picked>& Rows() const { return rows_; }
    int RowAt() const { return row_; }
    bool Lengths() const { return lengths_; }  // at least one is known
    Sort SortNow() const { return options_.sort == Sort::kLength && !lengths_ ? Sort::kName : options_.sort; }
    bool Favourite(const SongRef& ref) const;
    bool Never(const SongRef& ref) const;      // for the mark: this very song
    std::string NameOf(const SongRef& ref) const { return SongName(packs_, ref); }
    std::string TitleOf(const SongRef& ref) const { return SongTitle(packs_, ref); }
    std::string LabelOf(const SongRef& ref) const { return SongLabel(packs_, ref); }
    const std::optional<SongRef>& Playing() const { return playing_; }

    // Copying: the places of the group that's shown, without the one that's copied and "Everything"
    std::vector<const Entry*> Targets() const;
    int CopyGroup() const { return copy_group_; }
    int CopyAt() const { return copy_at_; }
    bool Ticked(const Entry& entry) const { return ticked_.contains(entry.Key()); }
    size_t Ticks() const { return ticked_.size(); }
    bool OnlyOrder() const { return OrderHere(Here()) == Order::kRandom && Chosen(Here()).empty(); }  // any song: there's no list to copy, and theirs stay
    std::vector<const Entry*> Replaced() const;  // the ticked ones that have something of the player's own

private:
    SongList Chosen(const Entry& entry) const;  // as it was saved, with songs that aren't there now
    SongList Untouched(const Entry& entry) const;  // what it has when nothing's chosen for it
    void Put(const Entry& entry, SongList list);
    bool LikeAny(const Entry& entry) const;
    void PutOrder(const Entry& entry, Order order);
    void Reset(const Entry& entry);
    SongList EachSet(const Entry& entry) const;    // Versions, with those of packs that aren't there
    void ToGroup(int step);
    void ShowSongs(const std::optional<SongRef>& at);  // of the tab, sorted, with the cursor on that one or its stage's
    void Jump(int step);
    Wish ToVersion(int step, bool asked);
    Wish ToOrder(int step);
    Wish Open();
    Wish PressPlaces(uint32_t buttons);
    Wish PressSongs(uint32_t buttons);
    Wish PressSets(uint32_t buttons);
    Wish PressCopy(uint32_t buttons);
    Wish Listen(const SongRef& ref);
    Wish Quiet(Wish other);

    MusicPacksSongs packs_;
    SongList library_;
    std::vector<Picked> all_, rows_;
    std::array<bool, kOtherSongs + 1> has_{};
    std::vector<Group> groups_;
    MusicChoice choice_;
    MusicOptions options_;
    const Turns* turns_;
    std::array<uint8_t, kMusicPlaces> own_;
    std::optional<SongRef> playing_;
    Page page_ = Page::kPlaces;
    Tab tab_ = kAll;
    int group_ = 0, at_ = 0, set_ = 1, row_ = 0, at_row_ = 0, copy_group_ = 0, copy_at_ = 0;
    bool asking_ = false, in_rows_ = false, lengths_ = false;
    size_t replacing_ = 0;
    std::set<std::string, std::less<>> ticked_;  // Entry::Key
};

}  // namespace sf3tsoereborn::menu
