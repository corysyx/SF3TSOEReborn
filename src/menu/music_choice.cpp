#include "menu/music_choice.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>

#include "colours/colour_editor.h"

namespace sf3tsoereborn::menu {
namespace {

constexpr int kSelect = 16, kSelectToo = 17, kMainMenu = 18;
constexpr size_t kMostSongs = 200;  // in one playlist: more than the menu has

// In the order of the console game's page. The titles are those of the soundtrack of 1999, for 3rd Strike's three sets.
struct Named {
    int place;
    const char *name, *fighters, *title;
};
constexpr Named kNamed[] = {
    {0, "AMERICA", "Alex, Ken", "Jazzy NYC '99"},
    {1, "RUSSIA", "Necro, Twelve", "Snowland"},
    {2, "GERMANY", "Hugo", "The Circuit"},
    {3, "CHINA", "Chun-Li", "China Vox"},
    {4, "JAPAN SUZAKU", "Ryu", "Kobu"},
    {5, "JAPAN KYOTO", "Ibuki", "Twilight"},
    {6, "JAPAN DOJO", "Makoto", "Spunky"},
    {7, "JAPAN HOUSYU", "Akuma", "Killing Moon"},
    {8, "KENYA", "Elena", "Beats in My Head"},
    {9, "BRAZIL", "Sean, Oro", "The Longshoreman"},
    {10, "ENGLAND", "Dudley", "You Blow My Mind"},
    {11, "HONG KONG", "Yun, Yang", "Crowded Street"},
    {12, "FRANCE", "Remy", "The Beep"},
    {13, "Q", "Arcade mode, against Q", "The Theme of Q"},
    {14, "MEXICO", "Urien", "Crazy Chili Dog"},
    {15, "UNKNOWN", "Gill", "Psych Out"},
    {kSelect, "CHARACTER SELECT", "", ""},
    {kMainMenu, "MAIN MENU", "", ""},
};

// By the names of their files, and in the order of the soundtrack
struct Other {
    int number;
    const char *name, *about;
};
constexpr Other kOthers[] = {
    {60, "BONUS GAME 1", ""},   {61, "BONUS GAME 2", ""},        {48, "ENDING 1", ""},
    {49, "ENDING 2", ""},       {62, "STAFF ROLL", ""},          {63, "REMIX", "Never played by the game"},
    {51, "OPENING", ""},        {56, "STAGE SELECT", "Short"},   {53, "NAME ENTRY", ""},
    {54, "WINNER", "Short"},    {55, "JUDGEMENT", ""},           {59, "GILL", "Short"},
    {57, "CONTINUE", "Short"},  {58, "GAME OVER", "Short"},      {50, "BEFORE A MATCH", "Short"},
};

// Where a pack has a song for each of two fighters
struct Two {
    int set, place;
    const char *first, *second;
};
constexpr Two kTwo[] = {{kNewGeneration, 9, "Sean", "Oro"}, {kSecondImpact, 0, "Alex", "Ken"}, {kSecondImpact, 9, "Sean", "Oro"}, {kSecondImpact, 11, "Yun", "Yang"}};

// Its songs without those that come again
std::vector<Song> EachOnce(const std::vector<Song>& songs)
{
    std::vector<Song> once;
    for (const Song& song : songs)
        if (std::ranges::find(once, song.name, &Song::name) == once.end()) once.push_back(song);
    return once;
}

std::vector<Song> From(const MusicPacksSongs& packs, int set, int place)
{
    std::vector<Song> songs;
    if (const auto found = packs.find(set); found != packs.end())
        for (const Song& song : found->second)
            if (song.place == place) songs.push_back(song);
    return songs;
}

// In New Generation Ken fights at Ryu's.
std::string_view FightersOf(int set, const Named& named)
{
    if (set != kNewGeneration && set != kSecondImpact) return named.fighters;
    return named.place == 0 ? "Alex" : named.place == 1 ? "Necro" : named.place == 4 && set == kNewGeneration ? "Ryu, Ken" : named.fighters;
}

// Nothing when it can't be one of ours: empty, or full of zeros after the power went. No choice at all is a line with nothing on it.
std::optional<MusicChoice> Whole(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::ostringstream all;
    all << in.rdbuf();  // a disk that can't be read leaves it empty, and doesn't throw
    const std::string text = all.str();
    if (text.empty() || text.find('\0') != std::string::npos) return {};
    const MusicChoice choice = MusicChoiceFrom(text);
    if (choice == MusicChoice{} && text.find_first_not_of(" \t\r\n") != std::string::npos) return {};
    return choice;
}

std::filesystem::path With(std::filesystem::path file, const char* end) { return file += end; }

std::string Text(const SongList& list, int place)
{
    std::string text;
    for (const SongRef& ref : list) {
        text += (text.empty() ? "" : ",") + std::to_string(ref.set);
        if (place < 0 || ref.from != OwnSongs(place) || ref.part) text += ":" + std::to_string(ref.from);
        if (ref.part) text += ":" + std::to_string(ref.part);
    }
    return text;
}

// "3", "3:13" or "2:0:2"
std::optional<SongRef> RefFrom(std::string_view text, int place)
{
    int numbers[3] = {0, place < 0 ? -1 : OwnSongs(place), 0};
    for (size_t i = 0;; ++i) {
        const std::string_view one = text.substr(0, text.find(':'));
        if (i == std::size(numbers)) return {};
        const auto [last, bad] = std::from_chars(one.data(), one.data() + one.size(), numbers[i]);
        if (bad != std::errc() || last != one.data() + one.size()) return {};
        if (one.size() == text.size()) break;
        text.remove_prefix(one.size() + 1);
    }
    const auto [set, from, part] = numbers;
    if (set < 1 || set > kOtherSongs || part < 0 || part > 3 || from < 0 || from >= (set == kOtherSongs ? 200 : kMusicPlaces)) return {};
    return SongRef{uint8_t(set), uint8_t(from), uint8_t(part)};
}

}  // namespace

int OwnSongs(int place) { return place == kSelectToo ? kSelect : place; }

std::string ToText(const MusicChoice& choice)
{
    std::string text;
    const auto add = [&](const std::string& key, const std::string& songs) {
        if (!songs.empty()) text += (text.empty() ? "" : " ") + key + "=" + songs;
    };
    for (size_t place = 0; place < choice.places.size(); ++place) add(std::to_string(place), Text(choice.places[place], int(place)));
    for (const auto& [id, songs] : choice.old) add(id, Text(songs, -1));
    return text;
}

MusicChoice MusicChoiceFrom(std::string_view text)
{
    MusicChoice choice;
    std::istringstream words{std::string(text)};
    for (std::string word; words >> word;) {
        const size_t equals = word.find('=');
        if (!equals || equals == std::string::npos) continue;
        const std::string key = word.substr(0, equals);
        int place = -1;
        const auto [last, bad] = std::from_chars(key.data(), key.data() + key.size(), place);
        const bool number = bad == std::errc() && last == key.data() + key.size();
        if (number ? place < 0 || place >= kMusicPlaces
                   : key.size() > 40 || !std::ranges::all_of(key, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; }))
            continue;
        SongList list;
        std::istringstream songs(word.substr(equals + 1));
        for (std::string one; std::getline(songs, one, ',');)
            if (const auto ref = RefFrom(one, number ? place : -1); ref && std::ranges::find(list, *ref) == list.end() && list.size() < kMostSongs) list.push_back(*ref);
        if (list.empty()) continue;
        if (number) choice.places[size_t(place)] = std::move(list);
        else choice.old[key] = std::move(list);
    }
    return choice;
}

