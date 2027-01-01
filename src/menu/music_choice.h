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
// Songs with a name, for any number of places: a change counts in all of them.
struct Playlist {
    std::string id, name;  // the id: a number
    SongList songs;        // as they were picked, with those that aren't there now
    bool operator==(const Playlist&) const = default;
};
// A fighter's own music, wherever the match is: songs, or a playlist. Only this PC hears it.
struct Theme {
    SongList songs;    // as they were picked, with those that aren't there now
    std::string list;  // or a playlist, by its id: then it has no songs of its own
    Order order = Order::kShuffle;  // never kRandom: that would be any song
    bool Empty() const { return songs.empty() && list.empty(); }
    bool operator==(const Theme&) const = default;
};
// What the player likes, in a file of its own: older versions don't know these words, and would lose them with the next change.
struct MusicOptions {
    std::map<std::string, Order, std::less<>> orders;  // by the place's number (the character select's is 16) or the old stage's id
    SongList favourites, never;                        // never: not in kShuffle and kRandom. No song is in both
    bool advanced = false;                             // how the places are shown
    Sort sort = Sort::kName;
    std::vector<Playlist> playlists;
    std::map<std::string, std::string, std::less<>> plays;  // which playlist a place has, by its id: one of these or a ready-made one. It has no songs of its own then
    std::map<std::string, Theme, std::less<>> themes;      // by the fighter (FighterKey)
    std::set<std::string, std::less<>> no_themes;          // the places that keep their own music, whoever fights there; as in `orders`
    std::set<std::string, std::less<>> with_themes;        // of the places that keep it unless the player says otherwise (Q's), those where he did
    bool theirs = false;                                   // both fighters have a theme: the other one's plays. Two on one PC: player 2's
    std::string setup;                                     // the setup that all this is, for when the setups' file is older. Empty: not said
    bool operator==(const MusicOptions&) const = default;
};
std::string ToText(const MusicOptions& options);                         // "music-options view=advanced order.14=random never=4:13,2:0:1 list.1=RYU_MIX/3:4,5:4 use.4=1
                                                                         //  theme.ryu=3:4,5:4 theme.ken=list:1 theme-order.ryu=in-order theme-off.14=1 theme-on.13=1 both=theirs setup=MY_MUSIC/"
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

// A setup: what plays where, under a name. The player has up to 20, and one of them is in use: every change in the menu is a change to that one.
// The playlists themselves, the favourites, "never play", the view and the sorting belong to no setup: all share them. (music_setups.h)
inline constexpr size_t kMostSetups = 20;
inline constexpr const char* kFirstSetup = "MY MUSIC";  // what the one is called that everybody has
struct MusicSetup {
    std::string name;  // as a playlist's: capitals, digits and a few signs, up to 20
    MusicChoice choice;
    MusicOptions options;           // only a setup's part counts (SetupPart); a friend's file has all of it
    std::vector<std::string> more;  // lines of a newer version: kept and written back as they are, never understood
    bool operator==(const MusicSetup&) const = default;
};
struct MusicSetups {
    std::vector<MusicSetup> setups;  // no two with one name
    std::string current;             // the one in use; empty: none
    bool operator==(const MusicSetups&) const = default;
};

// The playlists (music_lists.cpp)
inline constexpr size_t kMostPlaylists = 30, kNameLength = 20;
struct ReadyMade {
    const char *id, *name, *about;
};
const std::array<ReadyMade, 5>& ReadyMades();  // they can't be changed
std::string NameFrom(std::string_view text);   // as a name can be: capitals, digits and a few signs, not too long. Empty: nothing is left
SongList PlaylistSongs(const SongList& library, const MusicOptions& options, std::string_view id);  // the ready-made ones are made of the library's
std::string PlaylistName(const MusicOptions& options, std::string_view id);

// What a place plays from: its songs that can be heard now. None: its normal song.
struct Plan {
    std::string turns;  // whose turns they are: its own, or those of the place that it's like. The stages with one playlist share them, so it goes on from stage to stage
    SongList songs;
    Order order = Order::kShuffle;
};
Plan PlanOf(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options, const std::string& place, int like = -1);

