// Saved setups of Content > Music: what's kept, the file, a friend's file among the player's own, the three files together, and their page
// of the menu with the files under it.
#include "menu/music_setups.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>

#include "colours/colour_editor.h"
#include "menu/game_sets.h"
#include "menu/music_match.h"

#include "check.h"

using namespace sf3tsoereborn::menu;
namespace fs = std::filesystem;

namespace {

MusicSetup Mine()
{
    MusicSetup setup;
    setup.name = "RYU NIGHT";
    setup.choice.places[0] = {{1, 0, 0}};
    setup.choice.places[14] = {{3, 13, 0}, {4, 0, 0}};
    setup.choice.old["ng-hot-spring"] = {{2, 4, 0}};
    setup.options.orders["14"] = Order::kRandom;
    setup.options.favourites = {{3, 4, 0}};
    setup.options.never = {{2, 0, 1}};
    setup.options.playlists = {{"1", "RYU MIX", {{3, 4, 0}, {5, 4, 0}}}, {"3", "BOSSES TWO", {{3, 15, 0}}}};
    setup.options.plays = {{"4", "1"}, {"5", "bosses"}, {"ng-pier", "3"}};
    return setup;
}

std::string TextOf(const fs::path& from)
{
    std::ifstream in(from, std::ios::binary);
    return std::string{std::istreambuf_iterator<char>(in), {}};
}
void Put(const fs::path& to, std::string_view text) { std::ofstream(to, std::ios::binary) << text; }

// Of this run alone: two at once would read each other's files
fs::path OwnFolder()
{
    static const fs::path folder = fs::temp_directory_path() / ("sf3-music-setups-" + std::to_string(std::random_device{}()));
    fs::create_directories(folder);
    return folder;
}

// All files of a folder, to put them back as they were
using Files = std::map<std::string, std::string>;
Files FilesIn(const fs::path& folder)
{
    Files files;
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(folder, error))
        if (entry.is_regular_file()) files[entry.path().filename().string()] = TextOf(entry.path());
    return files;
}
void PutBack(const fs::path& folder, const Files& files)
{
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(folder, error))
        if (entry.is_regular_file()) fs::remove(entry.path(), error);
    for (const auto& [name, text] : files) Put(folder / name, text);
}

// As the game's list is: three songs a stage, then those of no stage
std::vector<Song> Game()
{
    std::vector<Song> songs;
    for (int stage = 0; stage < 16; ++stage)
        for (int part = 0; part < 3; ++part) songs.push_back({"G" + std::to_string(stage), 1, part ? -1 : stage, 60, 1, 8, uint32_t(songs.size())});
    for (const char* name : {"49_END", "50_END", "51_VS", "52_Open"}) songs.push_back({name, 0, -1, 72, 0, 0, uint32_t(songs.size())});
    songs.push_back({"select", 1, 16, 50, 1, 8, 52});
    songs.push_back({"54_Name", 0, -1, 56, 0, 0, 53});
    songs.push_back({"55_Win", 0, -1, 76, 0, 0, 54});
    songs.push_back({"menu", 2, 18, 45, 0, 0, 58});
    return songs;
}
std::vector<Song> Pack(const std::string& name, std::initializer_list<int> stages)
{
    std::vector<Song> songs;
    for (const int stage : stages)
        for (const char* part : {"_A", "_B", "_A"}) songs.push_back({name + std::to_string(stage) + part, 1, stage, 80, 1, 4, 116 + uint32_t(songs.size())});
    songs.push_back({name + "MENU", 2, 18, 40, 0, 0, 191});
    return songs;
}

// What the first `done` of a change's writes leave to be read
MusicNow After(const MusicNow& before, const MusicNow& after, const std::vector<MusicWrite>& writes, size_t done)
{
    MusicNow now = before;
    const auto first = writes.begin(), last = writes.begin() + long(done);
    if (std::find(first, last, MusicWrite::kChoice) != last) now.choice = after.choice;
    if (std::find(first, last, MusicWrite::kOptions) != last) now.options = after.options;
    if (std::find(first, last, MusicWrite::kSetups) != last) now.setups = after.setups;
    // A switch that was begun is finished when the files are read: all of it, or nothing
    if (done && writes[0] == MusicWrite::kSwitch) return after;
    KeepNow(now.setups, now.choice, now.options);
    return now;
}

}  // namespace

