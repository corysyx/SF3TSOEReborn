// Which songs play: for each stage, the character select and the main menu one of five sets. What is chosen, the list of songs that comes of
// it, and the menu. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "menu/dlc_files.h"
#include "menu/game_sets.h"

namespace sf3tsoereborn::menu {

inline constexpr int kMusicPlaces = 19;  // Song::place: 16 stages, two for the character select, the main menu

struct MusicChoice {
    std::array<uint8_t, kMusicPlaces> pack{};  // a SongSet
    bool operator==(const MusicChoice&) const = default;
};
std::string ToText(const MusicChoice& choice);       // "0=1 18=2"
MusicChoice MusicChoiceFrom(std::string_view text);  // what can't be read is left out

using MusicPacksSongs = std::map<int, std::vector<Song>>;  // by the number of the set
bool HasMusic(const MusicPacksSongs& packs, int pack, int place);
// The game's songs, with those of the sets in the places that they were chosen for.
std::vector<Song> ChosenSongs(std::vector<Song> game, const MusicPacksSongs& packs, const MusicChoice& choice);
const char* SetName(int set);

// The menu: on the left everything at once and then each place, on the right the five sets for it.
class MusicMenu {
public:
    struct Entry {
        std::string name;
        std::vector<int> places;  // the character select has two, the first entry all of them
    };
    enum class Wish { kNothing, kClose, kUse, kPlay, kStop };

    // `own`: which set the game's own options say, for the places where nothing is chosen
    MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now, const MusicChoice& own = {});
    void SetOwn(const MusicChoice& own) { own_ = own; }
    Wish Press(uint32_t buttons);  // of colours::Presses

    const std::vector<Entry>& Entries() const { return entries_; }
    const MusicChoice& Choice() const { return choice_; }
    int At() const { return at_; }
    bool InSongs() const { return in_songs_; }
    int Set() const { return set_; }          // the one that the cursor is on, 1 to 5
    int Playing() const { return playing_; }  // the set that's heard; 0: none
    int PlayingAt() const { return playing_at_; }  // for which entry
    int InUse(int entry) const;               // a set, or -1: not the same in all of its places
    bool Has(int entry, int set) const;       // a song for one of its places at least
    int Place() const;                        // for kPlay and kUse: whose song is to be heard

private:
    std::vector<Entry> entries_;
    std::array<std::array<bool, kMusicPlaces>, kSongSets + 1> has_{};
    MusicChoice choice_, own_;
    int at_ = 0, set_ = 1, playing_ = 0, playing_at_ = 0;
    bool in_songs_ = false;
};

}  // namespace sf3tsoereborn::menu
