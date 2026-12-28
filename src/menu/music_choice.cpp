#include "menu/music_choice.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <sstream>

#include "colours/colour_editor.h"

namespace sf3tsoereborn::menu {
namespace {

constexpr int kSelect = 16, kSelectToo = 17, kMainMenu = 18;

// In the order of the console game's page. It left out the stages that no pack has a song for, and so do we.
struct Named {
    int place;
    const char* name;
};
constexpr Named kNamed[] = {
    {0, "AMERICA"}, {1, "RUSSIA"},  {2, "GERMANY"},    {3, "CHINA"},   {4, "JAPAN SUZAKU"}, {5, "JAPAN KYOTO"}, {6, "JAPAN DOJO"}, {7, "JAPAN HOUSYU"}, {8, "KENYA"},
    {9, "BRAZIL"},  {10, "ENGLAND"}, {11, "HONG KONG"}, {12, "FRANCE"}, {13, "Q"},           {14, "MEXICO"},     {15, "UNKNOWN"},   {kSelect, "CHARACTER SELECT"}, {kMainMenu, "MAIN MENU"},
};

}  // namespace

std::string ToText(const MusicChoice& choice)
{
    std::string text;
    for (size_t place = 0; place < choice.pack.size(); ++place)
        if (choice.pack[place]) text += (text.empty() ? "" : " ") + std::to_string(place) + "=" + std::to_string(choice.pack[place]);
    return text;
}

MusicChoice MusicChoiceFrom(std::string_view text)
{
    MusicChoice choice;
    std::istringstream words{std::string(text)};
    for (std::string word; words >> word;) {
        int place = -1, pack = -1;
        const char* const end = word.data() + word.size();
        const auto [middle, bad] = std::from_chars(word.data(), end, place);
        if (bad != std::errc() || middle == end || *middle != '=') continue;
        const auto [last, worse] = std::from_chars(middle + 1, end, pack);
        if (worse == std::errc() && last == end && place >= 0 && place < kMusicPlaces && pack >= 0 && pack <= 2) choice.pack[size_t(place)] = uint8_t(pack);
    }
    return choice;
}

bool HasMusic(const MusicPacksSongs& packs, int pack, int place)
{
    const auto found = packs.find(pack);
    return found != packs.end() && std::ranges::any_of(found->second, [&](const Song& song) { return song.place == (place == kSelectToo ? kSelect : place); });
}

std::vector<Song> ChosenSongs(std::vector<Song> game, const MusicPacksSongs& packs, const MusicChoice& choice)
{
    for (const auto& [number, songs] : packs) {
        std::vector<Song> own;
        for (const Song& song : songs)
            if (song.place >= 0 && song.place < kMusicPlaces && choice.pack[size_t(song.place)] == number) own.push_back(song);
        game = WithPack(std::move(game), own);
    }
    return game;
}

MusicMenu::MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now) : choice_(now)
{
    Tile all{"EVERYTHING", {}, {0}};
    for (const auto& [place, name] : kNamed) {
        Tile tile{name, {place}, {0}};
        if (place == kSelect) tile.places.push_back(kSelectToo);
        for (const auto& [number, songs] : packs)
            if (HasMusic(packs, number, place)) tile.packs.push_back(number);
        if (tile.packs.size() < 2) continue;
        all.places.insert(all.places.end(), tile.places.begin(), tile.places.end());
        tiles_.push_back(std::move(tile));
    }
    if (tiles_.empty()) return;
    for (const auto& [number, songs] : packs) all.packs.push_back(number);
    tiles_.push_back(std::move(all));
    // One that isn't installed any more plays nowhere.
    for (int place = 0; place < kMusicPlaces; ++place)
        if (!HasMusic(packs, choice_.pack[size_t(place)], place)) choice_.pack[size_t(place)] = 0;
}

int MusicMenu::InUse(const Tile& tile) const
{
    // "Everything" is a pack's when all that it has songs for is.
    for (const int pack : tile.packs) {
        const bool same = std::ranges::all_of(tile.places, [&](int place) {
            const int own = choice_.pack[size_t(place)];
            if (own == pack) return true;
            if (tile.places.size() <= 2 || own) return false;
            return std::ranges::none_of(tiles_, [&](const Tile& one) { return one.places.size() <= 2 && one.places[0] == (place == kSelectToo ? kSelect : place) && std::ranges::contains(one.packs, pack); });
        });
        if (same) return pack;
    }
    return -1;
}

int MusicMenu::Place() const
{
    const Tile& tile = tiles_[size_t(at_)];
    return tile.places.size() > 2 ? kMainMenu : tile.places[0];
}

MusicMenu::Wish MusicMenu::Press(uint32_t buttons)
{
    using P = colours::Presses;
    if (tiles_.empty()) return buttons & (P::kA | P::kB | P::kStart) ? Wish::kClose : Wish::kNothing;
    if (!in_list_) {
        const int count = int(tiles_.size()), rows = (count + kColumns - 1) / kColumns;
        int column = at_ % kColumns, row = at_ / kColumns;
        if (buttons & P::kB) return Wish::kClose;
        if (buttons & (P::kA | P::kStart)) {
            in_list_ = true, playing_ = -1;
            const auto& packs = tiles_[size_t(at_)].packs;
            const auto used = std::ranges::find(packs, InUse(tiles_[size_t(at_)]));
            row_ = used == packs.end() ? 0 : int(used - packs.begin());
            return Wish::kNothing;
        }
        if (buttons & P::kRight) at_ = (at_ + 1) % count;
        else if (buttons & P::kLeft) at_ = (at_ + count - 1) % count;
        else if (buttons & (P::kUp | P::kDown)) {
            row = (row + (buttons & P::kDown ? 1 : rows - 1)) % rows;
            at_ = std::min(row * kColumns + column, count - 1);
        }
        return Wish::kNothing;
    }
    const Tile& tile = tiles_[size_t(at_)];
    const int count = int(tile.packs.size());
    if (buttons & P::kB) {
        in_list_ = false;
        return std::exchange(playing_, -1) >= 0 ? Wish::kStop : Wish::kNothing;
    }
    if (buttons & (P::kA | P::kStart)) {
        for (const int place : tile.places) {
            // A stage that this pack has nothing for gets the game's own.
            const bool has = tile.places.size() <= 2 || std::ranges::any_of(tiles_, [&](const Tile& one) {
                return one.places.size() <= 2 && std::ranges::contains(one.places, place) && std::ranges::contains(one.packs, Pack());
            });
            choice_.pack[size_t(place)] = uint8_t(has ? Pack() : 0);
        }
        playing_ = row_;
        return Wish::kUse;
    }
    if (buttons & P::kX) {
        const bool stop = playing_ == row_;
        playing_ = stop ? -1 : row_;
        return stop ? Wish::kStop : Wish::kPlay;
    }
    if (buttons & (P::kUp | P::kDown)) row_ = (row_ + (buttons & P::kDown ? 1 : count - 1)) % count;
    return Wish::kNothing;
}

}  // namespace sf3tsoereborn::menu