// Music that belongs to no stage, by the same words as an old stage's id: what training has instead of its stage's, and the page after a match.
inline constexpr const char *kTrainingMusic = "training", *kWinMusic = "win-screen";
// A fighter by the game's number, as the themes are saved: "ryu", "chun-li". Empty: there's none with that number.
std::string_view FighterKey(int fighter);
// Whether the fighters' themes count in a place. Against Q in the arcade mode (13) his own song stays, unless the player turned them on there.
bool ThemesOn(const MusicOptions& options, std::string_view place);
// Whose theme comes first. `mine`: which of the two is played on this PC alone, 0 or 1, as online or against the computer. Without that it's player 1's.
std::vector<std::string> ThemesOf(int first, int second, std::optional<int> mine = {});
// A fighter's theme as a match plays it. No songs: he has none, or none that can be heard now.
Plan PlanOfTheme(const MusicPacksSongs& packs, const SongList& library, const MusicOptions& options, const std::string& fighter);
// PlanOf with the fighters of the match: the first one's theme that can be heard now comes before the place's music, unless the place keeps its own.
// A theme has turns of its own, so it goes on from stage to stage.
Plan PlanOf(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options, const std::string& place, int like,
            const std::vector<std::string>& fighters);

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
// The set that a song is listed with. Its own, but what was made from the Double Impact disc (old_music.h) is kept with the other music, so that
// nothing which goes by a whole set changes, and shown with its game.
int ShownSet(const SongRef& ref);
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
        std::string about = {};         // a line about one that's no stage: training, the page after a match
        std::string fighter = {};       // a fighter's theme, by FighterKey: then it's no place at all
        bool Everything() const { return places.size() > 2; }
        bool Theme() const { return !fighter.empty(); }
        bool Extra() const { return old == kTrainingMusic || old == kWinMusic; }  // saved as an old stage is, and no stage
        bool Stage() const { return !Theme() && !Extra() && !Everything() && (places.empty() || places[0] < 16); }  // fights are there
        // As in MusicOptions::orders. A theme's has a sign that no place's can have.
        std::string Key() const { return Theme() ? "theme." + fighter : places.empty() ? old : Everything() ? "" : std::to_string(places[0]); }
    };
    struct Group {
        std::string name;
        std::vector<Entry> entries;
        bool themes = false;  // the fighters: only in the advanced view
    };
    // kSongs: for a place, or for a playlist. kLists: the playlists themselves. kSetups: the setups, and what's for all music (music_setups.cpp)
    enum class Page { kPlaces, kSongs, kSets, kCopy, kLists, kNaming, kSetups };
    enum class Wish { kNothing, kClose, kSave, kUse, kPlay, kStop };  // kUse: save, and let it be heard
    enum Tab { kAll, kFavourites, kPlaylists, kThirdStrike, kSecond, kNew, kOther, kTabs };
    enum Row { kMusicRow, kOrderRow, kThemesRow, kRowsHere };  // next to a place, in the advanced view
    enum class Themes { kOff, kOn, kMixed };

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
    bool Asking() const { return asking_ != 0; }  // the same button once more: songs of the player's would be lost
    uint32_t AskedWith() const { return asking_; }

    Order OrderHere(const Entry& entry) const;
    bool CanOrder(const Entry& entry) const;   // it has several songs, or plays any
    std::optional<SongRef> Upcoming(const Entry& entry) const;  // in the next match; nothing: not known
    size_t InRandom() const;                   // how many songs kRandom picks from
    bool InRows() const { return in_rows_; }   // the cursor is next to the place
    int AtRow() const { return at_row_; }
    std::vector<Row> RowsOf(const Entry& entry) const;  // those that the cursor can go to: a menu has no fights, and "Everything" no order

    // The fighters' themes
    bool Hidden(int group) const;              // the fighters: in the simple view, and where only RANDOM is copied, which is nothing for a theme
    std::vector<int> Tabs() const;                   // the groups that are shown, on the places or where music is copied to
    Themes ThemesHere(const Entry& entry) const;     // kMixed: only for everything
    bool ThemesAsUsual(const Entry& entry) const;    // nobody changed it there
    std::vector<const Entry*> WithTheme() const;     // the fighters that have one which can be heard now
    std::vector<const Entry*> WithoutThemes() const; // the stages where they don't count
    bool ThemeFirst(const Entry& entry) const;       // a stage where some fighter's theme comes before what the stage has

    int Set() const { return set_; }           // for everything: the set that the cursor is on
    bool HasSet(int set) const { return has_[size_t(set)]; }
    Tab AtTab() const { return tab_; }
    const std::vector<Picked>& Rows() const { return rows_; }
    const Picked* Known(const SongRef& ref) const;  // nothing: it isn't there now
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
    const std::string& CopyList() const { return copy_list_; }  // the playlist that's put in places; empty: it's a place's music that is copied

    // Playlists, by their ids. In the lists of them "" is the row that makes a new one.
    enum class Do { kUseIn, kName, kCopy, kDelete };
    std::string ListOf(const Entry& entry) const;     // the one that's chosen for it, or ""
    std::string ListHeard(const Entry& entry) const;  // or that of the place that it's like
    std::vector<std::string> ListRows() const;        // the player's, "", the ready-made ones
    int ListAt() const { return list_at_; }
    std::string ListHere() const { return ListRows()[size_t(list_at_)]; }
    bool Yours(std::string_view id) const;
    SongList SongsIn(std::string_view id) const { return PlaylistSongs(library_, options_, id); }
    SongList PlayableIn(std::string_view id) const { return Playable(packs_, SongsIn(id)); }
    std::string ListName(std::string_view id) const { return PlaylistName(options_, id); }
    std::vector<const Entry*> UsedIn(std::string_view id) const;
    std::string ListsWith(const SongRef& ref) const;  // the names of the player's that have it, two of them and how many more
    SongList ToBegin() const;                         // what a new one gets that's made while songs are picked for a place
    bool Full() const { return options_.playlists.size() >= kMostPlaylists; }
    bool InSongs() const { return in_songs_; }        // the cursor is in the playlist
    int SongAt() const { return song_at_; }           // after the last song: more songs
    std::vector<Do> Doings() const;                   // what START offers for it
    int DoAt() const { return do_at_; }               // -1: START hasn't been pressed
    const std::string& Picking() const { return picking_; }  // the playlist that songs are picked for; empty: they're for a place
    // Its name, with letters to pick
    static constexpr const char* kKeys[] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ0123", "456789-'!."};
    static constexpr int kKeyRows = 4, kKeysInRow = 10;
    const std::string& Typed() const { return typed_; }
    std::string Suggested() const;                    // what it's called when nothing was typed
    bool Renaming() const { return named_ == NameFor::kList ? !naming_.empty() : named_ == NameFor::kSetup; }
    int KeyRow() const { return key_ / kKeysInRow; }
    int KeyColumn() const { return key_ % kKeysInRow; }
    bool Taken() const { return taken_; }             // another one has that name

    // The setups (music_setups.cpp). The one in use always has what's chosen now.
    enum Option { kListsOption, kBothOption, kResetOption, kOptions };  // next to them: for all music
    enum class SetupDo { kName, kCopy, kDelete };
    enum class NameFor { kList, kNewSetup, kSetup, kSetupCopy };        // what a name is typed for
    // `fixed`: they're a newer version's, and can only be looked at. Without this there's one, kFirstSetup.
    void SetSetups(const MusicSetups& setups, bool fixed = false);
    const MusicSetups& Setups() const { return setups_; }
    bool SetupsFixed() const { return setups_fixed_; }
    bool SetupsFull() const { return setups_.setups.size() >= kMostSetups; }
    int SetupAt() const { return setup_at_; }         // after the last one: the row that keeps the music of now as a new one
    bool InOptions() const { return in_options_; }    // the cursor is on the right
    Option OptionAt() const { return option_at_; }
    int SetupDoAt() const { return setup_do_at_; }    // -1: Y hasn't been pressed
    NameFor NamedNow() const { return named_; }
    const std::string& SetupNamed() const { return setup_named_; }  // the one that gets a new name, or is copied
    std::string UsedAfter(std::string_view name) const;          // the one that's in use once this one is deleted
    std::vector<std::string> SetupsWith(std::string_view list) const;  // the other setups that use a playlist
    bool Theirs() const { return options_.theirs; }
    bool NotSaved() const { return not_saved_; }      // the last press couldn't be saved, and was taken back
    // The files couldn't take the last press: all is as it was before it.
    void TakeBack(const MusicChoice& choice, const MusicOptions& options, const MusicSetups& setups);