bool SaveMusicChoice(const std::filesystem::path& file, const MusicChoice& choice)
{
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    const auto fresh = With(file, ".new");
    {
        std::ofstream out(fresh, std::ios::binary);
        out << ToText(choice) << '\n';
        out.close();
        if (!out) return false;
    }
    // A broken one never takes the place of a good backup.
    if (Whole(file)) std::filesystem::copy_file(file, With(file, ".bak"), std::filesystem::copy_options::overwrite_existing, error);
    std::filesystem::rename(fresh, file, error);
    return !error;
}

SavedMusic ReadMusicChoice(const std::filesystem::path& file)
{
    // Who takes the file away wants to start afresh, so then the backup doesn't count.
    if (std::error_code error; !std::filesystem::exists(file, error)) return {};
    if (auto choice = Whole(file)) return {SavedMusic::kFile, std::move(*choice)};
    if (auto choice = Whole(With(file, ".bak"))) return {SavedMusic::kBackup, std::move(*choice)};
    return {SavedMusic::kBroken, {}};
}

bool HasMusic(const MusicPacksSongs& packs, int pack, int place) { return !From(packs, pack, OwnSongs(place)).empty(); }

std::vector<Song> OtherSongs(const std::vector<Song>& game)
{
    std::vector<Song> songs;
    for (const Other& other : kOthers) {
        const auto found = std::ranges::find(game, uint32_t(other.number), &Song::id);
        if (found == game.end()) continue;
        songs.push_back(*found);
        songs.back().place = other.number;
    }
    return songs;
}

