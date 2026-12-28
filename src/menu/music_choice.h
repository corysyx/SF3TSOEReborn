// Which songs play: for each stage, the character select and the main menu the game's own or those of a music pack, as in the console
// game's Content > Music Packs. What is chosen, the list of songs that comes of it, and the menu. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "menu/dlc_files.h"

namespace sf3tsoereborn::menu {

inline constexpr int kMusicPlaces = 19;  // Song::place: 16 stages, two for the character select, the main menu

struct MusicChoice {
    std::array<uint8_t, kMusicPlaces> pack{};  // 0: the game's own
    bool operator==(const MusicChoice&) const = default;
};
std::string ToText(const MusicChoice& choice);       // "0=1 18=2"
MusicChoice MusicChoiceFrom(std::string_view text);  // what can't be read is left out

using MusicPacksSongs = std::map<int, std::vector<Song>>;  // by the number of the pack
bool HasMusic(const MusicPacksSongs& packs, int pack, int place);
// The game's songs, with those of the packs in the places that were chosen for them.
std::vector<Song> ChosenSongs(std::vector<Song> game, const MusicPacksSongs& packs, const MusicChoice& choice);

// The menu: a tile for each place that some pack has songs for, and one for all of them; behind it, what can play there.
class MusicMenu {
public:
    struct Tile {
        std::string name;
        std::vector<int> places;  // the character select has two, and the last tile all of them
        std::vector<int> packs;   // 0 first, then those with songs for it
    };
    enum class Wish { kNothing, kClose, kUse, kPlay, kStop };
    static constexpr int kColumns = 4;

    MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now);
    Wish Press(uint32_t buttons);  // of colours::Presses

    const std::vector<Tile>& Tiles() const { return tiles_; }
    const MusicChoice& Choice() const { return choice_; }
    int At() const { return at_; }
    bool InList() const { return in_list_; }
    int Row() const { return row_; }
    int Playing() const { return playing_; }  // the row that's heard; -1: none
    int InUse(const Tile& tile) const;         // a pack, or -1: not the same in all of its places
    // For kPlay and kUse: whose song, and where from
    int Pack() const { return tiles_[size_t(at_)].packs[size_t(row_)]; }
    int Place() const;

private:
    std::vector<Tile> tiles_;
    MusicChoice choice_;
    int at_ = 0, row_ = 0, playing_ = -1;
    bool in_list_ = false;
};

}  // namespace sf3tsoereborn::menu