int main()
{
    const MusicSetup mine = Mine();

    // The text, there and back
    {
        MusicSetups all{{mine, {"EMPTY", {}, {}, {}}}, "EMPTY"};
        all.setups[0].options.advanced = true, all.setups[0].options.sort = Sort::kLength;
        const std::string text = ToText(all);
        CHECK(text.starts_with("music-setups 1\ncurrent EMPTY\nsetup RYU NIGHT\nchoice 0=1 14=3:13,4:0 ng-hot-spring=2:4\noptions music-options view=advanced "));
        CHECK(text.ends_with("setup EMPTY\nchoice \noptions music-options view=simple sort=name\nend\nsetups 2\n"));
        const SetupsText read = MusicSetupsFrom(text);
        CHECK(read.Whole() && read.setups == all);
        // Windows line ends, empty lines and spaces at the ends are nothing
        std::string windows = "\r\n";
        for (const char c : text) windows += c == '\n' ? std::string(" \r\n\r\n") : std::string(1, c);
        CHECK(MusicSetupsFrom(windows).setups == all);
        // None at all
        CHECK(ToText(MusicSetups{}) == "music-setups 1\nsetups 0\n" && MusicSetupsFrom("music-setups 1\nsetups 0\n").Whole() && !MusicSetupsFrom("music-setups 1\n").Whole() && MusicSetupsFrom("music-setups 1").setups == MusicSetups{});
        // "current" is only one that's there
        CHECK(MusicSetupsFrom("music-setups 1\ncurrent GONE\nsetup A\nend\n").setups.current.empty());
        CHECK(ToText(MusicSetups{{mine}, "GONE"}).find("current") == std::string::npos);
    }

    // For a friend: all of it but the view and the sorting
    {
        MusicSetup shown = mine;
        shown.options.advanced = true, shown.options.sort = Sort::kPlace;
        const SetupsText read = MusicSetupsFrom(SharedText(shown));
        CHECK(read.Whole() && read.setups.setups.size() == 1 && read.setups.setups[0] == mine && read.setups.current.empty());
        MusicOptions now;
        now.advanced = true, now.sort = Sort::kLength;
        // Switched to, a setup brings what plays where, and the playlists, favourites, "never play", view and sorting of now stay
        now.playlists = {{"1", "RENAMED", {{3, 4, 0}, {5, 4, 0}}}, {"7", "OTHER", {}}};
        now.favourites = {{5, 0, 0}};
        const MusicOptions used = UsedOptions(mine, now);
        CHECK(used.advanced && used.sort == Sort::kLength && used.playlists == now.playlists && used.favourites == now.favourites && used.never.empty() && used.orders == mine.options.orders);
        // What pointed at a playlist that isn't there goes back to normal: never a dangling or a wrong one. A ready-made one is always there.
        CHECK(used.plays == std::map<std::string, std::string, std::less<>>({{"4", "1"}, {"5", "bosses"}}));
    }

    // What isn't one, and what's damaged
    {
        CHECK(!MusicSetupsFrom("").ours && !MusicSetupsFrom("\n\n").ours && !MusicSetupsFrom("0=1 14=3:13").ours && !MusicSetupsFrom("music-options view=simple").ours);
        CHECK(!MusicSetupsFrom("music-setupsX 1\nsetup A\nend\n").ours);
        CHECK(!MusicSetupsFrom(std::string("music-setups 1\nsetup A\nend\n") + '\0').ours);  // zeros: the power went
        // Cut off in the middle: the whole ones stay, the last isn't taken by halves
        const std::string text = ToText(MusicSetups{{mine, {"SECOND", mine.choice, {}, {}}}, ""});
        const size_t last = text.rfind("setups ");  // the line after the last one's "end"
        for (const size_t cut : {last - 2, last - 4, text.find("setup SECOND") + 20, text.find("setup SECOND") + 5}) {
            const SetupsText read = MusicSetupsFrom(text.substr(0, cut));
            CHECK(read.ours && !read.Whole() && read.left_out == 1 && read.setups.setups.size() == 1 && read.setups.setups[0] == mine);
        }
        CHECK(MusicSetupsFrom(text.substr(0, text.size() - 1)).Whole());  // only its last line end is missing
        // Cut after a whole "end": all that's there is good, and it still isn't the whole file
        for (const size_t cut : {last, last + 3, text.find("setup SECOND")}) CHECK(!MusicSetupsFrom(text.substr(0, cut)).Whole() && !MusicSetupsFrom(text.substr(0, cut)).left_out);
        // One without an end before the next begins
        const SetupsText two = MusicSetupsFrom("music-setups 1\nsetup A\nchoice 0=1\nsetup B\nchoice 0=2\nend\n");
        CHECK(two.left_out == 1 && two.setups.setups.size() == 1 && two.setups.setups[0].name == "B" && two.setups.setups[0].choice.places[0] == SongList{{2, 0, 0}});
        // Something that isn't text inside one: that one goes, the next is read
        const SetupsText bad = MusicSetupsFrom("music-setups 1\nsetup A\nchoice 0=1\x01\x02\nend\nsetup B\nend\n");
        CHECK(bad.left_out == 1 && bad.setups.setups.size() == 1 && bad.setups.setups[0].name == "B");
        CHECK(MusicSetupsFrom("music-setups 1\nsetup A\xff\nend\nsetup B\nend\n").setups.setups.size() == 1);
        // Songs, places and words that can't be: left out as in the two files, the rest counts
        const SetupsText odd = MusicSetupsFrom("music-setups 1\nsetup A\nchoice 0=1,9,1:99 77=1 X=1 3=2:4\noptions music-options order.3=backwards order.4=random use.3=12 use.4=bosses\nend\nsetups 1\n");
        CHECK(odd.Whole() && odd.setups.setups[0].choice.places[0] == SongList{{1, 0, 0}} && odd.setups.setups[0].choice.places[3] == SongList{{2, 4, 0}});
        CHECK(odd.setups.setups[0].options.orders.size() == 1 && odd.setups.setups[0].options.plays.size() == 1 && odd.setups.setups[0].choice.old.empty());
        // Options that aren't options, lines twice: the first counts
        const SetupsText twice = MusicSetupsFrom("music-setups 1\nsetup A\noptions nonsense\nchoice 0=1\nchoice 0=2\noptions music-options view=advanced\noptions music-options view=simple\nend\nsetups 1\n");
        CHECK(twice.Whole() && twice.setups.setups[0].choice.places[0] == SongList{{1, 0, 0}} && twice.setups.setups[0].options.advanced && twice.setups.setups[0].more.empty());
        // Lines before the first one and after an end are nothing
        CHECK(MusicSetupsFrom("music-setups 1\nchoice 0=1\nend\nsetup A\nend\nchoice 0=1\nwhatever\n").setups == MusicSetups{{{"A", {}, {}, {}}}, ""});
    }

    // Names: made fit, never empty, never twice
    {
        const SetupsText read = MusicSetupsFrom("music-setups 1\nsetup my_setup <b>\nend\nsetup\nend\nsetup ***\nend\nsetup MYSETUP B\nend\nsetup ABCDEFGHIJKLMNOPQRSTUVWXYZ\nend\nsetup ABCDEFGHIJKLMNOPQRSTUVWXYZ\nend\n");
        std::vector<std::string> names;
        for (const MusicSetup& setup : read.setups.setups) names.push_back(setup.name);
        CHECK(names == std::vector<std::string>{"MYSETUP B", "SETUP", "SETUP 2", "MYSETUP B 2", "ABCDEFGHIJKLMNOPQRST", "ABCDEFGHIJKLMNOPQR 2"});
        for (const std::string& name : names) CHECK(name.size() <= kNameLength && NameFrom(name) == name);
    }

    // Too many, too long
    {
        std::string text = "music-setups 1\n";
        for (int i = 0; i < 25; ++i) text += "setup N" + std::to_string(i) + "\nchoice 0=1\nend\n";
        const SetupsText many = MusicSetupsFrom(text);
        CHECK(many.ours && many.setups.setups.size() == kMostSetups && many.left_out == 5 && many.setups.setups.back().name == "N19");
        // A playlist with thousands of songs, and thousands of playlists: as many as the menu can have
        std::string big = "music-setups 1\nsetup BIG\nchoice 0=";
        for (int i = 0; i < 5000; ++i) big += "6:" + std::to_string(i % 200) + ":" + std::to_string(i % 4) + ",";
        big += "\noptions music-options";
        for (int i = 1; i < 2000; ++i) big += " list." + std::to_string(i) + "=L" + std::to_string(i) + "/3:4";
        big += "\nend\nsetups 1\n";
        const SetupsText read = MusicSetupsFrom(big);
        CHECK(read.Whole() && read.setups.setups[0].choice.places[0].size() == 200 && read.setups.setups[0].options.playlists.size() == kMostPlaylists);
    }

    // Lines of a newer version stay, as they are, but not without end
    {
        std::string text = "music-setups 2\nfuture thing\nsetup A\nchoice 0=1\nthemes ryu=3:4 ken=1:0\nUPPER no\n" + std::string(kMoreLength + 1, 'x') + " long\n";
        for (int i = 0; i < 12; ++i) text += "word-" + std::to_string(i) + " x\n";
        text += "end\nsetups 1\n";
        const SetupsText read = MusicSetupsFrom(text);
        CHECK(read.Whole() && read.newer && read.setups.setups[0].more.size() == kMostMore && read.setups.setups[0].more[0] == "themes ryu=3:4 ken=1:0" && read.setups.setups[0].more[1] == "word-0 x");
        CHECK(MusicSetupsFrom(ToText(read.setups)).setups == read.setups);
        // Keeping again under that name leaves them
        MusicSetups all = read.setups;
        CHECK(KeepSetup(all, "a", mine.choice, mine.options) && all.setups.size() == 1 && all.setups[0].more.size() == kMostMore && all.setups[0].choice == mine.choice && all.current == "A");
    }

    // Keep, rename, remove
    {
        MusicSetups all;
        CHECK(!KeepSetup(all, "***", {}, {}) && all.setups.empty());
        CHECK(KeepSetup(all, "one", mine.choice, mine.options) && KeepSetup(all, "TWO", {}, {}) && all.setups.size() == 2 && all.current == "TWO");
        CHECK(FindSetup(all, "ONE") && FindSetup(all, "ONE")->options == mine.options && !FindSetup(all, "one") && !FindSetup(all, "THREE"));
        CHECK(FreeSetupName(all, "three") == "THREE" && FreeSetupName(all, "One") == "ONE 2" && FreeSetupName(all, "") == "SETUP");
        CHECK(!RenameSetup(all, "ONE", "two") && !RenameSetup(all, "ONE", "?") && !RenameSetup(all, "NONE", "X") && RenameSetup(all, "TWO", "2nd") && all.current == "2ND");
        CHECK(RenameSetup(all, "2ND", "2ND") && RemoveSetup(all, all.setups[1].name) && !RemoveSetup(all, "2ND") && all.current.empty() && all.setups.size() == 1);
        for (int i = 0; i < 30; ++i) KeepSetup(all, "N" + std::to_string(i), {}, {});
        CHECK(all.setups.size() == kMostSetups && !KeepSetup(all, "MORE", {}, {}) && KeepSetup(all, "ONE", {}, {}) && all.setups[0].choice == MusicChoice{});
    }

    // A friend's playlists next to the player's: every id anew, nothing of the player's touched
    {
        const std::vector<Playlist> own = {{"1", "MY LIST", {{4, 0, 0}}}, {"2", "RYU MIX", {{1, 0, 0}}}, {"4", "BOSSES TWO", {{3, 15, 0}}}};
        const MusicSetup fit = WithPlaylists(mine, own);
        CHECK(fit.options.playlists.size() == 4 && std::vector<Playlist>(fit.options.playlists.begin(), fit.options.playlists.begin() + 3) == own);
        // Their "RYU MIX" has other songs: a new id and a number. Their "BOSSES TWO" is the same as the player's: that one
        CHECK(fit.options.playlists[3] == Playlist{"3", "RYU MIX 2", {{3, 4, 0}, {5, 4, 0}}});
        CHECK(fit.options.plays == decltype(fit.options.plays){{"4", "3"}, {"5", "bosses"}, {"ng-pier", "4"}});
        CHECK(fit.choice == mine.choice && fit.options.favourites == mine.options.favourites && fit.options.orders == mine.options.orders && fit.name == mine.name);
        // With none of the player's, ids from 1 and no id twice
        const MusicSetup alone = WithPlaylists(mine, {});
        CHECK(alone.options.playlists == std::vector<Playlist>{{"1", "RYU MIX", {{3, 4, 0}, {5, 4, 0}}}, {"2", "BOSSES TWO", {{3, 15, 0}}}} && alone.options.plays.at("ng-pier") == "2");
        // A name of a ready-made one is taken too
        MusicSetup ready = mine;
        ready.options.playlists[0].name = "BOSSES";
        CHECK(WithPlaylists(ready, {}).options.playlists[0].name == "BOSSES 2");
        // What reads back is what was fitted
        CHECK(MusicSetupsFrom(SharedText(fit)).setups.setups[0] == fit);

        // No room: all of the player's stay, and the places get the songs
        std::vector<Playlist> full;
        for (size_t i = 1; i <= kMostPlaylists; ++i) full.push_back({std::to_string(i * 2), "L" + std::to_string(i), {{1, 0, 0}}});
        const MusicSetup none = WithPlaylists(mine, full);
        CHECK(none.options.playlists == full && none.options.plays == decltype(none.options.plays){{"5", "bosses"}});
        CHECK(none.choice.places[4] == SongList{{3, 4, 0}, {5, 4, 0}} && none.choice.old.at("ng-pier") == SongList{{3, 15, 0}} && none.choice.places[0] == mine.choice.places[0]);
        // Room for one: the first gets it
        full.pop_back();
        const MusicSetup one = WithPlaylists(mine, full);
        CHECK(one.options.playlists.size() == kMostPlaylists && one.options.playlists.back() == Playlist{"1", "RYU MIX", {{3, 4, 0}, {5, 4, 0}}} && one.options.plays.at("4") == "1" &&
              !one.options.plays.contains("ng-pier"));
        // Something that points at nothing goes; a place that has songs keeps them
        MusicSetup loose = mine;
        loose.options.plays["7"] = "99";
        loose.options.plays["0"] = "1";
        full.push_back({"77", "LAST", {}});
        const MusicSetup kept = WithPlaylists(loose, full);
        CHECK(!kept.options.plays.contains("7") && !kept.options.plays.contains("0") && kept.choice.places[0] == mine.choice.places[0]);
    }

    // A fighter's theme that is one of their playlists follows it to its new id; with no room it gets the songs; one that points at nothing goes
    {
        MusicSetup themed = mine;
        themed.options.themes["ryu"].list = "1";
        themed.options.themes["ken"].list = "bosses";
        themed.options.themes["q"].list = "99";
        themed.options.themes["alex"].songs = {{1, 0, 0}};
        const std::vector<Playlist> own = {{"1", "MY LIST", {{4, 0, 0}}}, {"2", "RYU MIX", {{1, 0, 0}}}};
        const MusicSetup fit = WithPlaylists(themed, own);
        CHECK(fit.options.themes.size() == 3 && fit.options.themes.at("ryu").list == "3" && fit.options.themes.at("ryu").songs.empty() && fit.options.themes.at("ken").list == "bosses");
        CHECK(fit.options.themes.at("alex") == themed.options.themes.at("alex") && MusicSetupsFrom(SharedText(fit)).setups.setups[0] == fit);
        std::vector<Playlist> full;
        for (size_t i = 1; i <= kMostPlaylists; ++i) full.push_back({std::to_string(i * 2), "L" + std::to_string(i), {{1, 0, 0}}});
        const MusicSetup none = WithPlaylists(themed, full);
        CHECK(none.options.themes.at("ryu").list.empty() && none.options.themes.at("ryu").songs == SongList{{3, 4, 0}, {5, 4, 0}} && !none.options.themes.contains("q"));
    }

    // A friend's setup among the player's
    {
        MusicSetups all;
        KeepSetup(all, "RYU NIGHT", {}, {});
        const MusicSetups before = all;
        const std::vector<Playlist> own = {{"1", "MY LIST", {{4, 0, 0}}}};
        const auto name = TakeInSetup(all, own, mine);
        CHECK(name == "RYU NIGHT 2" && all.setups.size() == 2 && all.setups[0] == before.setups[0] && all.current == before.current);
        CHECK(all.setups[1].options.playlists.size() == 3 && all.setups[1].options.playlists[0] == own[0] && all.setups[1].options.plays.at("4") == "2");
        MusicSetup odd = mine;
        odd.name = "<script>";
        CHECK(TakeInSetup(all, own, odd) == "SCRIPT");
        while (all.setups.size() < kMostSetups) KeepSetup(all, "N" + std::to_string(all.setups.size()), {}, {});
        const MusicSetups full = all;
        CHECK(!TakeInSetup(all, own, mine) && all == full);
    }

    // The player's file: whole or not at all, with the one from before
    {
        const fs::path folder = OwnFolder() / "file", file = folder / "data" / "music-setups.txt", backup = folder / "data" / "music-setups.txt.bak";
        fs::remove_all(folder);
        CHECK(ReadMusicSetups(file).from == SavedSetups::kNone);
        const MusicSetups one{{mine}, "RYU NIGHT"}, two{{mine, {"SECOND", {}, {}, {}}}, "SECOND"};
        CHECK(SaveMusicSetups(file, one) && TextOf(file) == ToText(one) && !fs::exists(backup) && !fs::exists(folder / "data" / "music-setups.txt.new"));
        CHECK(SaveMusicSetups(file, two) && TextOf(backup) == ToText(one) && ReadMusicSetups(file).from == SavedSetups::kFile && ReadMusicSetups(file).setups == two);
        // Zeros, nothing, something else: the one from before, and it doesn't lose its place to the broken one
        for (const std::string& broken : {std::string(40, '\0'), std::string(), std::string("0=1 2=3")}) {
            Put(file, broken);
            const SavedSetups read = ReadMusicSetups(file);
            CHECK(read.from == SavedSetups::kBackup && read.setups == one && read.left_out == 0);
            CHECK(SaveMusicSetups(file, two) && TextOf(backup) == ToText(one));
        }
        // Cut off: the whole backup rather than what's left
        Put(file, ToText(two).substr(0, ToText(two).rfind("setups ") - 3));
        CHECK(ReadMusicSetups(file).from == SavedSetups::kBackup && ReadMusicSetups(file).setups == one);
        // Cut after a whole "end" as well, and a save then leaves the good backup where it is
        Put(file, ToText(two).substr(0, ToText(two).find("setup SECOND")));
        CHECK(ReadMusicSetups(file).from == SavedSetups::kBackup && ReadMusicSetups(file).setups == one && SaveMusicSetups(file, two) && TextOf(backup) == ToText(one));
        Put(file, ToText(two).substr(0, ToText(two).rfind("setups ") - 3));
        // Without a whole backup, what's left, and it says so
        Put(backup, "nothing");
        const SavedSetups left = ReadMusicSetups(file);
        CHECK(left.from == SavedSetups::kFile && left.left_out == 1 && left.setups.setups.size() == 1 && left.setups.setups[0] == mine);
        Put(file, "nothing");
        CHECK(ReadMusicSetups(file).from == SavedSetups::kBroken);
        // Taken away: afresh, whatever the backup has
        Put(backup, ToText(one));
        fs::remove(file);
        CHECK(ReadMusicSetups(file).from == SavedSetups::kNone);
        // Where nothing can be written, nothing is said to be saved
        Put(folder / "plain", "x");
        CHECK(!SaveMusicSetups(folder / "plain" / "music-setups.txt", one));
        // More than can be read again is never written
        MusicSetups huge;
        for (size_t i = 0; i < kMostSetups; ++i) {
            MusicSetup setup{"H" + std::to_string(i), {}, {}, {}};
            for (int line = 0; line < 8; ++line) setup.more.push_back("word " + std::string(30000, 'x'));
            huge.setups.push_back(setup);
        }
        Put(file, ToText(one));
        CHECK(ToText(huge).size() > kSetupsBytes && !SaveMusicSetups(file, huge) && TextOf(file) == ToText(one));
        fs::remove_all(folder);
    }

    // A friend's file
    {
        const fs::path folder = OwnFolder() / "shared", file = folder / "ryu night.txt";
        fs::remove_all(folder);
        CHECK(ReadShared(file).from == SavedSetups::kNone && ReadShared(folder).from == SavedSetups::kNone);
        CHECK(SaveShared(file, mine) && TextOf(file) == SharedText(mine) && !fs::exists(folder / "ryu night.txt.bak") && !fs::exists(folder / "ryu night.txt.new"));
        const SavedSetups read = ReadShared(file);
        CHECK(read.from == SavedSetups::kFile && read.left_out == 0 && read.setups.setups.size() == 1 && read.setups.setups[0] == mine);
        CHECK(ReadShared(folder).from == SavedSetups::kNone);  // a folder isn't a file
        // Written again, the one from before is gone and there's still no backup
        MusicSetup other = mine;
        other.name = "OTHER";
        CHECK(SaveShared(file, other) && ReadShared(file).setups.setups[0].name == "OTHER" && !fs::exists(folder / "ryu night.txt.bak"));
        // Anything else
        Put(file, "MZ\x90 some program");
        CHECK(ReadShared(file).from == SavedSetups::kBroken);
        Put(file, "");
        CHECK(ReadShared(file).from == SavedSetups::kBroken);
        Put(file, SharedText(mine).substr(0, 60));
        CHECK(ReadShared(file).from == SavedSetups::kFile && ReadShared(file).left_out == 1 && ReadShared(file).setups.setups.empty());
        // Huge: not read, however well it begins
        Put(file, SharedText(mine) + std::string(kSharedBytes, '\n'));
        CHECK(ReadShared(file).from == SavedSetups::kTooBig && ReadShared(file).setups.setups.empty());
        Put(file, SharedText(mine) + std::string(kSharedBytes - SharedText(mine).size(), '\n'));
        CHECK(ReadShared(file).from == SavedSetups::kFile && ReadShared(file).setups.setups.size() == 1);
        // Which one the friend used last doesn't come along, and several in one file are all there
        Put(file, ToText(MusicSetups{{mine, other}, "OTHER"}));
        CHECK(ReadShared(file).setups.setups.size() == 2 && ReadShared(file).setups.current.empty());
        // One that's more than a friend's file may be isn't written
        MusicSetup huge = mine;
        for (int line = 0; line < 8; ++line) huge.more.push_back("word " + std::string(40000, 'x'));
        CHECK(!SaveShared(folder / "huge.txt", huge) && !fs::exists(folder / "huge.txt") && !fs::exists(folder / "huge.txt.new"));
        fs::remove_all(folder);
    }

    // A setup's part of the options, and the one in use
    {
        const MusicOptions all = *MusicOptionsFrom("music-options view=advanced sort=length order.4=in-order order.9=in-order order.8=random favourites=3:4 never=2:0:1 "
                                                   "list.1=RYU_MIX/3:4,5:4 list.2=UNUSED/3:1 list.3=THIRD/3:2 use.4=1 use.5=bosses use.9=77 use.8=78 theme.ken=list:3 theme.ryu=3:4,5:4 "
                                                   "theme-order.ryu=in-order theme.q=list:1 theme-off.14=1 theme-on.13=1 both=theirs");
        const MusicOptions part = SetupPart(all, all.playlists);
        CHECK(ToText(part) == "music-options view=simple sort=name order.4=in-order order.8=random order.9=in-order list.1=RYU_MIX/3:4,5:4 list.3=THIRD/3:2 use.4=1 use.5=bosses theme.ken=list:3 theme.q=list:1 "
                              "theme.ryu=3:4,5:4 theme-order.ryu=in-order theme-off.14=1 theme-on.13=1 both=theirs" || (std::printf("%s\n", ToText(part).c_str()), false));
        CHECK(MusicOptionsFrom(ToText(part)) == part && SetupPart(part, all.playlists) == part);
        // (use.9 and use.8 pointed at nothing, and weren't read at all: their orders are as if the places never had a playlist)
        // A playlist gone: its places and themes are back to normal, an order without songs goes, RANDOM stays. A new name comes along.
        std::vector<Playlist> fewer{{"3", "NEW NAME", {{3, 2, 0}}}};
        const MusicOptions less = SetupPart(part, fewer);
        CHECK(ToText(less) == "music-options view=simple sort=name order.8=random order.9=in-order list.3=NEW_NAME/3:2 use.5=bosses theme.ken=list:3 theme.ryu=3:4,5:4 theme-order.ryu=in-order theme-off.14=1 "
                              "theme-on.13=1 both=theirs" || (std::printf("%s\n", ToText(less).c_str()), false));
        // Nobody in use: what plays gets a setup of its own, and no other one's music is lost under it
        MusicSetups setups{{{"NIGHT", MusicChoiceFrom("7=1"), part, {"future line"}}}, ""};
        KeepNow(setups, MusicChoiceFrom("0=2"), all);
        CHECK(setups.current == kFirstSetup && setups.setups.size() == 2 && setups.setups[0].name == kFirstSetup && setups.setups[0].choice == MusicChoiceFrom("0=2") && setups.setups[0].options == part);
        CHECK(setups.setups[1].name == "NIGHT" && setups.setups[1].choice == MusicChoiceFrom("7=1") && setups.setups[1].options == part && setups.setups[1].more.size() == 1);
        MusicSetups taken{{{kFirstSetup, MusicChoiceFrom("7=1"), {}, {}}}, "GONE"};
        KeepNow(taken, {}, {});
        CHECK(taken.current == "GONE" && taken.setups.size() == 2 && taken.setups[1].choice == MusicChoiceFrom("7=1"));  // the name that what plays has
        taken.current.clear();
        KeepNow(taken, {}, {});
        CHECK(taken.current == "MY MUSIC 2" && taken.setups.size() == 3 && taken.setups[2].choice == MusicChoiceFrom("7=1"));
        // A change that was begun, in the file
        const SetupChange to_b{"B", MusicChoiceFrom("0=1"), *MusicOptionsFrom("music-options order.0=random"), *MusicOptionsFrom("music-options both=theirs setup=B/")}, to_c{"C", {}, {}, {}};
        const MusicSetups two{{{"A", {}, {}, {}}, {"B", {}, {}, {}}}, "A"};
        CHECK(ToText(two, &to_b).starts_with("music-setups 1\ncurrent A\nnext B\nwas-choice 0=1\nwas-options music-options view=simple sort=name order.0=random\n"
                                             "new-options music-options view=simple sort=name both=theirs setup=B/\nsetup A\n"));
        const SetupsText begun = MusicSetupsFrom(ToText(two, &to_b));
        CHECK(begun.Whole() && begun.setups == two && begun.begun && begun.begun->next == "B" && begun.begun->choice == to_b.choice && begun.begun->options == to_b.options && begun.begun->after == to_b.after);
        CHECK(ToText(two, &to_c) == ToText(two) && !MusicSetupsFrom("music-setups 1\nnext C\nsetup A\nend\nsetups 1\n").begun && !MusicSetupsFrom(ToText(two)).newer);
        // The last line: how many there are. Without it, with another number, or with something after it, the file isn't whole
        CHECK(ToText(two).ends_with("end\nsetups 2\n") && MusicSetupsFrom(ToText(two)).Whole() && MusicSetupsFrom(ToText(two) + "\n \r\n").Whole());
        const std::string cut = ToText(two).substr(0, ToText(two).find("setup B"));  // after a whole "end"
        CHECK(!MusicSetupsFrom(cut).Whole() && MusicSetupsFrom(cut).setups.setups.size() == 1 && !MusicSetupsFrom(cut + "setups 2\n").Whole() && MusicSetupsFrom(cut + "setups 1\n").Whole());
        CHECK(!MusicSetupsFrom(ToText(two) + "setup C\nend\n").Whole() && !MusicSetupsFrom(ToText(two) + "x\n").Whole() && !MusicSetupsFrom("music-setups 1\nsetups 1\nsetup A\nend\n").Whole());
        // The options say whose they are, in a word that older versions pass over
        MusicOptions mine_are = *MusicOptionsFrom("music-options view=simple setup=late_night!/");
        CHECK(mine_are.setup == "LATE NIGHT!" && ToText(mine_are) == "music-options view=simple sort=name setup=LATE_NIGHT!/" && MusicOptionsFrom("music-options setup=LATE_NIGHT!")->setup.empty() && MusicOptionsFrom(ToText(mine_are)) == mine_are);
        CHECK(ToText(MusicOptions{}).find("setup") == std::string::npos && SetupPart(mine_are, {}).setup.empty() && UsedOptions(MusicSetup{}, mine_are).setup == "LATE NIGHT!");
        // A playlist's number that came again: the setup noted the one that it meant, and the new one isn't that (another name and other songs)
        MusicOptions noted = *MusicOptionsFrom("music-options list.1=RYU_MIX/3:4,5:4 use.4=1 theme.ken=list:1 order.4=in-order");
        CHECK(SetupPart(noted, {{"1", "RYU MIX", {{3, 4, 0}}}}).plays.size() == 1 && SetupPart(noted, {{"1", "NEW NAME", {{3, 4, 0}, {5, 4, 0}}}}).themes.size() == 1);
        CHECK(SetupPart(noted, {{"1", "FRESH", {}}}).plays.empty() && SetupPart(noted, {{"1", "OTHER SONGS", {{2, 9, 0}}}}).themes.empty() && SetupPart(noted, {{"1", "OTHER SONGS", {{2, 9, 0}}}}).orders.empty());
        CHECK(SetupPart(noted, {{"1", "NEW NAME", {{3, 4, 0}, {5, 4, 0}}}}).playlists[0].name == "NEW NAME");
        CHECK(MusicSetupsFrom("music-setups 2\nsetup A\nend\n").newer && MusicSetupsFrom("music-setups 99999\n").newer && !MusicSetupsFrom("music-setups\nsetup A\nend\n").newer);
    }

    const auto game = Game();
    MusicPacksSongs packs{{1, Pack("ONE", {0, 4, 9})}, {2, Pack("TWO", {0, 2, 9})}};
    packs[kArranged] = ArrangedSongs(game);
    packs[kOtherSongs] = OtherSongs(game);
    const SongList library = Library(packs);
    std::array<uint8_t, kMusicPlaces> own{};
    own.fill(kArranged);
    const std::vector<OldPlace> old{{"ng-hot-spring", 1, "ONSEN RESORT", "Ken", SongRef{1, 0, 0}}, {"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7, {}}};
    using I = MusicMenu;
    using P = sf3tsoereborn::colours::Presses;
    using Wish = MusicMenu::Wish;
    // As the player's files were before there were setups: songs, a playlist in places and as a theme, orders, favourites, a stage without themes
    const std::string old_choice = "0=1 7=2:0,1:9 9=2 ng-hot-spring=2:9:1 training=1:0 win-screen=2:0";
    const std::string old_options = "music-options view=advanced sort=place order.7=in-order order.8=random favourites=4:4,1:0 never=2:2 list.1=RYU_MIX/4:4,1:0,2:9:1 "
                                    "list.2=LATE/1:9,2:0 use.3s-red-moon=2 use.4=1 use.5=bosses theme.ken=list:1 theme.ryu=1:0,2:0 theme-order.ryu=in-order theme-off.14=1";

    // The menu with the player's files under it, as the game has it: every press that says so is written, and read again. Before that, for each
    // number of writes that a crash could have left: every setup can be read, and all is as before the press or as after it; only two files
    // that one ordinary change writes can be one of each.
    struct Bench {
        fs::path folder;
        MusicFiles files;
        MusicNow disk;
        I menu;
        size_t saves = 0, crashes = 0, switches = 0, several = 0;
        Bench(const fs::path& in, const MusicPacksSongs& packs, const std::array<uint8_t, kMusicPlaces>& own, const std::vector<OldPlace>& old)
            : folder(in), files(MusicFilesIn(in)), disk(ReadMusic(files).now), menu(packs, disk.choice, own, old, disk.options)
        {
            menu.SetSetups(disk.setups);
        }
        Wish Press(uint32_t button, uint32_t held = 0)
        {
            const Wish wish = menu.Press(button, held);
            if (wish != Wish::kSave && wish != Wish::kUse) {
                CHECK(menu.Choice() == disk.choice && menu.Options() == disk.options && menu.Setups() == disk.setups);  // nothing unsaved
                return wish;
            }
            const MusicNow after{menu.Choice(), menu.Options(), menu.Setups()};
            const auto writes = WritesFor(disk, after);
            // A crash after each number of writes, each time from the files as they were
            if (writes.size() > 1 || saves % 16 == 0) {
                const Files were = FilesIn(folder);
                for (size_t done = 0; done < writes.size(); ++done) {
                    CHECK(!StoreMusic(files, disk, after, false, false, done).refused);
                    const ReadMusicNow read = ReadMusic(files);
                    CHECK(!read.fixed && !read.stale && read.now == After(disk, after, writes, done) || (std::printf("crash after %zu of %zu writes\n", done, writes.size()), false));
                    CHECK(read.finished == (done > 0 && writes[0] == MusicWrite::kSwitch) && read.said.empty() == !read.finished);
                    // Said without the order of the writes: every setup of before or after is there and has what it had before the press or
                    // what it has after it. Only the one that stays in use may have the songs of after with the options of before.
                    CHECK(read.now.setups.current == disk.setups.current || read.now.setups.current == after.setups.current);
                    for (const MusicSetups* all : {static_cast<const MusicSetups*>(&disk.setups), &after.setups})
                        for (const MusicSetup& setup : all->setups)
                            CHECK(FindSetup(read.now.setups, setup.name) || !FindSetup(disk.setups, setup.name) || !FindSetup(after.setups, setup.name));
                    for (const MusicSetup& setup : read.now.setups.setups) {
                        const MusicSetup *was = FindSetup(disk.setups, setup.name), *will = FindSetup(after.setups, setup.name);
                        const bool stays = was && will && setup.name == disk.setups.current && setup.name == after.setups.current;
                        const bool same = (was && *was == setup) || (will && *will == setup);
                        const bool halves = stays && (setup.choice == was->choice || setup.choice == will->choice) && (setup.options == was->options || setup.options == will->options);
                        CHECK((was || will) && (same || halves) || (std::printf("crash after %zu of %zu writes: %s isn't as before or after\n", done, writes.size(), setup.name.c_str()), false));
                    }
                    // And once more: what was finished stays so
                    CHECK(ReadMusic(files).now == read.now && !ReadMusic(files).finished);
                    PutBack(folder, were);
                    ++crashes;
                }
            }
            switches += !writes.empty() && writes[0] == MusicWrite::kSwitch && after.setups.current != disk.setups.current && after.choice != disk.choice;
            several += writes.size() > 1;
            const StoredMusic stored = StoreMusic(files, disk, after);
            CHECK(!stored.refused && stored.choice && stored.options && stored.setups);
            const ReadMusicNow read = ReadMusic(files);
            CHECK(read.now == after && !read.fixed && !read.finished && !read.stale && read.said.empty() || (std::printf("read back after save %zu\n", saves), false));
            // The two files of before say what plays, as an older version reads them
            CHECK(ReadMusicChoice(files.choice).choice == after.choice && (after.options == MusicOptions{} || ReadMusicOptions(files.options) == after.options));
            disk = after;
            ++saves;
            return wish;
        }
        void Press(std::initializer_list<uint32_t> buttons)
        {
            for (const uint32_t button : buttons) Press(button);
        }
        // To the setups' page, with the cursor on this row of them (after the last: the one that makes a new one), or on an option
        void ToSetups()
        {
            for (int i = 0; i < 12 && (menu.Shown() != I::Page::kPlaces || menu.InRows() || menu.Asking()); ++i) Press(P::kB);
            Press(P::kStart);
        }
        void ToSetup(int row)
        {
            ToSetups();
            Press(P::kLeft);
            for (int i = 0; i < 2 * int(kMostSetups) + 8 && (menu.InOptions() || menu.SetupAt() != row); ++i) Press(P::kDown);
        }
        void ToOption(I::Option option)
        {
            ToSetups();
            for (int i = 0; i < 2 * int(kMostSetups) + 8 && (!menu.InOptions() || menu.OptionAt() != option); ++i) Press(P::kDown);
        }
        int Row(std::string_view name) const { return int(std::ranges::find(menu.Setups().setups, name, &MusicSetup::name) - menu.Setups().setups.begin()); }
    };
    const auto seeded = [&](const fs::path& folder) {
        fs::remove_all(folder);
        fs::create_directories(folder);
        Put(folder / "music-choice.txt", old_choice + "\n");
        Put(folder / "music-options.txt", old_options + "\n");
    };

    // Files from before this stage, without a setups' file: read the same, play the same, and nothing is written
    {
        const fs::path folder = OwnFolder() / "before";
        seeded(folder);
        const MusicFiles files = MusicFilesIn(folder);
        const Files were = FilesIn(folder);
        const ReadMusicNow read = ReadMusic(files);
        const MusicChoice choice = MusicChoiceFrom(old_choice);
        const MusicOptions options = *MusicOptionsFrom(old_options);
        CHECK(read.now.choice == choice && read.now.options == options && !read.fixed && !read.finished && read.said.empty() && read.choice_from == SavedMusic::kFile);
        CHECK(ToText(read.now.choice) == old_choice && ToText(read.now.options) == old_options && !read.now.options.theirs);
        CHECK(read.now.setups.setups.size() == 1 && read.now.setups.current == kFirstSetup && read.now.setups.setups[0].choice == choice);
        CHECK(FilesIn(folder) == were && !fs::exists(files.setups));
        // Every place, every pair of fighters, training and the page after a match: the same songs in the same order as by the two files alone
        for (int place = 0; place < kMusicPlaces; ++place)
            for (int first = 0; first < 20; ++first)
                for (int second = 0; second < 20; second += 3) {
                    MatchFacts facts;
                    facts.mode = (first + second) % 2 ? int(kVersusMode) : int(kTrainingMode), facts.first = first, facts.second = second;
                    const MatchMusic match = MusicOf(facts, place, std::to_string(place));
                    const Plan now = MatchPlan(packs, library, read.now.choice, read.now.options, match);
                    const Plan then = match.training && !PlanOf(packs, library, choice, options, kTrainingMusic).songs.empty()
                                          ? PlanOf(packs, library, choice, options, kTrainingMusic) : PlanOf(packs, library, choice, options, match.key, match.like, match.fighters);
                    CHECK(now.turns == then.turns && now.songs == then.songs && now.order == then.order);
                }
        CHECK(WinPlan(packs, library, read.now.choice, read.now.options).songs == SongList({{2, 0, 0}}));
        // The menu opened and left, the view changed: still no setups' file, and the options as an older version writes them but for nothing
        Bench bench(folder, packs, own, old);
        bench.Press({P::kStart, P::kB, P::kBack, P::kBack, P::kDown, P::kB});
        CHECK(!fs::exists(files.setups) && bench.saves == 2 && TextOf(files.options) == old_options + "\n" && TextOf(files.choice) == old_choice + "\n");
        // An older version changes the two files while there are setups: the one in use has that music then, the others are as they were
        bench.ToSetup(1);
        bench.Press({P::kA, P::kStart});
        CHECK(fs::exists(files.setups) && bench.menu.Setups().current == "SETUP 1" && bench.menu.Setups().setups.size() == 2);
        const MusicSetups with_two = bench.menu.Setups();
        CHECK(SaveMusicChoice(files.choice, MusicChoiceFrom("3=1:0")) && SaveMusicOptions(files.options, *MusicOptionsFrom("music-options view=simple list.2=LATE/1:9 use.6=2 order.1=random")));
        const ReadMusicNow later = ReadMusic(files);
        CHECK(later.said.empty() && later.now.choice == MusicChoiceFrom("3=1:0") && later.now.setups.current == "SETUP 1" && later.now.setups.setups[1].choice == later.now.choice);
        CHECK(ToText(later.now.setups.setups[1].options) == "music-options view=simple sort=name order.1=random list.2=LATE/1:9 use.6=2");
        // The other one: as it was, without the playlist that the older version deleted; what it has of the other one stays
        CHECK(later.now.setups.setups[0].choice == with_two.setups[0].choice && later.now.setups.setups[0].options == SetupPart(with_two.setups[0].options, later.now.options.playlists));
        CHECK(later.now.setups.setups[0].options.plays == std::map<std::string, std::string, std::less<>>({{"5", "bosses"}, {"3s-red-moon", "2"}}) && !later.now.setups.setups[0].options.themes.contains("ken"));
    }

    // The page, press by press, with the files under it
    {
        const fs::path folder = OwnFolder() / "page";
        seeded(folder);
        Bench bench(folder, packs, own, old);
        I& menu = bench.menu;
        const MusicNow first = bench.disk;
        // START: the page, with the cursor on the playlists; A is what START was. B comes back to it, and B again to the places.
        CHECK(bench.Press(P::kStart) == Wish::kNothing && menu.Shown() == I::Page::kSetups && menu.InOptions() && menu.OptionAt() == I::kListsOption);
        CHECK(bench.Press(P::kA) == Wish::kNothing && menu.Shown() == I::Page::kLists && bench.Press(P::kB) == Wish::kNothing && menu.Shown() == I::Page::kSetups);
        CHECK(bench.Press(P::kB) == Wish::kNothing && menu.Shown() == I::Page::kPlaces && bench.Press(P::kStart) == Wish::kNothing && bench.Press(P::kStart) == Wish::kNothing && menu.Shown() == I::Page::kPlaces);
        // Up and down go through both sides; left and right change sides, but on PLAY they change it
        bench.Press({P::kStart, P::kDown});
        CHECK(menu.OptionAt() == I::kBothOption && !menu.Theirs() && bench.Press(P::kRight) == Wish::kSave && menu.Theirs() && bench.Press(P::kLeft) == Wish::kSave && !menu.Theirs());
        CHECK(bench.Press(P::kA) == Wish::kSave && menu.Theirs() && TextOf(bench.files.options).ends_with(" both=theirs\n") && !fs::exists(bench.files.setups));
        bench.Press({P::kDown, P::kDown});
        CHECK(!menu.InOptions() && menu.SetupAt() == 0 && bench.Press(P::kA) == Wish::kNothing && bench.Press(P::kDown) == Wish::kNothing && menu.SetupAt() == 1);  // A on the one in use: nothing
        CHECK(bench.Press(P::kRight) == Wish::kNothing && menu.InOptions() && bench.Press(P::kLeft) == Wish::kNothing && !menu.InOptions() && menu.SetupAt() == 1);
        // Y on the row that makes one: nothing. A: a name, and then it's in use with the music of now; the one from before is as it was.
        CHECK(bench.Press(P::kY) == Wish::kNothing && menu.SetupDoAt() < 0 && bench.Press(P::kA) == Wish::kNothing && menu.Shown() == I::Page::kNaming && menu.Suggested() == "SETUP 1");
        CHECK(bench.Press(P::kB) == Wish::kNothing && menu.Shown() == I::Page::kSetups && menu.Setups().setups.size() == 1 && !fs::exists(bench.files.setups));
        bench.Press({P::kA, P::kA, P::kRight, P::kA});
        CHECK(menu.Typed() == "AB" && bench.Press(P::kStart) == Wish::kSave && menu.Shown() == I::Page::kSetups && menu.Setups().current == "AB" && menu.SetupAt() == 1 && !menu.InOptions());
        CHECK(menu.Setups().setups.size() == 2 && menu.Setups().setups[0].name == kFirstSetup && menu.Setups().setups[0].choice == first.choice && menu.Choice() == first.choice);
        CHECK(menu.Setups().setups[0].options == menu.Setups().setups[1].options && menu.Setups().setups[1].options.theirs && fs::exists(bench.files.setups));
        CHECK(TextOf(bench.files.setups).starts_with("music-setups 1\ncurrent AB\nsetup MY MUSIC\nchoice " + old_choice + "\noptions music-options view=simple sort=name order.7=in-order"));
        // A change belongs to the one in use, at once; the other one doesn't know
        bench.Press({P::kB, P::kBack});
        while (menu.Advanced()) bench.Press(P::kBack);
        bench.Press({P::kDown, P::kDown, P::kDown, P::kRight});  // Germany: another version of its song
        CHECK(menu.Here().name == "GERMANY" && !menu.Choice().places[2].empty() && FindSetup(menu.Setups(), "AB")->choice == menu.Choice() && FindSetup(menu.Setups(), kFirstSetup)->choice == first.choice);
        const MusicChoice second = menu.Choice();
        // USE THIS SETUP: the one in use is kept as it is, then the other one's music plays. Playlists, favourites, view and sorting stay.
        bench.ToSetup(0);
        const MusicOptions before_switch = menu.Options();
        CHECK(bench.Press(P::kA) == Wish::kSave && menu.Setups().current == kFirstSetup && menu.Choice() == first.choice && FindSetup(menu.Setups(), "AB")->choice == second && bench.switches == 1);
        CHECK(menu.Options().playlists == before_switch.playlists && menu.Options().favourites == before_switch.favourites && menu.Options().never == before_switch.never &&
              menu.Options().advanced == before_switch.advanced && menu.Options().sort == before_switch.sort && menu.Options().theirs);
        // Y: name, copy, delete
        CHECK(bench.Press(P::kY) == Wish::kNothing && menu.SetupDoAt() == 0 && bench.Press(P::kA) == Wish::kNothing && menu.Shown() == I::Page::kNaming && menu.Renaming() && menu.Typed() == kFirstSetup);
        CHECK(bench.Press(P::kStart) == Wish::kNothing && menu.Shown() == I::Page::kSetups && menu.SetupDoAt() < 0);  // the same name: nothing to save
        bench.Press({P::kY, P::kA, P::kX, P::kX, P::kX, P::kX, P::kX, P::kX, P::kX, P::kX, P::kA, P::kRight, P::kA});
        CHECK(menu.Typed() == "AB" && bench.Press(P::kStart) == Wish::kNothing && menu.Taken() && menu.Shown() == I::Page::kNaming);  // the other one's name
        CHECK(bench.Press(P::kA) == Wish::kNothing && bench.Press(P::kStart) == Wish::kSave && menu.Setups().current == "ABB" && menu.Setups().setups[0].name == "ABB" && menu.Choice() == first.choice);
        CHECK(TextOf(bench.files.setups).starts_with("music-setups 1\ncurrent ABB\nsetup ABB\n"));
        // A copy: the same music under a name that's free, not in use
        bench.Press({P::kDown, P::kY, P::kDown});
        CHECK(menu.SetupAt() == 1 && menu.SetupDoAt() == 1 && bench.Press(P::kA) == Wish::kNothing && menu.Shown() == I::Page::kNaming && !menu.Renaming() && menu.Typed() == "AB 2");
        CHECK(bench.Press(P::kStart) == Wish::kSave && menu.Setups().setups.size() == 3 && menu.Setups().setups[2].name == "AB 2" && menu.Setups().setups[2].choice == second && menu.Setups().current == "ABB" && menu.SetupAt() == 2);
        // Delete asks; B takes the question back. One that isn't in use: only it goes.
        bench.Press({P::kY, P::kUp});
        CHECK(menu.SetupDoAt() == 2 && bench.Press(P::kA) == Wish::kNothing && menu.Asking() && bench.Press(P::kB) == Wish::kNothing && !menu.Asking() && menu.SetupDoAt() == 2 && menu.Setups().setups.size() == 3);
        CHECK(menu.UsedAfter("AB 2") == "ABB" && bench.Press(P::kA) == Wish::kNothing && bench.Press(P::kA) == Wish::kSave && menu.Setups().setups.size() == 2 && menu.Setups().current == "ABB" && menu.Choice() == first.choice);
        // The one in use: the question names the one that's used then, and that one's music plays
        bench.ToSetup(0);
        bench.Press({P::kY, P::kUp});
        CHECK(menu.UsedAfter("ABB") == "AB" && bench.Press(P::kA) == Wish::kNothing && bench.Press(P::kA) == Wish::kSave && menu.Setups().setups.size() == 1 && menu.Setups().current == "AB" && menu.Choice() == second);
        CHECK(bench.switches == 2 && menu.SetupAt() == 0);
        // The last one can't be deleted
        bench.Press({P::kY, P::kUp});
        CHECK(menu.UsedAfter("AB").empty() && bench.Press(P::kA) == Wish::kNothing && !menu.Asking() && bench.Press(P::kB) == Wish::kNothing && menu.Setups().setups.size() == 1);
        // A playlist that another setup uses is deleted: the question can say so, and there those places are back to normal
        bench.ToSetup(1);
        bench.Press({P::kA, P::kStart});
        CHECK(menu.Setups().current == "SETUP 1" && menu.SetupsWith("1") == std::vector<std::string>{"AB"} && menu.SetupsWith("2") == std::vector<std::string>{"AB"} && menu.SetupsWith("bosses").size() == 1);
        bench.ToOption(I::kListsOption);
        bench.Press(P::kA);
        CHECK(menu.Shown() == I::Page::kLists && menu.ListHere() == "1");
        // A new name goes along by itself
        bench.Press({P::kStart, P::kDown, P::kA, P::kA, P::kStart});
        CHECK(menu.ListName("1") == "RYU MIXA" && FindSetup(menu.Setups(), "AB")->options.plays.at("4") == "1" && FindSetup(menu.Setups(), "AB")->options.playlists[0].name == "RYU MIXA");
        bench.Press({P::kStart, P::kUp, P::kA, P::kA});
        CHECK(!menu.Yours("1") && menu.SetupsWith("1").empty() && !FindSetup(menu.Setups(), "AB")->options.plays.contains("4") && !FindSetup(menu.Setups(), "AB")->options.themes.contains("ken"));
        CHECK(FindSetup(menu.Setups(), "AB")->options.plays.at("3s-red-moon") == "2" && FindSetup(menu.Setups(), "AB")->options.themes.contains("ryu") && FindSetup(menu.Setups(), "AB")->choice == second);
        // The next new playlist gets a number that no setup has in mind
        CHECK(TextOf(bench.files.setups).find("list.1=") == std::string::npos && TextOf(bench.files.setups).find("=1\n") == std::string::npos && TextOf(bench.files.setups).find("list:1") == std::string::npos);
        // RESET ALL MUSIC asks; then this setup is as if nothing was ever chosen, and the playlists, favourites and the other setup stay
        bench.ToOption(I::kResetOption);
        const MusicSetup other = *FindSetup(menu.Setups(), "AB");
        const MusicOptions before_reset = menu.Options();
        CHECK(bench.Press(P::kA) == Wish::kNothing && menu.Asking() && bench.Press(P::kDown) == Wish::kNothing && !menu.Asking() && menu.Choice() == second);
        bench.ToOption(I::kResetOption);
        CHECK(bench.Press(P::kA) == Wish::kNothing && bench.Press(P::kA) == Wish::kSave && menu.Choice() == MusicChoice{} && TextOf(bench.files.choice) == "\n");
        CHECK(menu.Options() == UsedOptions(MusicSetup{}, before_reset) && menu.Options().playlists.size() == 1 && menu.Options().favourites.size() == 2 && !menu.Options().theirs);
        CHECK(*FindSetup(menu.Setups(), "AB") == other && menu.Setups().current == "SETUP 1" && menu.Setups().setups.size() == 2);
        // 20 are the most
        for (int i = 0; menu.Setups().setups.size() < kMostSetups && i < 30; ++i) {
            bench.ToSetup(int(menu.Setups().setups.size()));
            bench.Press({P::kA, P::kStart});
        }
        CHECK(menu.Setups().setups.size() == kMostSetups && menu.SetupsFull() && menu.Setups().current == "SETUP 19");
        bench.ToSetup(int(kMostSetups));
        CHECK(bench.Press(P::kA) == Wish::kNothing && menu.Shown() == I::Page::kSetups && bench.Press(P::kUp) == Wish::kNothing && menu.SetupAt() == int(kMostSetups) - 1);
        bench.Press({P::kY, P::kDown});
        CHECK(bench.Press(P::kA) == Wish::kNothing && menu.Shown() == I::Page::kSetups && menu.Setups().setups.size() == kMostSetups);  // nor a copy
        CHECK(bench.saves > 30 && bench.crashes > 10);
    }

    // The setups' file isn't as it should be: what plays stays, whatever it is
    {
        const fs::path folder = OwnFolder() / "damaged";
        const MusicFiles files = MusicFilesIn(folder);
        const MusicChoice choice = MusicChoiceFrom(old_choice);
        const MusicOptions options = *MusicOptionsFrom(old_options);
        const MusicSetup night{"NIGHT", MusicChoiceFrom("7=1"), SetupPart(*MusicOptionsFrom("music-options list.1=RYU_MIX/ list.2=LATE/ use.4=1 order.4=in-order theme.ken=list:2 theme.q=1:0"), options.playlists), {}};
        const auto with = [&](const std::string& setups) {
            seeded(folder);
            Put(files.setups, setups);
        };
        MusicSetups good{{{kFirstSetup, {}, {}, {}}, night}, kFirstSetup};
        KeepNow(good, choice, options);
        const std::string whole = ToText(good);
        const auto plays = [&](const ReadMusicNow& read) { return read.now.choice == choice && read.now.options == options; };
        // Whole: as written
        with(whole);
        CHECK(ReadMusic(files).now == MusicNow{choice, options, good} && ReadMusic(files).said.empty());
        // Cut off, with nothing from before: the whole ones, and one line
        with(whole.substr(0, whole.rfind("setups ") - 5));
        ReadMusicNow read = ReadMusic(files);
        CHECK(plays(read) && read.now.setups.setups.size() == 1 && read.now.setups.current == kFirstSetup && !read.said.empty() && !read.fixed);
        // Cut off before the one in use was whole: what plays gets a setup again, and the whole one is as it was
        MusicSetups night_first{{night, {kFirstSetup, {}, {}, {}}}, kFirstSetup};
        KeepNow(night_first, choice, options);
        with(ToText(night_first).substr(0, ToText(night_first).rfind("setups ") - 5));
        read = ReadMusic(files);
        CHECK(plays(read) && read.now.setups.setups.size() == 2 && read.now.setups.current == kFirstSetup && read.now.setups.setups[1] == night && read.now.setups.setups[0].choice == choice);
        // Cut off, with a whole one from before: that one
        with(whole.substr(0, whole.rfind("setups ") - 5));
        Put(folder / "music-setups.txt.bak", ToText(MusicSetups{{night}, "NIGHT"}));
        read = ReadMusic(files);
        CHECK(plays(read) && read.now.setups.current == "NIGHT" && read.now.setups.setups.size() == 1 && read.now.setups.setups[0].choice == choice && !read.said.empty());
        // Nothing of ours, zeros, empty: one setup with what plays, one line, and the file that was there is kept beside ours
        for (const std::string& broken : {std::string("something else"), std::string(300, '\0'), std::string()}) {
            with(broken);
            read = ReadMusic(files);
            CHECK(plays(read) && read.now.setups.setups.size() == 1 && read.now.setups.current == kFirstSetup && !read.said.empty() && !read.fixed && TextOf(folder / "music-setups.txt.unread") == broken);
            CHECK(TextOf(files.setups) == broken);  // reading writes nothing over it
        }
        // A newer version's, or bigger than it can be: never written, only the one in use is shown, and what plays stays
        for (const std::string& beyond : {std::string("music-setups 2\ncurrent NIGHT\nsetup NIGHT\nchoice 7=1\nnew-thing 1\nend\n"), std::string("music-setups 1\n") + std::string(kSetupsBytes, '\n')}) {
            with(beyond);
            read = ReadMusic(files);
            CHECK(plays(read) && read.fixed && !read.said.empty() && read.now.setups.setups.size() == 1 && read.now.setups.setups[0].choice == choice);
            MusicNow changed = read.now;
            changed.choice = MusicChoiceFrom("1=1:0");
            changed.setups.setups.push_back(night);
            KeepNow(changed.setups, changed.choice, changed.options);
            CHECK(WritesFor(read.now, changed, true) == std::vector{MusicWrite::kChoice} && !StoreMusic(files, read.now, changed, true).refused && TextOf(files.setups) == beyond);
            CHECK(!SaveMusicSetups(files.setups, good) || beyond.size() > kSetupsBytes);  // not even when asked to
            // The menu offers nothing that would need the file
            I fixed(packs, read.now.choice, own, old, read.now.options);
            fixed.SetSetups(read.now.setups, true);
            for (const uint32_t button : {P::kStart, P::kLeft, P::kA, P::kY, P::kUp, P::kDown, P::kA, P::kY}) CHECK(fixed.Press(button) == Wish::kNothing && fixed.Shown() == I::Page::kSetups && fixed.SetupDoAt() < 0);
            CHECK(!fixed.InOptions() && fixed.SetupAt() == 0 && fixed.SetupsFixed() && fixed.Setups() == read.now.setups);
        }
        // The options can't be read, and setups use playlists: those aren't known, which isn't none. The file stays as it is.
        with(whole);
        fs::remove(files.options);
        read = ReadMusic(files);
        CHECK(read.fixed && !read.said.empty() && read.now.choice == choice && read.now.options.themes.contains("ryu") && read.now.options.orders.size() == 2 && read.now.options.plays == std::map<std::string, std::string, std::less<>>({{"5", "bosses"}}));
        CHECK(TextOf(files.setups) == whole && !StoreMusic(files, read.now, MusicNow{{}, read.now.options, read.now.setups}, read.fixed).refused && TextOf(files.setups) == whole);
        Put(files.options, std::string(50, '\0'));
        CHECK(ReadMusic(files).fixed && TextOf(files.setups) == whole);
        // The choice is gone or broken: the setup in use plays as it was last kept, and it's said
        for (const bool broken : {false, true}) {
            with(whole);
            if (broken) Put(files.choice, std::string(20, '\0'));
            else fs::remove(files.choice);
            read = ReadMusic(files);
            CHECK(plays(read) && !read.fixed && !read.said.empty() && read.now.setups == good);
        }
        // Without setups a file taken away is starting afresh, as it always was; and no setups' file comes of it
        seeded(folder);
        fs::remove(files.choice);
        read = ReadMusic(files);
        CHECK(read.now.choice == MusicChoice{} && read.choice_from == SavedMusic::kNone && read.said.empty() && !fs::exists(files.setups));
        // A switch that was begun (as the first write of one leaves it): finished from the setup as kept, when the two files are as one of the two was
        MusicSetups begun = good;
        MusicOptions night_options = UsedOptions(night, options);
        night_options.setup = "NIGHT";
        const SetupChange to_night{"NIGHT", choice, options, night_options};
        with(ToText(begun, &to_night));
        read = ReadMusic(files);
        CHECK(read.finished && read.now.setups.current == "NIGHT" && read.now.choice == night.choice && read.now.options == night_options && read.now.setups.setups[0] == good.setups[0]);
        CHECK(ReadMusic(files).now == read.now && !ReadMusic(files).finished && TextOf(files.setups).find("next") == std::string::npos);
        // The switch was made, its last write failed, and the player went on changing the new one: nothing of that is undone
        with(ToText(begun, &to_night));
        const MusicChoice went_on = MusicChoiceFrom("7=1 2=2:2 6=1:0");
        CHECK(SaveMusicChoice(files.choice, went_on) && SaveMusicOptions(files.options, night_options));
        read = ReadMusic(files);
        CHECK(!read.finished && read.now.setups.current == "NIGHT" && read.now.choice == went_on && read.now.setups.setups[1].choice == went_on && read.now.setups.setups[0] == good.setups[0]);
        // From the backup a "next" means the switch was made
        with("nothing");
        Put(folder / "music-setups.txt.bak", ToText(begun, &to_night));
        CHECK(SaveMusicChoice(files.choice, went_on));
        read = ReadMusic(files);
        CHECK(!read.finished && read.now.setups.current == "NIGHT" && read.now.choice == went_on && read.now.setups.setups[0] == good.setups[0]);

        // The disk takes no more (here: a folder where the new file would be). A change to the setups alone, or the first write of a switch:
        // refused, and no file is touched. The menu takes the press back and says so.
        with(whole);
        fs::create_directories(folder / "music-setups.txt.new" / "in the way");
        const Files were = FilesIn(folder);
        Bench bench(folder, packs, own, old);
        I& menu = bench.menu;
        MusicNow now = bench.disk, switched = now;
        switched.choice = night.choice, switched.options = UsedOptions(night, now.options), switched.setups.current = "NIGHT";
        KeepNow(switched.setups, switched.choice, switched.options);
        CHECK(WritesFor(now, switched)[0] == MusicWrite::kSwitch && StoreMusic(files, now, switched).refused && FilesIn(folder) == were);
        MusicNow named = now;
        CHECK(RenameSetup(named.setups, "NIGHT", "DAY") && WritesFor(now, named) == std::vector{MusicWrite::kSetups} && StoreMusic(files, now, named).refused && FilesIn(folder) == were);
        menu.Press(P::kStart), menu.Press(P::kLeft), menu.Press(P::kDown);
        CHECK(menu.Press(P::kA) == Wish::kSave && menu.Setups().current == "NIGHT" && menu.Choice() == night.choice);
        menu.TakeBack(now.choice, now.options, now.setups);
        CHECK(menu.NotSaved() && menu.Setups() == now.setups && menu.Choice() == now.choice && menu.Options() == now.options && menu.Shown() == I::Page::kSetups);
        CHECK(menu.Press(P::kUp) == Wish::kNothing && !menu.NotSaved());
        // What plays is still written when the setups can't be: an ordinary change isn't refused, and the file is due the next time
        MusicNow plain = now;
        plain.choice = went_on;
        KeepNow(plain.setups, plain.choice, plain.options);
        CHECK(WritesFor(now, plain) == std::vector{MusicWrite::kChoice} && WritesFor(now, plain, false, true) == std::vector({MusicWrite::kChoice, MusicWrite::kSetups}));
        const StoredMusic stored = StoreMusic(files, now, plain, false, true);
        CHECK(!stored.refused && stored.choice && !stored.setups && ReadMusicChoice(files.choice).choice == went_on && TextOf(files.setups) == whole);
    }

    // Any buttons and whole errands, with the files under every press (Bench): read back equal after each save, and after each crash
    {
        const fs::path folder = OwnFolder() / "any";
        seeded(folder);
        Bench bench(folder, packs, own, old);
        I& menu = bench.menu;
        uint32_t random = 20270101;
        const auto next = [&](uint32_t below) {
            random = random * 48271u % 2147483647u;
            return random / 7 % below;
        };
        size_t made = 0, copied = 0, deleted = 0, deleted_used = 0, used = 0, reset = 0, lists_deleted = 0, elsewhere = 0, named = 0, most = 0;
        for (int i = 0; i < 16000; ++i) {
            const MusicSetups were = menu.Setups();
            const MusicOptions options = menu.Options();
            const int count = int(were.setups.size());
            if (i % 40 == 7) {
                // An errand from start to end
                switch (next(8)) {
                case 0:
                    bench.ToSetup(count);
                    bench.Press({P::kA, next(2) ? P::kA : P::kY, P::kStart});
                    break;
                case 1:
                    bench.ToSetup(int(next(uint32_t(count))));
                    bench.Press(P::kA);
                    break;
                case 2:
                    bench.ToSetup(int(next(uint32_t(count))));
                    bench.Press({P::kY, P::kDown, P::kA, P::kStart});
                    break;
                case 3:
                case 4:
                    bench.ToSetup(int(next(uint32_t(count))));
                    bench.Press({P::kY, P::kUp, P::kA, P::kA});
                    break;
                case 5:
                    bench.ToOption(I::kResetOption);
                    bench.Press({P::kA, P::kA});
                    break;
                case 6:
                    bench.ToOption(I::kListsOption);
                    bench.Press(P::kA);
                    if (menu.Yours(menu.ListHere())) bench.Press({P::kStart, P::kUp, P::kA, P::kA});
                    break;
                case 7:
                    bench.ToSetup(int(next(uint32_t(count))));
                    bench.Press({P::kY, P::kA, P::kX, P::kA, P::kDown, P::kA, P::kStart});
                    break;
                }
            } else {
                bench.Press(1u << next(14), next(5) ? 0 : 1u << next(4));
            }
            const MusicSetups& now = menu.Setups();
            const bool fresh = now.setups.size() > were.setups.size(), gone = now.setups.size() < were.setups.size(), other = now.current != were.current;
            made += fresh && other, copied += fresh && !other, deleted += gone, deleted_used += gone && other, used += other && !fresh && !gone;
            named += !fresh && !gone && std::ranges::any_of(now.setups, [&](const MusicSetup& setup) { return !FindSetup(were, setup.name); });
            reset += !other && menu.Choice() == MusicChoice{} && menu.Options() == UsedOptions(MusicSetup{}, options) && FindSetup(were, were.current)->choice != MusicChoice{};
            if (menu.Options().playlists.size() < options.playlists.size()) {
                ++lists_deleted;
                for (const MusicSetup& setup : were.setups)
                    if (const MusicSetup* const left = FindSetup(now, setup.name); left && setup.name != now.current) elsewhere += left->options != setup.options;
            }
            most = std::max(most, now.setups.size());
        }
        CHECK(made > 20 && copied > 10 && deleted > 20 && deleted_used > 3 && used > 30 && reset > 5 && lists_deleted > 3 && named > 5 && most >= 8);
        CHECK(bench.saves > 1000 && bench.crashes > 300 && bench.switches > 30 && bench.several > 60);
        if (g_failed)
            std::printf("made %zu, copied %zu, deleted %zu (%zu in use), used %zu, reset %zu, playlists deleted %zu (%zu elsewhere), named %zu, most %zu; saves %zu, crashes %zu, switches %zu, several %zu\n",
                        made, copied, deleted, deleted_used, used, reset, lists_deleted, elsewhere, named, most, bench.saves, bench.crashes, bench.switches, bench.several);
    }
    std::error_code gone;
    fs::remove_all(OwnFolder(), gone);

    if (g_failed) std::printf("%d failed\n", g_failed);
    else std::printf("music_setups_test: ok\n");
    return g_failed ? 1 : 0;
}