std::vector<Song> SongsOf(const MusicPacksSongs& packs, const SongRef& ref)
{
    auto songs = From(packs, ref.set, ref.from);
    if (ref.part) {
        const auto once = EachOnce(songs);
        if (ref.part > once.size()) return {};
        songs = {once[ref.part - 1]};
    }
    // A song in one file: of kind 2 the game starts it again at its end, in a fight as in the menus. Kind 0 is for what's heard once.
    for (Song& song : songs)
        if (song.kind == 0) song.kind = 2, song.first = song.last = 0;
    return songs;
}

std::optional<SongRef> FindSong(const MusicPacksSongs& packs, std::string_view name)
{
    for (const int set : {int(kNewGeneration), int(kSecondImpact)})
        for (const Named& named : kNamed) {
            const auto once = EachOnce(From(packs, set, named.place));
            const auto found = std::ranges::find(once, name, &Song::name);
            if (found != once.end()) return SongRef{uint8_t(set), uint8_t(named.place), uint8_t(once.size() > 1 ? found - once.begin() + 1 : 0)};
        }
    return {};
}

SongList Playable(const MusicPacksSongs& packs, const SongList& list)
{
    SongList there;
    std::ranges::copy_if(list, std::back_inserter(there), [&](const SongRef& ref) { return !SongsOf(packs, ref).empty(); });
    return there;
}

std::optional<SongRef> SongOfFighter(int set, std::string_view fighter, std::string_view stage)
{
    if (fighter.empty()) {
        const auto named = std::ranges::find_if(kNamed, [&](const Named& one) { return stage == one.name; });
        return named == std::end(kNamed) ? std::nullopt : std::optional(SongRef{uint8_t(set), uint8_t(named->place), 0});
    }
    for (const Two& two : kTwo)
        if (two.set == set && (fighter == two.first || fighter == two.second)) return SongRef{uint8_t(set), uint8_t(two.place), uint8_t(fighter == two.first ? 1 : 2)};
    for (const Named& named : kNamed)
        if (FightersOf(set, named).find(fighter) != std::string_view::npos) return SongRef{uint8_t(set), uint8_t(named.place), 0};
    return {};
}

size_t Turns::Now(const std::string& place, size_t songs) const
{
    const auto found = turns_.find(place);
    return found != turns_.end() && found->second.now < songs ? found->second.now : 0;
}

void Turns::Next(const std::string& place, size_t songs, uint32_t random)
{
    Turn& turn = turns_[place];
    const bool first = turn.songs == 0;
    if (turn.songs != songs) turn.songs = songs, turn.left.clear();
    if (songs < 2) {
        turn.now = 0;
        return;
    }
    const bool again = turn.left.empty();
    if (again)
        for (size_t i = 0; i < songs; ++i) turn.left.push_back(i);
    // The one that was heard last comes anywhere but first in the next round.
    std::vector<size_t> may;
    for (const size_t i : turn.left)
        if (!again || first || i != turn.now) may.push_back(i);
    turn.now = may[random % may.size()];
    std::erase(turn.left, turn.now);
}