private:
    SongList Chosen(const Entry& entry) const;  // as it was saved, with songs that aren't there now
    SongList Untouched(const Entry& entry) const;  // what it has when nothing's chosen for it
    void Put(const Entry& entry, SongList list);
    bool LikeAny(const Entry& entry) const;
    void PutOrder(const Entry& entry, Order order);
    void Reset(const Entry& entry);
    void PutThemes(const Entry& entry, bool on);
    std::vector<const Entry*> Stages() const;
    void PutPlaylist(const Entry& entry, const std::string& id);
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
    Wish PressPicker(uint32_t buttons, bool asked);  // the tab with the playlists
    Wish PressLists(uint32_t buttons);
    Wish PressDoings(uint32_t buttons);
    Wish PressNaming(uint32_t buttons);
    Wish PressSetups(uint32_t buttons);
    Wish PressSetupDoings(uint32_t buttons);
    Wish NameSetup(std::string name);  // the typing is done
    void UseSetup(const std::string& name);
    std::string NewListId() const;
    Wish ListenTo(std::string_view id);
    void ToLists(std::string_view at, Page from);
    void ToRow(std::string_view id);
    void Name(std::string id, std::string name, SongList songs, Page from);  // without an id it's a new one
    Playlist* Find(std::string_view id);
    void Tidy();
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
    int group_ = 0, at_ = 0, set_ = 1, row_ = 0, copy_group_ = 0, copy_at_ = 0;
    Row at_row_ = kMusicRow;
    uint32_t asking_ = 0;  // the button
    bool in_rows_ = false, lengths_ = false;
    size_t replacing_ = 0;
    std::set<std::string, std::less<>> ticked_;  // Entry::Key
    std::string copy_list_, picking_, naming_, typed_;
    SongList begin_;  // of the new one that's being named
    Page lists_from_ = Page::kPlaces, naming_from_ = Page::kLists;
    int list_at_ = 0, song_at_ = 0, do_at_ = -1, key_ = 0;
    bool in_songs_ = false, taken_ = false;
    MusicSetups setups_;
    NameFor named_ = NameFor::kList;
    std::string setup_named_;
    int setup_at_ = 0, setup_do_at_ = -1;
    Option option_at_ = kListsOption;
    bool in_options_ = true, setups_fixed_ = false, not_saved_ = false;  // the first time the cursor is where START used to lead: on the playlists
};

}  // namespace sf3tsoereborn::menu
