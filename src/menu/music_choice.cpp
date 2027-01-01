#include "menu/music_choice.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>

#include "colours/colour_editor.h"
#include "colours/fighters.h"
#include "menu/music_setups.h"
#include "menu/old_music.h"

namespace sf3tsoereborn::menu {
namespace {

constexpr int kSelect = 16, kSelectToo = 17, kMainMenu = 18;
constexpr size_t kMostSongs = 200;  // in one playlist: more than the menu has
constexpr const char *kShort = "Short", *kOptionsBegin = "music-options", *kThemeList = "list:";
constexpr size_t kMostThemes = 64;  // more than there are fighters, or places
constexpr int kWinner = 54;         // the song of the page after a match, among the other music
constexpr const char *kOrders[] = {"shuffle", "in-order", "random", "repeat-one"}, *kSorts[] = {"name", "place", "length"};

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
    {49, "ENDING 2", ""},       {62, "STAFF ROLL", ""},          {63, "REMIX", "Unused in the game"},
    {51, "OPENING", ""},        {56, "STAGE SELECT", kShort},   {53, "NAME ENTRY", ""},
    {54, "WINNER", kShort},    {55, "JUDGEMENT", ""},           {59, "GILL", kShort},
    {57, "CONTINUE", kShort},  {58, "GAME OVER", kShort},      {50, "BEFORE A MATCH", kShort},
    // The arranged set's second song for the character select, 20 seconds that go round. The game has its files and never asks for it.
    {69, "CHARACTER SELECT 2", kShort},
};

// Where a pack has a song for each of two fighters
struct Two {
    int set, place;
    const char *first, *second;
};
constexpr Two kTwo[] = {{kNewGeneration, 9, "Sean", "Oro"}, {kSecondImpact, 0, "Alex", "Ken"}, {kSecondImpact, 9, "Sean", "Oro"}, {kSecondImpact, 11, "Yun", "Yang"}};

// What a song of the two packs is called in its own game: the place, as the sound test of the Double Impact disc has it ("EGYPT (URIEN)"; São Paulo
// spelled right). The packs' files are named after the place in 3rd Strike that they play at, and that's another one for some: 2nd Impact's Urien
// is in Egypt and not in Mexico, New Generation's Sean in New York and not in Brazil, and Gill's place is "UNKNOWN" only in 3rd Strike. An old
// stage said "Its normal song: Unknown, New Generation" before.
struct Home {
    int set, place, part;
    const char* name;
};
constexpr Home kHomes[] = {
    {kNewGeneration, 0, 0, "NEW YORK"}, {kNewGeneration, 1, 0, "MOSCOW"},   {kNewGeneration, 4, 0, "TOKYO"},      {kNewGeneration, 5, 0, "KYOTO"},
    {kNewGeneration, 8, 0, "NAIROBI"},  {kNewGeneration, 9, 1, "NEW YORK"}, {kNewGeneration, 9, 2, "AMAZON"},     {kNewGeneration, 10, 0, "LONDON"},
    {kNewGeneration, 11, 0, "HONG KONG"}, {kNewGeneration, 15, 0, "MEDITERRANEAN SEA"},
    {kSecondImpact, 0, 1, "NEW YORK"},  {kSecondImpact, 0, 2, "SAN FRANCISCO"}, {kSecondImpact, 1, 0, "MOSCOW"},  {kSecondImpact, 2, 0, "MUNICH"},
    {kSecondImpact, 4, 0, "TOKYO"},     {kSecondImpact, 5, 0, "KYOTO"},     {kSecondImpact, 7, 0, "MT. FUJI"},    {kSecondImpact, 8, 0, "NAIROBI"},
    {kSecondImpact, 9, 1, "SAO PAULO"}, {kSecondImpact, 9, 2, "AMAZON"},    {kSecondImpact, 10, 0, "LONDON"},     {kSecondImpact, 11, 1, "HONG KONG"},
    {kSecondImpact, 11, 2, "HONG KONG"}, {kSecondImpact, 14, 0, "EGYPT"},   {kSecondImpact, 15, 0, "HIDDEN SHRINE"},
};
// Nothing: it has none of its own there, and goes by the place in 3rd Strike (both songs of a place that has two, the menus' songs)
const char* HomeOf(const SongRef& ref)
{
    const auto home = std::ranges::find_if(kHomes, [&](const Home& one) { return one.set == ref.set && one.place == ref.from && one.part == ref.part; });
    return home == std::end(kHomes) ? nullptr : home->name;
}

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

// Nothing when it can't be one of ours: empty, or full of zeros after the power went
std::optional<std::string> TextOf(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::ostringstream all;
    all << in.rdbuf();  // a disk that can't be read leaves it empty, and doesn't throw
    std::string text = all.str();
    if (text.empty() || text.find('\0') != std::string::npos) return {};
    return text;
}

// No choice at all is a line with nothing on it.
std::optional<MusicChoice> Whole(const std::filesystem::path& file)
{
    const auto text = TextOf(file);
    if (!text) return {};
    const MusicChoice choice = MusicChoiceFrom(*text);
    if (choice == MusicChoice{} && text->find_first_not_of(" \t\r\n") != std::string::npos) return {};
    return choice;
}
std::optional<MusicOptions> WholeOptions(const std::filesystem::path& file)
{
    const auto text = TextOf(file);
    return text ? MusicOptionsFrom(*text) : std::nullopt;
}

std::filesystem::path With(std::filesystem::path file, const char* end) { return file += end; }

// `good`: the one that's there can be read. A broken one never takes the place of a good backup.
bool Write(const std::filesystem::path& file, const std::string& text, bool good)
{
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    const auto fresh = With(file, ".new");
    {
        std::ofstream out(fresh, std::ios::binary);
        out << text << '\n';
        out.close();
        if (!out) return false;
    }
    if (good) std::filesystem::copy_file(file, With(file, ".bak"), std::filesystem::copy_options::overwrite_existing, error);
    std::filesystem::rename(fresh, file, error);
    return !error;
}

// Q's own song is what the arcade mode is known for there: a theme only takes its place when the player says so.
bool KeepsItsOwn(std::string_view place) { return place == "13"; }

bool IsPlaceKey(std::string_view key) { return !key.empty() && std::ranges::all_of(key, [](char c) { return c >= '0' && c <= '9'; }); }
bool IsKey(std::string_view key)
{
    return !key.empty() && key.size() <= 40 && std::ranges::all_of(key, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

// "JAPAN SUZAKU" is "Japan Suzaku", and "AMAZON (Oro)" "Amazon (Oro)".
std::string Titled(std::string text)
{
    const auto letter = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '\''; };
    char before = ' ';
    for (char& c : text) {
        const char was = c;
        if (letter(before) && c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        before = was;
    }
    return text;
}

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
                   : !IsKey(key))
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

std::string ToText(const MusicOptions& options)
{
    std::string text = std::string(kOptionsBegin) + (options.advanced ? " view=advanced" : " view=simple") + " sort=" + kSorts[size_t(options.sort)];
    for (const auto& [place, order] : options.orders) text += " order." + place + "=" + kOrders[size_t(order)];
    if (!options.favourites.empty()) text += " favourites=" + Text(options.favourites, -1);
    if (!options.never.empty()) text += " never=" + Text(options.never, -1);
    for (const Playlist& list : options.playlists) {
        std::string name = list.name;
        std::ranges::replace(name, ' ', '_');
        text += " list." + list.id + "=" + name + "/" + Text(list.songs, -1);
    }
    for (const auto& [place, id] : options.plays) text += " use." + place + "=" + id;
    for (const auto& [fighter, theme] : options.themes) {
        if (theme.Empty()) continue;
        text += " theme." + fighter + "=" + (theme.list.empty() ? Text(theme.songs, -1) : kThemeList + theme.list);
        if (theme.order != Order::kShuffle) text += " theme-order." + fighter + "=" + kOrders[size_t(theme.order)];
    }
    for (const std::string& place : options.no_themes) text += " theme-off." + place + "=1";
    for (const std::string& place : options.with_themes) text += " theme-on." + place + "=1";
    if (options.theirs) text += " both=theirs";
    if (std::string name = NameFrom(options.setup); !name.empty()) {
        std::ranges::replace(name, ' ', '_');
        text += " setup=" + name + "/";  // with an end of its own: it's the last word, and a file that was cut off ends in the middle of it
    }
    return text;
}

std::optional<MusicOptions> MusicOptionsFrom(std::string_view text)
{
    std::istringstream words{std::string(text)};
    std::string word;
    if (!(words >> word) || word != kOptionsBegin) return {};
    MusicOptions options;
    const auto songs = [](const std::string& value, SongList& list) {
        std::istringstream each(value);
        for (std::string one; std::getline(each, one, ',');)
            if (const auto ref = RefFrom(one, -1); ref && std::ranges::find(list, *ref) == list.end() && list.size() < kMostSongs) list.push_back(*ref);
    };
    while (words >> word) {
        const size_t equals = word.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = word.substr(0, equals), value = word.substr(equals + 1);
        if (key == "view") options.advanced = value == "advanced";
        if (key == "both") options.theirs = value == "theirs";
        if (key == "setup" && value.ends_with('/')) {
            std::string name = value.substr(0, value.size() - 1);
            std::ranges::replace(name, '_', ' ');
            options.setup = NameFrom(name);
        }
        if (key == "sort")
            if (const auto sort = std::ranges::find(kSorts, value); sort != std::end(kSorts)) options.sort = Sort(sort - std::begin(kSorts));
        if (key == "favourites") songs(value, options.favourites);
        if (key == "never") songs(value, options.never);
        if (key.starts_with("list.") && IsPlaceKey(key.substr(5)) && key.size() < 14 && options.playlists.size() < kMostPlaylists) {
            const size_t end = std::min(value.find('/'), value.size());
            Playlist list{key.substr(5), value.substr(0, end), {}};
            if (std::ranges::find(options.playlists, list.id, &Playlist::id) != options.playlists.end()) continue;
            std::ranges::replace(list.name, '_', ' ');
            list.name = NameFrom(list.name);
            if (list.name.empty()) list.name = "PLAYLIST";
            if (end < value.size()) songs(value.substr(end + 1), list.songs);
            options.playlists.push_back(std::move(list));
        }
        if (key.starts_with("use.") && IsKey(key.substr(4))) options.plays[key.substr(4)] = value;
        if (key.starts_with("theme.") && IsKey(key.substr(6)) && (options.themes.size() < kMostThemes || options.themes.contains(key.substr(6)))) {
            Theme& theme = options.themes[key.substr(6)];
            theme.songs.clear();
            theme.list = value.starts_with(kThemeList) ? value.substr(std::string_view(kThemeList).size()) : "";
            if (theme.list.empty()) songs(value, theme.songs);
        }
        if (key.starts_with("theme-order.") && IsKey(key.substr(12)) && (options.themes.size() < kMostThemes || options.themes.contains(key.substr(12))))
            if (const auto order = std::ranges::find(kOrders, value); order != std::end(kOrders) && Order(order - std::begin(kOrders)) != Order::kRandom)
                options.themes[key.substr(12)].order = Order(order - std::begin(kOrders));
        if (key.starts_with("theme-off.") && IsKey(key.substr(10)) && value == "1" && options.no_themes.size() < kMostThemes) options.no_themes.insert(key.substr(10));
        if (key.starts_with("theme-on.") && KeepsItsOwn(key.substr(9)) && value == "1") options.with_themes.insert(key.substr(9));
        if (key.starts_with("order.") && IsKey(key.substr(6)))
            if (const auto order = std::ranges::find(kOrders, value); order != std::end(kOrders)) options.orders[key.substr(6)] = Order(order - std::begin(kOrders));
    }
    std::erase_if(options.never, [&](const SongRef& ref) { return std::ranges::find(options.favourites, ref) != options.favourites.end(); });
    std::erase_if(options.plays, [&](const auto& use) { return PlaylistName(options, use.second).empty(); });
    // An order alone is no theme, nor is a playlist that's gone.
    std::erase_if(options.themes, [&](const auto& theme) { return theme.second.Empty() || (!theme.second.list.empty() && PlaylistName(options, theme.second.list).empty()); });
    // Nor has one song an order.
    for (auto& [fighter, theme] : options.themes)
        if (theme.list.empty() && theme.songs.size() < 2) theme.order = Order::kShuffle;
    return options;
}

bool SaveMusicChoice(const std::filesystem::path& file, const MusicChoice& choice) { return Write(file, ToText(choice), Whole(file).has_value()); }
bool SaveMusicOptions(const std::filesystem::path& file, const MusicOptions& options) { return Write(file, ToText(options), WholeOptions(file).has_value()); }

std::optional<MusicOptions> ReadMusicOptions(const std::filesystem::path& file)
{
    // Who takes the file away wants to start afresh, as with the choice.
    if (std::error_code error; !std::filesystem::exists(file, error)) return {};
    auto options = WholeOptions(file);
    return options ? options : WholeOptions(With(file, ".bak"));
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
    // A song in one file: of kind 2 the game starts it again at its end, in a fight as in the menus: always at its very start, whatever the
    // file says of a loop (game_sets.h has what's done where the loop is inside). Kind 0 is for what's heard once.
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

SongList Library(const MusicPacksSongs& packs)
{
    SongList all;
    for (int set = 1; set <= kOtherSongs; ++set)
        for (const SongRow& row : SongRows(packs, set)) {
            const bool both = !row.ref.part && std::ranges::any_of(kTwo, [&](const Two& two) { return two.set == set && two.place == row.ref.from; });
            if (!both && !(set == kOtherSongs && row.about == kShort) && !SongsOf(packs, row.ref).empty()) all.push_back(row.ref);
        }
    return all;
}

SongList ChosenFor(const SongList& library, const MusicChoice& choice, const MusicOptions& options, const std::string& place)
{
    if (const auto list = options.plays.find(place); list != options.plays.end()) return PlaylistSongs(library, options, list->second);
    if (IsPlaceKey(place)) {
        int number = -1;
        std::from_chars(place.data(), place.data() + place.size(), number);
        return number >= 0 && number < kMusicPlaces ? choice.places[size_t(number)] : SongList{};
    }
    const auto chosen = choice.old.find(place);
    return chosen != choice.old.end() ? chosen->second : SongList{};
}

namespace {

// By the game's numbers
constexpr const char* kFighterKeys[] = {"gill", "alex", "ryu", "yun", "dudley", "necro", "hugo", "ibuki", "elena", "oro",
                                        "yang", "ken", "sean", "urien", "akuma", "chun-li", "makoto", "q", "twelve", "remy"};

// When none would be left, "never" doesn't count. One for both fighters of a stage counts for each of the two.
void WithoutNever(const MusicOptions& options, SongList& songs)
{
    SongList may;
    std::ranges::copy_if(songs, std::back_inserter(may), [&](const SongRef& ref) {
        return std::ranges::none_of(options.never, [&](const SongRef& no) { return no.set == ref.set && no.from == ref.from && (no.part == ref.part || !no.part); });
    });
    // A song that's alone was picked by hand.
    if (!may.empty() && songs.size() > 1) songs = std::move(may);
}

}  // namespace

Plan PlanOf(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options, const std::string& place, int like)
{
    Plan plan{place, Playable(packs, ChosenFor(library, choice, options, place)), Order::kShuffle};
    const auto order = options.orders.find(place);
    if (order != options.orders.end()) plan.order = order->second;
    // The menus' songs, and that of the page after a match, go on at other times than those of the matches.
    if (const auto list = options.plays.find(place); list != options.plays.end() && !plan.songs.empty() && plan.order != Order::kRandom && place != "16" && place != "18" && place != kWinMusic)
        plan.turns = "list " + list->second + " " + kOrders[size_t(plan.order)];
    if (plan.songs.empty() && like >= 0) {
        Plan theirs = PlanOf(packs, library, choice, options, std::to_string(like));
        if (order == options.orders.end()) return theirs;
        plan.songs = Playable(packs, ChosenFor(library, choice, options, std::to_string(like)));
    }
    if (plan.order == Order::kInOrder || plan.order == Order::kRepeatOne) return plan;
    if (plan.order == Order::kRandom) plan.songs = library;
    WithoutNever(options, plan.songs);
    return plan;
}

std::string_view FighterKey(int fighter) { return fighter >= 0 && fighter < int(std::size(kFighterKeys)) ? kFighterKeys[fighter] : std::string_view(); }

std::vector<std::string> ThemesOf(int first, int second, std::optional<int> mine)
{
    std::vector<std::string> keys;
    for (const int fighter : mine == 1 ? std::array{second, first} : std::array{first, second})
        if (const auto key = FighterKey(fighter); !key.empty() && std::ranges::find(keys, key) == keys.end()) keys.emplace_back(key);
    return keys;
}

bool ThemesOn(const MusicOptions& options, std::string_view place) { return KeepsItsOwn(place) ? options.with_themes.contains(place) : !options.no_themes.contains(place); }

Plan PlanOfTheme(const MusicPacksSongs& packs, const SongList& library, const MusicOptions& options, const std::string& fighter)
{
    const auto theme = options.themes.find(fighter);
    if (theme == options.themes.end()) return {"theme " + fighter, {}, Order::kShuffle};
    const Theme& own = theme->second;
    Plan plan{"theme " + fighter, Playable(packs, own.list.empty() ? own.songs : PlaylistSongs(library, options, own.list)), own.order == Order::kRandom ? Order::kShuffle : own.order};
    // A playlist goes on where the stages that have it left off.
    if (!own.list.empty() && !plan.songs.empty()) plan.turns = "list " + own.list + " " + kOrders[size_t(plan.order)];
    if (plan.order == Order::kShuffle) WithoutNever(options, plan.songs);
    return plan;
}

Plan PlanOf(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options, const std::string& place, int like,
            const std::vector<std::string>& fighters)
{
    for (const std::string& fighter : ThemesOn(options, place) ? fighters : std::vector<std::string>()) {
        Plan plan = PlanOfTheme(packs, library, options, fighter);
        if (!plan.songs.empty()) return plan;  // else its pack isn't there now: the next one's, or the place's
    }
    return PlanOf(packs, library, choice, options, place, like);
}

SongRef Turns::Pick(Turn& turn, const std::optional<SongRef>& after)
{
    const SongList& songs = turn.songs;
    if (turn.order == Order::kRepeatOne || songs.size() < 2) return songs[0];
    if (turn.order == Order::kInOrder) {
        const auto was = after ? std::ranges::find(songs, *after) : songs.end();
        return was == songs.end() || was + 1 == songs.end() ? songs[0] : was[1];
    }
    const bool shuffle = turn.order == Order::kShuffle;
    if (shuffle && turn.left.empty()) turn.left = songs;
    // The one that was heard last comes anywhere but first when all come again.
    SongList may = shuffle ? turn.left : songs;
    if (after && may.size() > 1) std::erase(may, *after);
    const SongRef pick = may[std::uniform_int_distribution<size_t>(0, may.size() - 1)(numbers_)];
    std::erase(turn.left, pick);
    return pick;
}

bool Turns::Sync(const Plan& plan, bool plays)
{
    const auto [found, fresh] = turns_.try_emplace(plan.turns);
    Turn& turn = found->second;
    if (fresh) turn.heard = plays;
    if (!fresh && turn.songs == plan.songs && turn.order == plan.order) return false;
    const auto was = turn.now;
    // IN ORDER goes on after the song that was heard, also when that one was taken out.
    std::optional<SongRef> after = was;
    if (was && turn.heard && plan.order == Order::kInOrder && std::ranges::find(plan.songs, *was) == plan.songs.end())
        for (auto song = std::ranges::find(turn.songs, *was); song != turn.songs.begin();)
            if (std::ranges::find(plan.songs, *--song) != plan.songs.end()) {
                after = *song;
                break;
            }
    turn.songs = plan.songs;
    turn.order = plan.order;
    turn.left.clear();
    if (turn.songs.empty()) {
        turn.now.reset(), turn.next.reset();
        return was.has_value();
    }
    // One that has just been heard, and still is one of them, isn't cut short in the menus and doesn't come again at once.
    if (turn.heard && was && turn.order != Order::kRepeatOne && std::ranges::find(turn.songs, *was) != turn.songs.end()) {
        turn.left = turn.songs;
        std::erase(turn.left, *was);
    } else {
        turn.now = Pick(turn, turn.heard ? after : std::nullopt);
        turn.heard = plays;
    }
    turn.next = Pick(turn, turn.now);
    return turn.now != was;
}

bool Turns::Next(const std::string& place)
{
    const auto found = turns_.find(place);
    if (found == turns_.end() || !found->second.now) return false;
    Turn& turn = found->second;
    if (!std::exchange(turn.heard, true)) return false;
    const auto was = std::exchange(turn.now, turn.next);
    turn.next = Pick(turn, turn.now);
    return turn.now != was;
}

std::optional<SongRef> Turns::Now(const std::string& place) const
{
    const auto found = turns_.find(place);
    return found == turns_.end() ? std::nullopt : found->second.now;
}

std::optional<SongRef> Turns::Upcoming(const std::string& place) const
{
    const auto found = turns_.find(place);
    return found == turns_.end() ? std::nullopt : found->second.heard ? found->second.next : found->second.now;
}

std::vector<Song> WithSongs(std::vector<Song> game, int place, std::vector<Song> songs)
{
    // As in the game's own sets, the third part of a match has the first song again.
    if (songs.size() == 2) songs.push_back(songs[0]);
    for (Song& song : songs) song.place = place;
    return WithPack(std::move(game), songs);
}

std::vector<Song> ChosenSongs(std::vector<Song> game, const MusicPacksSongs& packs, const MusicChoice& choice, const MusicOptions& options, const SongList& library,
                              const Turns& turns)
{
    for (int place = 0; place < kMusicPlaces; ++place) {
        if (place == kSelectToo) continue;  // it always has the first one's
        const Plan plan = PlanOf(packs, library, choice, options, std::to_string(place));
        if (!plan.songs.empty()) game = WithSongs(std::move(game), place, SongsOf(packs, turns.Now(plan.turns).value_or(plan.songs[0])));
    }
    return game;
}

void UseSet(const MusicPacksSongs& packs, int set, MusicChoice& choice, MusicOptions& options)
{
    // A place that the set has nothing for keeps what it has.
    for (int place = 0; place < kMusicPlaces; ++place) {
        if (set && !HasMusic(packs, set, place)) continue;
        choice.places[size_t(place)] = set ? SongList{{uint8_t(set), uint8_t(OwnSongs(place)), 0}} : SongList{};
        options.orders.erase(std::to_string(place));
        options.plays.erase(std::to_string(place));
    }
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
        // And what was made from the Double Impact disc (old_music.h), when it's there
        for (const OldSong& old : OldSongs())
            if (HasMusic(packs, set, OldSongPlace(old))) rows.push_back({{uint8_t(set), uint8_t(OldSongPlace(old)), 0}, old.name, old.brief ? kShort : ""});
        return rows;
    }
    for (const Named& named : kNamed) {
        if (!HasMusic(packs, set, named.place)) continue;
        const SongRef ref{uint8_t(set), uint8_t(named.place), 0};
        const bool pack = set == kNewGeneration || set == kSecondImpact;
        const auto two = std::ranges::find_if(kTwo, [&](const Two& one) { return one.set == set && one.place == named.place; });
        // A pack's song has the name of its place in its own game, and a place's two songs together that of the place in 3rd Strike.
        const auto name = [&](const SongRef& one) { return HomeOf(one) ? HomeOf(one) : named.name; };
        if (two == std::end(kTwo)) {
            rows.push_back({ref, name(ref), pack ? std::string(FightersOf(set, named)) : named.title});
            continue;
        }
        rows.push_back({ref, named.name, "Both, one each round"});
        rows.push_back({{ref.set, ref.from, 1}, name({ref.set, ref.from, 1}), two->first});
        rows.push_back({{ref.set, ref.from, 2}, name({ref.set, ref.from, 2}), two->second});
    }
    return rows;
}

std::string SongName(const MusicPacksSongs& packs, const SongRef& ref)
{
    const auto rows = SongRows(packs, ref.set);
    const auto row = std::ranges::find(rows, ref, &SongRow::ref);
    if (row == rows.end()) return "";
    // With its fighter, as the disc's sound test says it: "NEW YORK (Alex)" and "NEW YORK (Sean)" are two songs of New Generation.
    return row->name + (HomeOf(ref) ? " (" + row->about + ")" : "");
}

std::string SongTitle(const MusicPacksSongs& packs, const SongRef& ref)
{
    const auto named = std::ranges::find(kNamed, int(ref.from), &Named::place);
    const bool titled = ref.set >= kArcade && ref.set <= kOnlineEdition && named != std::end(kNamed) && *named->title;
    return titled ? named->title : SongName(packs, ref);
}

int ShownSet(const SongRef& ref)
{
    const OldSong* const old = ref.set == kOtherSongs ? OldSongAt(ref.from) : nullptr;
    return !old ? ref.set : old->game == 1 ? int(kNewGeneration) : int(kSecondImpact);
}

const char* SetLabel(int set)
{
    constexpr const char* kNames[] = {"Mixed", "New Generation", "2nd Impact", "Arcade", "Arranged", "Online Edition", "Other music"};
    return kNames[set > 0 && set <= kOtherSongs ? set : 0];
}

std::string SongLabel(const MusicPacksSongs& packs, const SongRef& ref)
{
    // A title is written as it is: "Jazzy NYC '99".
    std::string name = SongTitle(packs, ref);
    const bool made = ref.set == kOtherSongs && OldSongAt(ref.from);
    if (name.empty()) return made ? "Needs the old songs" : ref.set == kNewGeneration ? "Needs Music Pack 1" : ref.set == kSecondImpact ? "Needs Music Pack 2" : "Its file isn't there";
    if (name == SongName(packs, ref)) name = Titled(std::move(name));
    return ref.set == kOtherSongs && !made ? name : name + ", " + SetLabel(ShownSet(ref));
}

namespace {

// All songs, as they're picked from
std::vector<Picked> AllSongs(const MusicPacksSongs& packs)
{
    std::vector<Picked> all;
    int game = 0;
    for (const int set : {int(kArcade), int(kArranged), int(kOnlineEdition), int(kSecondImpact), int(kNewGeneration), kOtherSongs}) {
        const bool third = set >= kArcade && set <= kOnlineEdition;
        if (!third) ++game;
        const auto rows = SongRows(packs, set);
        for (size_t i = 0; i < rows.size(); ++i) {
            const SongRow& row = rows[i];
            const std::string title = SongTitle(packs, row.ref);
            Picked song{row.ref, third && title != SongName(packs, row.ref) ? title : Titled(row.name), row.about, "", "", 100 * game, {}};
            const auto named = std::ranges::find(kNamed, int(row.ref.from), &Named::place);
            if (set != kOtherSongs) song.place += int(named - std::begin(kNamed));
            else if (const OldSong* const old = OldSongAt(row.ref.from)) song.place = 100 * (old->game == 2 ? 1 : 2) + 50 + int(i);  // after its game's stages
            else song.place += int(i);
            if (third) song.from = *named->title ? Titled(named->name) : "", song.who = named->fighters;
            for (const char c : song.name) song.key += c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
            if (song.key.starts_with("the ")) song.key.erase(0, 4);
            all.push_back(std::move(song));
        }
    }
    return all;
}

}  // namespace

MusicMenu::MusicMenu(const MusicPacksSongs& packs, const MusicChoice& now, const std::array<uint8_t, kMusicPlaces>& own, const std::vector<OldPlace>& old,
                     const MusicOptions& options, const Turns* turns)
    : packs_(packs), library_(Library(packs)), all_(AllSongs(packs)), choice_(now), options_(options), turns_(turns), own_(own)
{
    for (const Picked& song : all_) has_[song.ref.set] = true;
    constexpr size_t kFighters = 3, kMenus = 4;
    groups_ = {{"STAGES", {{"EVERYTHING", "All of 3rd Strike at once", {}, {}, {}, -1, {}}}}, {"2ND IMPACT", {}}, {"NEW GENERATION", {}}, {"CHARACTERS", {}, true}, {"MENUS", {}}};
    for (int place = 0; place < kMusicPlaces; ++place) groups_[0].entries[0].places.push_back(place);
    for (const Named& named : kNamed) {
        Entry entry{named.name, named.fighters, {named.place}, {}, {}, -1, {}};
        if (named.place == kSelect) entry.places.push_back(kSelectToo);
        groups_[named.place >= kSelect ? kMenus : 0].entries.push_back(std::move(entry));
    }
    for (const OldPlace& stage : old) groups_[stage.game == 0 ? 0 : 3 - stage.game].entries.push_back({stage.name, stage.fighter, {}, stage.id, stage.normal, stage.like, stage.country});
    // By the game's numbers, with the names that the colour menu has
    for (int fighter = 0; !FighterKey(fighter).empty(); ++fighter)
        groups_[kFighters].entries.push_back({colours::kRoster[size_t(fighter)].name, "", {}, {}, {}, -1, {}, {}, std::string(FighterKey(fighter))});
    // Training has no song of its own: what the stage has. The page after a match has one.
    const SongRef winner{uint8_t(kOtherSongs), uint8_t(kWinner), 0};
    groups_[kMenus].entries.push_back({"TRAINING", "", {}, kTrainingMusic, {}, -1, {}, "Instead of the stage's music, in Training."});
    groups_[kMenus].entries.push_back({"WIN SCREEN", "", {}, kWinMusic, SongsOf(packs_, winner).empty() ? std::nullopt : std::optional(winner), -1, {}, "The page after a match."});
    std::erase_if(groups_, [](const Group& group) { return group.entries.empty(); });
    KeepNow(setups_, choice_, options_);  // until SetSetups says otherwise there's the one that everybody has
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
    if (entry.Everything()) return choice_ != MusicChoice{} || !options_.orders.empty() || !options_.plays.empty() || !ThemesAsUsual(entry);
    if (entry.Theme()) return options_.themes.contains(entry.fighter);
    if (options_.orders.contains(entry.Key()) || options_.plays.contains(entry.Key())) return true;
    if (entry.places.empty()) return choice_.old.contains(entry.old);
    return std::ranges::any_of(entry.places, [&](int place) { return !choice_.places[size_t(place)].empty(); });
}

SongList MusicMenu::Chosen(const Entry& entry) const
{
    if (!entry.Theme()) return entry.Everything() ? SongList{} : ChosenFor(library_, choice_, options_, entry.Key());
    const auto theme = options_.themes.find(entry.fighter);
    return theme == options_.themes.end() ? SongList{} : theme->second.list.empty() ? theme->second.songs : PlaylistSongs(library_, options_, theme->second.list);
}

SongList MusicMenu::Untouched(const Entry& entry) const
{
    if (entry.places.empty() && entry.like >= 0)
        if (SongList theirs = Playable(packs_, ChosenFor(library_, choice_, options_, std::to_string(entry.like))); !theirs.empty()) return theirs;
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
    if (entry.Everything() || entry.Theme() || entry.Extra()) return all;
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

int MusicMenu::First() const { return std::clamp(at_ - Seen() / 2, 0, std::max(0, int(groups_[size_t(group_)].entries.size()) - Seen())); }

Order MusicMenu::OrderHere(const Entry& entry) const
{
    if (entry.Theme()) return PlanOfTheme(packs_, library_, options_, entry.fighter).order;
    return entry.Everything() ? Order::kShuffle : PlanOf(packs_, library_, choice_, options_, entry.Key(), entry.like).order;
}

bool MusicMenu::CanOrder(const Entry& entry) const { return !entry.Everything() && (InUse(entry).size() > 1 || OrderHere(entry) == Order::kRandom); }

std::optional<SongRef> MusicMenu::Upcoming(const Entry& entry) const
{
    if (!turns_ || entry.Everything()) return {};
    const Plan plan = entry.Theme() ? PlanOfTheme(packs_, library_, options_, entry.fighter) : PlanOf(packs_, library_, choice_, options_, entry.Key(), entry.like);
    const auto next = turns_->Upcoming(plan.turns);
    return next && std::ranges::find(plan.songs, *next) != plan.songs.end() ? next : std::nullopt;
}

size_t MusicMenu::InRandom() const
{
    MusicOptions any = options_;
    any.orders["any"] = Order::kRandom;
    return PlanOf(packs_, library_, {}, any, "any").songs.size();
}

const Picked* MusicMenu::Known(const SongRef& ref) const
{
    const auto found = std::ranges::find(all_, ref, &Picked::ref);
    return found == all_.end() ? nullptr : &*found;
}

bool MusicMenu::Favourite(const SongRef& ref) const { return std::ranges::find(options_.favourites, ref) != options_.favourites.end(); }
bool MusicMenu::Never(const SongRef& ref) const { return std::ranges::find(options_.never, ref) != options_.never.end(); }

std::vector<const MusicMenu::Entry*> MusicMenu::Targets() const
{
    std::vector<const Entry*> targets;
    for (const Entry& entry : groups_[size_t(copy_group_)].entries)
        if (!entry.Everything() && (&entry != &Here() || !copy_list_.empty())) targets.push_back(&entry);
    return targets;
}

std::vector<const MusicMenu::Entry*> MusicMenu::Replaced() const
{
    std::vector<const Entry*> replaced;
    for (const Group& group : groups_)
        for (const Entry& entry : group.entries)
            if (Ticked(entry) && Changed(entry) && (copy_list_.empty() || ListOf(entry) != copy_list_ || OrderHere(entry) == Order::kRandom)) replaced.push_back(&entry);
    return replaced;
}

void MusicMenu::SetLengths(const SongLengths& lengths)
{
    for (Picked& song : all_) {
        song.seconds.clear();
        for (const Song& one : EachOnce(SongsOf(packs_, song.ref))) {
            const auto found = lengths.find(one.name);
            if (found == lengths.end()) {
                song.seconds.clear();
                break;
            }
            song.seconds.push_back(found->second);
        }
        lengths_ |= !song.seconds.empty();
    }
    if (page_ == Page::kSongs) ShowSongs(row_ < int(rows_.size()) ? std::optional(rows_[size_t(row_)].ref) : std::nullopt);
}

int MusicMenu::SetInUse() const
{
    // Everything is a set's when all that it has songs for is.
    for (int place = 0; place < kMusicPlaces; ++place)
        if (options_.plays.contains(std::to_string(place))) return -1;
    for (int place = 0; place < kMusicPlaces; ++place)
        if (const auto order = options_.orders.find(std::to_string(place)); order != options_.orders.end() && order->second == Order::kRandom) return -1;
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
    if (entry.Theme()) {
        if (list.empty()) {
            options_.themes.erase(entry.fighter);
            return;
        }
        Theme& theme = options_.themes[entry.fighter];
        theme.list.clear();
        if (list.size() < 2) theme.order = Order::kShuffle;
        theme.songs = std::move(list);
        return;
    }
    options_.plays.erase(entry.Key());
    if (const auto order = options_.orders.find(entry.Key()); list.size() < 2 && order != options_.orders.end() && order->second != Order::kRandom) options_.orders.erase(order);
    if (!LikeAny(entry) && list == Untouched(entry)) list.clear();
    for (const int place : entry.places) choice_.places[size_t(place)] = list;
    if (!entry.places.empty()) return;
    if (list.empty()) choice_.old.erase(entry.old);
    else choice_.old[entry.old] = std::move(list);
}

// The place that it's like plays any song. Its normal one then has to be chosen, or it would play any as well.
bool MusicMenu::LikeAny(const Entry& entry) const
{
    return entry.like >= 0 && PlanOf(packs_, library_, choice_, options_, std::to_string(entry.like)).order == Order::kRandom;
}

std::string MusicMenu::ListHeard(const Entry& entry) const
{
    if (entry.like < 0 || entry.Everything() || options_.plays.contains(entry.Key()) || !Chosen(entry).empty()) return ListOf(entry);
    const auto theirs = options_.plays.find(std::to_string(entry.like));
    return theirs == options_.plays.end() ? "" : theirs->second;
}

void MusicMenu::PutOrder(const Entry& entry, Order order)
{
    if (entry.Theme()) {
        // Never any song: a theme is the fighter's own.
        if (const auto theme = options_.themes.find(entry.fighter); theme != options_.themes.end())
            theme->second.order = order == Order::kRandom || InUse(entry).size() < 2 ? Order::kShuffle : order;
        return;
    }
    if (order != Order::kRandom && LikeAny(entry) && Chosen(entry).empty()) {
        if (const std::string theirs = ListHeard(entry); !theirs.empty()) PutPlaylist(entry, theirs);
        else Put(entry, InUse(entry));
    }
    options_.orders.erase(entry.Key());
    if (order == Order::kRandom || InUse(entry).size() > 1 ? OrderHere(entry) != order : OrderHere(entry) == Order::kRandom) options_.orders[entry.Key()] = order;
}

void MusicMenu::Reset(const Entry& entry)
{
    options_.orders.erase(entry.Key());
    Put(entry, {});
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
    do group_ = (group_ + step + count) % count;
    while (Hidden(group_));
    at_ = 0;
}

bool MusicMenu::Hidden(int group) const
{
    return groups_[size_t(group)].themes && (!Advanced() || (page_ == Page::kCopy && copy_list_.empty() && OnlyOrder()));
}

std::vector<int> MusicMenu::Tabs() const
{
    std::vector<int> shown;
    for (int group = 0; group < int(groups_.size()); ++group)
        if (!Hidden(group)) shown.push_back(group);
    return shown;
}

std::vector<MusicMenu::Row> MusicMenu::RowsOf(const Entry& entry) const
{
    if (entry.Theme()) return {};  // its buttons do it all
    if (entry.Everything()) return {kMusicRow, kThemesRow};
    return entry.Stage() ? std::vector{kMusicRow, kOrderRow, kThemesRow} : std::vector{kMusicRow, kOrderRow};
}

std::vector<const MusicMenu::Entry*> MusicMenu::Stages() const
{
    std::vector<const Entry*> stages;
    for (const Group& group : groups_)
        for (const Entry& entry : group.entries)
            if (entry.Stage()) stages.push_back(&entry);
    return stages;
}

MusicMenu::Themes MusicMenu::ThemesHere(const Entry& entry) const
{
    if (!entry.Everything()) return ThemesOn(options_, entry.Key()) ? Themes::kOn : Themes::kOff;
    // Q's doesn't stand in the way of "on": it's off until somebody turns it on.
    size_t on = 0, off = 0;
    for (const Entry* stage : Stages())
        if (ThemesOn(options_, stage->Key())) ++on;
        else if (!KeepsItsOwn(stage->Key())) ++off;
    return !off ? Themes::kOn : on ? Themes::kMixed : Themes::kOff;
}

bool MusicMenu::ThemesAsUsual(const Entry& entry) const
{
    if (entry.Everything()) return options_.no_themes.empty() && options_.with_themes.empty();
    return !options_.no_themes.contains(entry.Key()) && !options_.with_themes.contains(entry.Key());
}

void MusicMenu::PutThemes(const Entry& entry, bool on)
{
    if (entry.Everything()) {
        // On: as if nobody had ever turned one off, also on stages that aren't on this PC now. Q's stays as it is then.
        options_.no_themes.clear();
        if (on) return;
        options_.with_themes.clear();
        for (const Entry* stage : Stages())
            if (!KeepsItsOwn(stage->Key())) options_.no_themes.insert(stage->Key());
        return;
    }
    const std::string key = entry.Key();
    options_.no_themes.erase(key);
    options_.with_themes.erase(key);
    if (on && KeepsItsOwn(key)) options_.with_themes.insert(key);
    if (!on && !KeepsItsOwn(key)) options_.no_themes.insert(key);
}

std::vector<const MusicMenu::Entry*> MusicMenu::WithTheme() const
{
    std::vector<const Entry*> with;
    for (const Group& group : groups_)
        for (const Entry& entry : group.entries)
            if (entry.Theme() && !PlanOfTheme(packs_, library_, options_, entry.fighter).songs.empty()) with.push_back(&entry);
    return with;
}

std::vector<const MusicMenu::Entry*> MusicMenu::WithoutThemes() const
{
    std::vector<const Entry*> without;
    for (const Entry* stage : Stages())
        if (!ThemesOn(options_, stage->Key())) without.push_back(stage);
    return without;
}

bool MusicMenu::ThemeFirst(const Entry& entry) const { return entry.Stage() && ThemesOn(options_, entry.Key()) && !WithTheme().empty(); }

void MusicMenu::ShowSongs(const std::optional<SongRef>& at)
{
    rows_.clear();
    std::ranges::copy_if(all_, std::back_inserter(rows_), [&](const Picked& song) {
        const int set = ShownSet(song.ref);
        return tab_ == kAll || (tab_ == kFavourites && Favourite(song.ref)) || (tab_ == kThirdStrike && set >= kArcade && set <= kOnlineEdition) ||
               (tab_ == kSecond && set == kSecondImpact) || (tab_ == kNew && set == kNewGeneration) || (tab_ == kOther && set == kOtherSongs);
    });
    std::ranges::stable_sort(rows_, [&](const Picked& a, const Picked& b) {
        if (SortNow() == Sort::kName && a.key != b.key) return a.key < b.key;
        const auto length = [](const Picked& song) { return song.seconds.empty() ? 1 << 20 : song.seconds[0]; };
        if (SortNow() == Sort::kLength && length(a) != length(b)) return length(a) < length(b);
        return a.place < b.place;
    });
    // On to the same song, or to the same stage's
    row_ = 0;
    if (!at) return;
    auto same = std::ranges::find(rows_, *at, &Picked::ref);
    if (same == rows_.end())
        same = std::ranges::find_if(rows_, [&](const Picked& song) { return song.ref.from == at->from && (song.ref.set == kOtherSongs) == (at->set == kOtherSongs); });
    if (same != rows_.end()) row_ = int(same - rows_.begin());
}

void MusicMenu::Jump(int step)
{
    const int count = int(rows_.size());
    if (SortNow() == Sort::kLength) {
        // Ten on, but never past the end without stopping there
        const int to = row_ + 10 * step;
        row_ = row_ == (step > 0 ? count - 1 : 0) ? (step > 0 ? 0 : count - 1) : std::clamp(to, 0, count - 1);
        return;
    }
    const auto group = [&](int row) { return SortNow() == Sort::kName ? int(rows_[size_t(row)].key[0]) : rows_[size_t(row)].place; };
    const auto start = [&](int row) {
        while (row > 0 && group(row - 1) == group(row)) --row;
        return row;
    };
    if (step > 0) {
        const int was = group(row_);
        while (row_ < count && group(row_) == was) ++row_;
        if (row_ == count) row_ = 0;
    } else {
        const int first = start(row_);
        row_ = first < row_ ? first : start((row_ + count - 1) % count);
    }
}

MusicMenu::Wish MusicMenu::ToOrder(int step)
{
    const Entry& here = Here();
    std::vector<Order> may{Order::kShuffle};
    if (here.Theme() && InUse(here).size() > 1) may = {Order::kShuffle, Order::kInOrder, Order::kRepeatOne};
    else if (here.Theme()) return Wish::kNothing;
    else if (InUse(here).size() > 1) may = {Order::kShuffle, Order::kInOrder, Order::kRandom, Order::kRepeatOne};
    else if (!library_.empty()) may.push_back(Order::kRandom);
    if (may.size() < 2) return Wish::kNothing;
    const int count = int(may.size()), at = int(std::ranges::find(may, OrderHere(here)) - may.begin()) % count;
    PutOrder(here, may[size_t((at + step + count) % count)]);
    return Wish::kSave;
}

MusicMenu::Wish MusicMenu::ToVersion(int step, bool asked)
{
    const Entry& here = Here();
    const SongList versions = Versions(here), used = InUse(here), chosen = Chosen(here);
    if (versions.empty()) return Wish::kNothing;
    // What would be lost, with songs that can't play now
    const SongList& has = chosen.empty() ? used : chosen;
    if (!asked && (!ListOf(here).empty() || has.size() > 1 || (has.size() == 1 && !Own(here, has[0])))) {
        replacing_ = std::max(has.size(), size_t(1));
        return Wish::kNothing;
    }
    if (OrderHere(here) == Order::kRandom) {
        // From any song it goes back to its own.
        const SongRef own = used.size() == 1 && std::ranges::find(versions, used[0]) != versions.end() ? used[0] : Normal(here).value_or(versions[0]);
        Put(here, {own});
        PutOrder(here, Order::kShuffle);
        playing_ = own;
        return Wish::kUse;
    }
    const int count = int(versions.size());
    const auto index = [&](const SongRef& ref) { return int(std::ranges::find(versions, ref) - versions.begin()); };
    int at = used.size() == 1 ? index(used[0]) : count;
    if (at < count && count == 1 && has == used && ListOf(here).empty()) return Wish::kNothing;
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
    // Holding on only counts where left and right go through the list of songs, or the letters.
    if (held & (P::kUp | P::kDown)) buttons &= ~kSides;
    else if (page_ != Page::kSongs && page_ != Page::kNaming) buttons &= ~(held & kSides);
    if (!buttons) return Wish::kNothing;
    not_saved_ = false;
    const auto on_page = [&] {
        switch (page_) {
        case Page::kPlaces: return PressPlaces(buttons);
        case Page::kSongs: return PressSongs(buttons);
        case Page::kSets: return PressSets(buttons);
        case Page::kCopy: return PressCopy(buttons);
        case Page::kLists: return do_at_ < 0 ? PressLists(buttons) : PressDoings(buttons);
        case Page::kNaming: return PressNaming(buttons);
        case Page::kSetups: return setup_do_at_ < 0 ? PressSetups(buttons) : PressSetupDoings(buttons);
        }
        return Wish::kNothing;
    };
    const std::vector<Playlist> lists = options_.playlists;  // before the press
    const Wish wish = on_page();
    if (wish != Wish::kSave && wish != Wish::kUse) return wish;
    // Whatever was changed is the setup's that's in use; and a playlist that went is gone from the other setups too.
    KeepNow(setups_, choice_, options_, lists != options_.playlists);
    // What plays says whose it is, so that a setups' file from before can't give it to another one. Not for who has only the one that everybody
    // has and never had another, nor where the setups can't be written.
    const bool only = setups_.setups.size() == 1 && setups_.current == kFirstSetup && options_.setup.empty();
    if (!only && !setups_fixed_) options_.setup = setups_.current;
    return wish;
}

// The songs for the place that the cursor is on, or the sets for everything
MusicMenu::Wish MusicMenu::Open()
{
    const auto used = InUse(Here());
    if (Here().Everything()) {
        set_ = std::max(SetInUse(), 1);
        while (set_ < kSongSets && !HasSet(set_)) ++set_;
        if (HasSet(set_)) page_ = Page::kSets;
        return Quiet(Wish::kNothing);
    }
    picking_.clear();
    tab_ = kAll;
    if (const std::string list = ListOf(Here()); !list.empty()) tab_ = kPlaylists, ToRow(list);
    ShowSongs(used.empty() ? std::nullopt : std::optional(used[0]));
    page_ = Page::kSongs;
    return Quiet(Wish::kNothing);
}

MusicMenu::Wish MusicMenu::PressPlaces(uint32_t buttons)
{
    using P = colours::Presses;
    const bool asked = std::exchange(asking_, 0) & buttons, replace = std::exchange(replacing_, 0) != 0;
    const Entry& here = Here();
    const bool everything = here.Everything();
    const int count = int(groups_[size_t(group_)].entries.size());
    const auto rows = RowsOf(here);
    const bool themes = in_rows_ && at_row_ == kThemesRow;
    const auto switch_themes = [&] {
        PutThemes(here, ThemesHere(here) != Themes::kOn);
        return Wish::kSave;
    };
    if (buttons & P::kB) {
        if (!std::exchange(in_rows_, false)) return Wish::kClose;
        return Wish::kNothing;
    }
    if (buttons & P::kBack) {
        options_.advanced = !options_.advanced;
        in_rows_ = false;
        // The fighters are only in the advanced view.
        if (Hidden(group_)) group_ = at_ = 0, playing_.reset();
        return Wish::kSave;
    }
    if (buttons & P::kStart) {
        // The setups, with the playlists as one of their rows: the cursor is there the first time, so START and A lead where START used to.
        page_ = Page::kSetups;
        setup_do_at_ = -1;
        setup_at_ = std::clamp(setup_at_, 0, int(setups_.setups.size()) - (setups_fixed_ ? 1 : 0));
        return Quiet(Wish::kNothing);
    }
    if (buttons & P::kA) {
        if (themes) return switch_themes();
        if (!Advanced() || everything || here.Theme() || (in_rows_ && at_row_ == kMusicRow)) return Open();
        if (in_rows_) return ToOrder(1);
        in_rows_ = true;
        at_row_ = kMusicRow;
        return Wish::kNothing;
    }
    if (buttons & P::kX) {
        if (playing_ || everything) return Quiet(Wish::kNothing);
        const auto used = InUse(here);
        const auto next = Upcoming(here);
        if (next && (Advanced() || OrderHere(here) == Order::kRandom)) return Listen(*next);
        return used.empty() ? Wish::kNothing : Listen(used[0]);
    }
    if (buttons & P::kY) {
        if (!Changed(here) && ThemesAsUsual(here)) return Wish::kNothing;
        if (!everything && (asked || Chosen(here).size() < 2 || !ListOf(here).empty())) {
            Reset(here);
            if (!here.Theme()) options_.no_themes.erase(here.Key()), options_.with_themes.erase(here.Key());
        } else if (asked) {
            // The fighters' themes stay: they're no place's.
            choice_ = {};
            options_.orders.clear();
            options_.plays.clear();
            options_.no_themes.clear();
            options_.with_themes.clear();
        } else {
            asking_ = P::kY;
            return Wish::kNothing;
        }
        playing_.reset();
        return Wish::kSave;
    }
    if (buttons & P::kLT) return (!Advanced() || here.Theme()) && CanOrder(here) ? ToOrder(1) : Wish::kNothing;
    if (buttons & P::kRT) {
        if (!Advanced() || everything || (InUse(here).empty() && OrderHere(here) != Order::kRandom)) return Wish::kNothing;
        page_ = Page::kCopy;
        copy_list_.clear();
        copy_group_ = group_;
        copy_at_ = 0;
        ticked_.clear();
        return Quiet(Wish::kNothing);
    }
    if (buttons & (P::kLB | P::kRB)) {
        ToGroup(buttons & P::kRB ? 1 : -1);
        in_rows_ = false;
    } else if (buttons & (P::kUp | P::kDown)) {
        if (in_rows_) {
            const int all = int(rows.size()), row = int(std::ranges::find(rows, at_row_) - rows.begin());
            at_row_ = rows[size_t((row + (buttons & P::kDown ? 1 : all - 1)) % all)];
            return Wish::kNothing;
        }
        at_ = (at_ + (buttons & P::kDown ? 1 : count - 1)) % count;
    } else if (buttons & (P::kLeft | P::kRight)) {
        const int step = buttons & P::kRight ? 1 : -1;
        if (!Advanced()) return ToVersion(step, replace);
        if (themes) return switch_themes();
        if (in_rows_ && at_row_ == kOrderRow) return ToOrder(step);
        if (in_rows_ != (step > 0) && !here.Theme()) in_rows_ = step > 0, at_row_ = kMusicRow;
        return Wish::kNothing;
    } else {
        return Wish::kNothing;
    }
    return Quiet(Wish::kNothing);
}

MusicMenu::Wish MusicMenu::PressSongs(uint32_t buttons)
{
    using P = colours::Presses;
    const int count = int(rows_.size());
    const bool asked = std::exchange(asking_, 0) & buttons;
    const Entry& here = Here();
    if (buttons & P::kB) {
        page_ = picking_.empty() ? Page::kPlaces : Page::kLists;
        if (!picking_.empty()) song_at_ = int(SongsIn(picking_).size());  // on to more songs, where it was
        picking_.clear();
        Tidy();
        return Quiet(Wish::kNothing);
    }
    const auto at = count ? std::optional(rows_[size_t(row_)].ref) : std::nullopt;
    if (buttons & (P::kLB | P::kRB)) {
        do tab_ = Tab((tab_ + (buttons & P::kRB ? 1 : kTabs - 1)) % kTabs);
        while (tab_ == kPlaylists && !picking_.empty());
        if (tab_ == kPlaylists) ToRow(ListOf(here));
        ShowSongs(at);
        return Wish::kNothing;
    }
    if (tab_ == kPlaylists) return PressPicker(buttons, asked);
    if (buttons & P::kBack) {
        options_.sort = Sort((int(SortNow()) + 1) % (lengths_ ? 3 : 2));
        ShowSongs(at);
        return Wish::kSave;
    }
    if (!at) return Wish::kNothing;
    const SongRef ref = *at;
    if (Playlist* const list = Find(picking_); list && buttons & (P::kA | P::kY)) {
        if (!std::erase(list->songs, ref)) list->songs.push_back(ref);
        return Wish::kSave;
    }
    const std::string plays = ListOf(here);
    if (buttons & P::kA) {
        if (Chosen(here).size() > 1 && plays.empty() && !asked) {
            asking_ = P::kA;
            return Wish::kNothing;
        }
        Put(here, {ref});
        PutOrder(here, Order::kShuffle);
        playing_ = ref;
        return Wish::kUse;
    }
    if (buttons & P::kY) {
        // The playlist stays as it is, and the place gets songs of its own.
        if (!plays.empty() && !asked) {
            asking_ = P::kY;
            return Wish::kNothing;
        }
        SongList list = plays.empty() ? InUse(here) : PlayableIn(plays);
        const bool ticked = std::ranges::find(list, ref) != list.end();
        if (!ticked) list.push_back(ref);
        else if (OrderHere(here) != Order::kRandom) std::erase(list, ref);  // any song plays: none is ticked, and it's put in again
        // Songs of a pack that isn't there now stay in it for when it is.
        for (const SongRef& saved : Chosen(here))
            if (SongsOf(packs_, saved).empty() && std::ranges::find(list, saved) == list.end()) list.push_back(saved);
        // Who picks songs wants to hear those, and not any.
        const Order order = OrderHere(here);
        Put(here, std::move(list));
        PutOrder(here, order == Order::kRandom ? Order::kShuffle : order);
        return Wish::kSave;
    }
    if (buttons & P::kX) return Listen(ref);
    if (buttons & (P::kLT | P::kRT)) {
        SongList& marked = buttons & P::kLT ? options_.favourites : options_.never;
        SongList& other = buttons & P::kLT ? options_.never : options_.favourites;
        std::erase(other, ref);
        if (!std::erase(marked, ref)) marked.push_back(ref);
        const int row = row_;
        ShowSongs(ref);
        if (tab_ == kFavourites) row_ = std::clamp(row, 0, std::max(0, int(rows_.size()) - 1));
        return Wish::kSave;
    }
    if (buttons & (P::kUp | P::kDown)) row_ = (row_ + (buttons & P::kDown ? 1 : count - 1)) % count;
    else if (buttons & (P::kLeft | P::kRight)) Jump(buttons & P::kRight ? 1 : -1);
    return Wish::kNothing;
}

MusicMenu::Wish MusicMenu::PressCopy(uint32_t buttons)
{
    using P = colours::Presses;
    const uint32_t was = std::exchange(asking_, 0);
    const bool asked = was & buttons;
    if (buttons & P::kB) {
        if (!was) page_ = copy_list_.empty() ? Page::kPlaces : Page::kLists;
        return Wish::kNothing;
    }
    if (buttons & P::kRT) {
        if (ticked_.empty()) return Wish::kNothing;
        if (!asked) {
            asking_ = P::kRT;
            return Wish::kNothing;
        }
        const std::string plays = copy_list_.empty() ? ListHeard(Here()) : copy_list_;
        const SongList list = Chosen(Here()).empty() ? InUse(Here()) : Chosen(Here());
        const Order order = OrderHere(Here());
        for (const Group& group : groups_)
            for (const Entry& entry : group.entries) {
                if (!Ticked(entry)) continue;
                if (!plays.empty()) PutPlaylist(entry, plays);
                else if (!OnlyOrder()) Put(entry, list);
                if (copy_list_.empty()) PutOrder(entry, order);
            }
        page_ = copy_list_.empty() ? Page::kPlaces : Page::kLists;
        return Wish::kSave;
    }
    if (buttons & (P::kLB | P::kRB)) {
        const int count = int(groups_.size());
        do copy_group_ = (copy_group_ + (buttons & P::kRB ? 1 : count - 1)) % count;
        while (Hidden(copy_group_));
        copy_at_ = 0;
        return Wish::kNothing;
    }
    const auto targets = Targets();
    const int count = int(targets.size());
    if (!count) return Wish::kNothing;
    if (buttons & P::kA) {
        const std::string key = targets[size_t(copy_at_)]->Key();
        if (!ticked_.erase(key)) ticked_.insert(key);
    } else if (buttons & P::kX) {
        const bool all = std::ranges::all_of(targets, [&](const Entry* entry) { return Ticked(*entry); });
        for (const Entry* entry : targets)
            if (all) ticked_.erase(entry->Key());
            else ticked_.insert(entry->Key());
    } else if (buttons & (P::kUp | P::kDown)) {
        copy_at_ = (copy_at_ + (buttons & P::kDown ? 1 : count - 1)) % count;
    }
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
    const bool asked = std::exchange(asking_, 0) & buttons;
    if (buttons & P::kB) {
        page_ = Page::kPlaces;
        return Quiet(Wish::kNothing);
    }
    if (buttons & P::kA) {
        const bool lists = [&] {
            for (int place = 0; place < kMusicPlaces; ++place)
                if (HasMusic(packs_, set_, place) && (choice_.places[size_t(place)].size() > 1 || options_.plays.contains(std::to_string(place)))) return true;
            return false;
        }();
        if (lists && !asked) {
            asking_ = P::kA;
            return Wish::kNothing;
        }
        UseSet(packs_, set_, choice_, options_);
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