std::vector<Song> WithSongs(std::vector<Song> game, int place, std::vector<Song> songs)
{
    // As in the game's own sets, the third part of a match has the first song again.
    if (songs.size() == 2) songs.push_back(songs[0]);
    for (Song& song : songs) song.place = place;
    return WithPack(std::move(game), songs);
}

std::vector<Song> ChosenSongs(std::vector<Song> game, const MusicPacksSongs& packs, const MusicChoice& choice, const Turns& turns)
{
    for (int place = 0; place < kMusicPlaces; ++place) {
        if (place == kSelectToo) continue;  // it always has the first one's
        const SongList list = Playable(packs, choice.places[size_t(place)]);
        if (!list.empty()) game = WithSongs(std::move(game), place, SongsOf(packs, list[turns.Now(std::to_string(place), list.size())]));
    }
    return game;
}

int PlaceOfSong(const std::vector<Song>& game, uint32_t number)
{
    // Only the first of a stage's three has its place. The bonus games and the rest come after the last of them.
    for (size_t i = 0; i < game.size(); ++i) {
        if (game[i].id != number) continue;
        if (game[i].place >= 0) return game[i].place;
        for (size_t back = 1; back <= 2 && back <= i; ++back)
            if (game[i - back].place >= 0) return game[i - back].place < kSelect ? game[i - back].place : -1;
        return -1;
    }
    return -1;
}

const char* SetName(int set)
{
    constexpr const char* kNames[] = {"MIXED", "NEW GENERATION", "2ND IMPACT", "3RD STRIKE ARCADE", "3RD STRIKE ARRANGED", "ONLINE EDITION", "OTHER MUSIC"};
    return kNames[set > 0 && set <= kOtherSongs ? set : 0];
}

std::vector<SongRow> SongRows(const MusicPacksSongs& packs, int set)
{
    std::vector<SongRow> rows;
    if (set == kOtherSongs) {
        for (const Other& other : kOthers)
            if (HasMusic(packs, set, other.number)) rows.push_back({{uint8_t(set), uint8_t(other.number), 0}, other.name, other.about});
        return rows;
    }
    for (const Named& named : kNamed) {
        if (!HasMusic(packs, set, named.place)) continue;
        const SongRef ref{uint8_t(set), uint8_t(named.place), 0};
        const bool pack = set == kNewGeneration || set == kSecondImpact;
        const auto two = std::ranges::find_if(kTwo, [&](const Two& one) { return one.set == set && one.place == named.place; });
        if (two == std::end(kTwo)) {
            rows.push_back({ref, named.name, pack ? std::string(FightersOf(set, named)) : named.title});
            continue;
        }
        rows.push_back({ref, named.name, "Both, one each round"});
        rows.push_back({{ref.set, ref.from, 1}, named.name, two->first});
        rows.push_back({{ref.set, ref.from, 2}, named.name, two->second});
    }
    return rows;
}

std::string SongName(const MusicPacksSongs& packs, const SongRef& ref)
{
    const auto rows = SongRows(packs, ref.set);
    const auto row = std::ranges::find(rows, ref, &SongRow::ref);
    if (row == rows.end()) return "";
    const bool pack = ref.set == kNewGeneration || ref.set == kSecondImpact;
    return row->name + (pack && ref.part ? " (" + row->about + ")" : "");
}

std::string SongTitle(const MusicPacksSongs& packs, const SongRef& ref)
{
    const auto named = std::ranges::find(kNamed, int(ref.from), &Named::place);
    const bool titled = ref.set >= kArcade && ref.set <= kOnlineEdition && named != std::end(kNamed) && *named->title;
    return titled ? named->title : SongName(packs, ref);
}

