#include "menu/music_choice.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <sstream>
#include <utility>

#include "colours/colour_editor.h"

namespace sf3tsoereborn::menu {
namespace {

constexpr int kSelect = 16, kSelectToo = 17, kMainMenu = 18;

// In the order of the console game's page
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
        if (worse == std::errc() && last == end && place >= 0 && place < kMusicPlaces && pack >= 0 && pack <= kSongSets) choice.pack[size_t(place)] = uint8_t(pack);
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

const char* SetName(int set)
{
    constexpr const char* kNames[] = {"MIXED", "NEW GENERATION", "2ND IMPACT", "3RD STRIKE ARCADE", "3RD STRIKE ARRANGED", "ONLINE EDITION"};
    return kNames[set > 0 && set <= kSongSets ? set : 0];
}

MusicMenu::MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now, const MusicChoice& own) : choice_(now), own_(own)
{
    entries_.push_back({"EVERYTHING", {}});
    for (const auto& [place, name] : kNamed) {
        entries_.push_back({name, {place}});
        if (place == kSelect) entries_.back().places.push_back(kSelectToo);
    }
    for (int place = 0; place < kMusicPlaces; ++place) {
        entries_[0].places.push_back(place);
        for (int set = 1; set <= kSongSets; ++set) has_[size_t(set)][size_t(place)] = HasMusic(packs, set, place);
        // One that isn't installed any more plays nowhere.
        if (!has_[choice_.pack[size_t(place)]][size_t(place)]) choice_.pack[size_t(place)] = 0;
    }
}

int MusicMenu::InUse(int entry) const
{
    // Everything is a set's when all that it has songs for is.
    const auto& places = entries_[size_t(entry)].places;
    const auto now = [&](int place) { return int(choice_.pack[size_t(place)] ? choice_.pack[size_t(place)] : own_.pack[size_t(place)]); };
    for (int set = 1; set <= kSongSets; ++set)
        if (Has(entry, set) && std::ranges::all_of(places, [&](int place) { return now(place) == set || (entry == 0 && !has_[size_t(set)][size_t(place)]); })) return set;
    return -1;
}

bool MusicMenu::Has(int entry, int set) const
{
    return std::ranges::any_of(entries_[size_t(entry)].places, [&](int place) { return has_[size_t(set)][size_t(place)]; });
}

int MusicMenu::Place() const
{
    // For everything: the main menu's song, or that of the first stage that the set has one for
    if (at_ == 0 && has_[size_t(set_)][kMainMenu]) return kMainMenu;
    const auto& places = entries_[size_t(at_)].places;
    const auto first = std::ranges::find_if(places, [&](int place) { return has_[size_t(set_)][size_t(place)]; });
    return first == places.end() ? places[0] : *first;
}

MusicMenu::Wish MusicMenu::Press(uint32_t buttons)
{
    using P = colours::Presses;
    if (!in_songs_) {
        const int count = int(entries_.size());
        if (buttons & P::kB) return Wish::kClose;
        if (buttons & (P::kA | P::kStart | P::kRight)) {
            const int used = InUse(at_);
            set_ = 1;
            if (used > 0) set_ = used;
            else
                while (set_ < kSongSets && !Has(at_, set_)) ++set_;
            in_songs_ = Has(at_, set_);
        } else if (buttons & (P::kUp | P::kDown)) {
            at_ = (at_ + (buttons & P::kDown ? 1 : count - 1)) % count;
        }
        return Wish::kNothing;
    }
    if (buttons & (P::kB | P::kLeft)) {
        in_songs_ = false;
        return std::exchange(playing_, 0) ? Wish::kStop : Wish::kNothing;
    }
    if (buttons & (P::kA | P::kStart)) {
        // A place that this set has nothing for keeps what it has.
        for (const int place : entries_[size_t(at_)].places)
            if (has_[size_t(set_)][size_t(place)]) choice_.pack[size_t(place)] = uint8_t(set_);
        playing_ = set_, playing_at_ = at_;
        return Wish::kUse;
    }
    if (buttons & P::kX) {
        const bool stop = playing_ == set_;
        playing_ = stop ? 0 : set_, playing_at_ = at_;
        return stop ? Wish::kStop : Wish::kPlay;
    }
    if (buttons & (P::kUp | P::kDown))
        do set_ = (set_ - 1 + (buttons & P::kDown ? 1 : kSongSets - 1)) % kSongSets + 1;
        while (!Has(at_, set_));
    return Wish::kNothing;
}

}  // namespace sf3tsoereborn::menu