MusicMenu::MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now, const std::array<uint8_t, kMusicPlaces>& own, const std::vector<OldPlace>& old)
    : packs_(packs), choice_(now), own_(own)
{
    for (int set = 1; set <= kOtherSongs; ++set) rows_[size_t(set)] = SongRows(packs_, set);
    groups_ = {{"STAGES", {{"EVERYTHING", "All of 3rd Strike at once", {}, {}, {}, -1, {}}}}, {"2ND IMPACT", {}}, {"NEW GENERATION", {}}, {"MENUS", {}}};
    for (int place = 0; place < kMusicPlaces; ++place) groups_[0].entries[0].places.push_back(place);
    for (const Named& named : kNamed) {
        Entry entry{named.name, named.fighters, {named.place}, {}, {}, -1, {}};
        if (named.place == kSelect) entry.places.push_back(kSelectToo);
        groups_[named.place >= kSelect ? 3 : 0].entries.push_back(std::move(entry));
    }
    for (const OldPlace& stage : old) groups_[stage.game == 0 ? 0 : 3 - stage.game].entries.push_back({stage.name, stage.fighter, {}, stage.id, stage.normal, stage.like, stage.country});
    std::erase_if(groups_, [](const Group& group) { return group.entries.empty(); });
}

std::optional<SongRef> MusicMenu::Normal(const Entry& entry) const
{
    if (entry.places.empty() && entry.like < 0) return entry.normal;
    const int place = entry.places.empty() ? entry.like : entry.places[0];
    if (!own_[size_t(place)]) return {};
    return SongRef{own_[size_t(place)], uint8_t(OwnSongs(place)), 0};
}

bool MusicMenu::Changed(const Entry& entry) const
{
    if (entry.Everything()) return choice_ != MusicChoice{};
    if (entry.places.empty()) return choice_.old.contains(entry.old);
    return std::ranges::any_of(entry.places, [&](int place) { return !choice_.places[size_t(place)].empty(); });
}

SongList MusicMenu::Chosen(const Entry& entry) const
{
    if (!entry.places.empty()) return choice_.places[size_t(entry.places[0])];
    const auto found = choice_.old.find(entry.old);
    return found != choice_.old.end() ? found->second : SongList{};
}

SongList MusicMenu::Untouched(const Entry& entry) const
{
    if (entry.places.empty() && entry.like >= 0)
        if (SongList theirs = Playable(packs_, choice_.places[size_t(entry.like)]); !theirs.empty()) return theirs;
    const auto normal = Normal(entry);
    return normal ? SongList{*normal} : SongList{};
}

SongList MusicMenu::InUse(const Entry& entry) const
{
    SongList chosen = Playable(packs_, Chosen(entry));
    return chosen.empty() ? Untouched(entry) : chosen;
}

SongList MusicMenu::EachSet(const Entry& entry) const
{
    SongList all;
    if (entry.Everything()) return all;
    const int place = entry.places.empty() ? entry.like : entry.places[0];
    for (int set = 1; set <= kSongSets; ++set) {
        if (place >= 0) all.push_back({uint8_t(set), uint8_t(OwnSongs(place)), 0});
        else if (entry.normal && entry.normal->set == set) all.push_back(*entry.normal);
        else if (const auto theirs = SongOfFighter(set, entry.who, entry.country)) all.push_back(*theirs);
    }
    return all;
}

SongList MusicMenu::Versions(const Entry& entry) const { return Playable(packs_, EachSet(entry)); }

bool MusicMenu::Own(const Entry& entry, const SongRef& ref) const
{
    const SongList all = EachSet(entry);
    return std::ranges::find(all, ref) != all.end();
}

int MusicMenu::First() const { return std::clamp(at_ - kRows / 2, 0, std::max(0, int(groups_[size_t(group_)].entries.size()) - kRows)); }

int MusicMenu::SetInUse() const
{
    // Everything is a set's when all that it has songs for is.
    const auto same = [&](int set, int place) {
        const SongList list = Playable(packs_, choice_.places[size_t(place)]);
        return list.empty() ? own_[size_t(place)] == set : list == SongList{{uint8_t(set), uint8_t(OwnSongs(place)), 0}};
    };
    for (int set = 1; set <= kSongSets; ++set) {
        bool all = HasSet(set);
        for (int place = 0; place < kMusicPlaces; ++place) all &= same(set, place) || !HasMusic(packs_, set, place);
        if (all) return set;
    }
    return -1;
}

void MusicMenu::Put(const Entry& entry, SongList list)
{
    if (list == Untouched(entry)) list.clear();
    for (const int place : entry.places) choice_.places[size_t(place)] = list;
    if (!entry.places.empty()) return;
    if (list.empty()) choice_.old.erase(entry.old);
    else choice_.old[entry.old] = std::move(list);
}

MusicMenu::Wish MusicMenu::Quiet(Wish other) { return std::exchange(playing_, std::nullopt) ? Wish::kStop : other; }

MusicMenu::Wish MusicMenu::Listen(const SongRef& ref)
{
    if (playing_ == ref) return Quiet(Wish::kStop);
    playing_ = ref;
    return Wish::kPlay;
}

void MusicMenu::ToGroup(int step)
{
    const int count = int(groups_.size());
    group_ = (group_ + step + count) % count;
    at_ = 0;
}

void MusicMenu::ToSet(int step)
{
    // On to the same stage's song in the next group, so that one's own is always a press away
    const auto was = row_ < int(Rows().size()) ? std::optional(Rows()[size_t(row_)].ref) : std::nullopt;
    const int count = int(kSetOrder.size()), at = int(std::ranges::find(kSetOrder, set_) - kSetOrder.begin());
    set_ = kSetOrder[size_t((at + step + count) % count)];
    const auto& rows = Rows();
    const auto same = std::ranges::find_if(rows, [&](const SongRow& row) { return was && row.ref.from == was->from; });
    row_ = same == rows.end() ? 0 : int(same - rows.begin());
}

MusicMenu::Wish MusicMenu::ToVersion(int step, bool asked)
{
    const Entry& here = Here();
    const SongList versions = Versions(here), used = InUse(here), chosen = Chosen(here);
    if (versions.empty()) return Wish::kNothing;
    // What would be lost, with songs that can't play now
    const SongList& has = chosen.empty() ? used : chosen;
    if (!asked && (has.size() > 1 || (has.size() == 1 && !Own(here, has[0])))) {
        replacing_ = has.size();
        return Wish::kNothing;
    }
    const int count = int(versions.size());
    const auto index = [&](const SongRef& ref) { return int(std::ranges::find(versions, ref) - versions.begin()); };
    int at = used.size() == 1 ? index(used[0]) : count;
    if (at < count && count == 1 && has == used) return Wish::kNothing;
    // From other songs it goes on from the normal one.
    if (const auto normal = Normal(here); at == count && normal) at = index(*normal);
    if (at == count) at = step > 0 ? count - 1 : 0;
    const SongRef to = versions[size_t((at + step + count) % count)];
    Put(here, {to});
    playing_ = to;
    return Wish::kUse;
}

MusicMenu::Wish MusicMenu::Press(uint32_t buttons, uint32_t held)
{
    using P = colours::Presses;
    constexpr uint32_t kSides = P::kLeft | P::kRight;
    if (page_ == Page::kPlaces) buttons &= ~(held & (P::kUp | P::kDown) ? kSides : held & kSides);
    if (!buttons) return Wish::kNothing;
    return page_ == Page::kPlaces ? PressPlaces(buttons) : page_ == Page::kSongs ? PressSongs(buttons) : PressSets(buttons);
}

MusicMenu::Wish MusicMenu::PressPlaces(uint32_t buttons)
{
    using P = colours::Presses;
    const bool asked = std::exchange(asking_, false), replace = std::exchange(replacing_, 0) != 0;
    const Entry& here = Here();
    const bool everything = here.Everything();
    const int count = int(groups_[size_t(group_)].entries.size());
    if (buttons & P::kB) return Wish::kClose;
    if (buttons & (P::kA | P::kStart)) {
        const auto used = InUse(here);
        page_ = everything ? Page::kSets : Page::kSongs;
        set_ = everything ? std::max(SetInUse(), 1) : used.empty() ? int(kArcade) : used[0].set;
        while (everything && set_ < kSongSets && !HasSet(set_)) ++set_;
        if (everything && !HasSet(set_)) page_ = Page::kPlaces;
        row_ = 0;
        for (size_t i = 0; !everything && !used.empty() && i < Rows().size(); ++i)
            if (Rows()[i].ref == used[0]) row_ = int(i);
        return Quiet(Wish::kNothing);
    }
    if (buttons & P::kX) {
        const auto used = InUse(here);
        if (!everything && !used.empty()) return Listen(used[0]);
        return Quiet(Wish::kNothing);
    }
    if (buttons & P::kY) {
        if (!Changed(here)) return Wish::kNothing;
        if (!everything && (asked || Chosen(here).size() < 2)) {
            Put(here, {});
        } else if (asked) {
            choice_ = {};
        } else {
            asking_ = true;
            return Wish::kNothing;
        }
        playing_.reset();
        return Wish::kSave;
    }
    if (buttons & (P::kLB | P::kRB)) {
        ToGroup(buttons & P::kRB ? 1 : -1);
    } else if (buttons & (P::kUp | P::kDown)) {
        at_ = (at_ + (buttons & P::kDown ? 1 : count - 1)) % count;
    } else if (buttons & (P::kLeft | P::kRight)) {
        return ToVersion(buttons & P::kRight ? 1 : -1, replace);
    } else {
        return Wish::kNothing;
    }
    return Quiet(Wish::kNothing);
}

MusicMenu::Wish MusicMenu::PressSongs(uint32_t buttons)
{
    using P = colours::Presses;
    const auto& rows = Rows();
    const int count = int(rows.size());
    if (buttons & P::kB) {
        page_ = Page::kPlaces;
        return Quiet(Wish::kNothing);
    }
    if (buttons & (P::kLB | P::kRB | P::kLeft | P::kRight)) {
        ToSet(buttons & (P::kRB | P::kRight) ? 1 : -1);
        return Wish::kNothing;
    }
    if (!count) return Wish::kNothing;
    const SongRef ref = rows[size_t(row_)].ref;
    if (buttons & (P::kA | P::kStart)) {
        Put(Here(), {ref});
        playing_ = ref;
        return Wish::kUse;
    }
    if (buttons & P::kY) {
        SongList list = InUse(Here());
        if (!std::erase(list, ref)) list.push_back(ref);
        // Songs of a pack that isn't there now stay in it for when it is.
        for (const SongRef& saved : Chosen(Here()))
            if (SongsOf(packs_, saved).empty()) list.push_back(saved);
        Put(Here(), std::move(list));
        return Wish::kSave;
    }
    if (buttons & P::kX) return Listen(ref);
    if (buttons & (P::kUp | P::kDown)) row_ = (row_ + (buttons & P::kDown ? 1 : count - 1)) % count;
    return Wish::kNothing;
}

MusicMenu::Wish MusicMenu::PressSets(uint32_t buttons)
{
    using P = colours::Presses;
    // What's heard of a set: the main menu's song, or that of the first place that it has one for
    const auto heard = [&] {
        int place = kMainMenu;
        if (!HasMusic(packs_, set_, place))
            for (place = 0; place < kMainMenu && !HasMusic(packs_, set_, place);) ++place;
        return SongRef{uint8_t(set_), uint8_t(place), 0};
    };
    if (buttons & P::kB) {
        page_ = Page::kPlaces;
        return Quiet(Wish::kNothing);
    }
    const bool asked = std::exchange(asking_, false);
    if (buttons & (P::kA | P::kStart)) {
        const bool lists = [&] {
            for (int place = 0; place < kMusicPlaces; ++place)
                if (HasMusic(packs_, set_, place) && choice_.places[size_t(place)].size() > 1) return true;
            return false;
        }();
        if (lists && !asked) {
            asking_ = true;
            return Wish::kNothing;
        }
        // A place that this set has nothing for keeps what it has.
        for (int place = 0; place < kMusicPlaces; ++place)
            if (HasMusic(packs_, set_, place)) choice_.places[size_t(place)] = {{uint8_t(set_), uint8_t(OwnSongs(place)), 0}};
        playing_ = heard();
        return Wish::kUse;
    }
    if (buttons & P::kX) return Listen(heard());
    if (buttons & (P::kUp | P::kDown))
        do set_ = (set_ - 1 + (buttons & P::kDown ? 1 : kSongSets - 1)) % kSongSets + 1;
        while (!HasSet(set_));
    return Wish::kNothing;
}

}  // namespace sf3tsoereborn::menu
