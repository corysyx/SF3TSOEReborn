// Music setups: a player's saved music must not go wrong. Everything here goes the way the game goes: the three files are read as the game reads
// them at its start (ReadMusic), the menu gets the pad's presses (MusicMenu::Press), and what it wishes to save is saved as music_screen.cpp does
// (KeepNow, StoreMusic, and TakeBack when the files refuse). Nothing looks inside.
// The player's files of before this stage are the texts below, as that version's own code wrote them (commit 9f5c562). With the path of a
// program as the first word, that program is run instead, also as "the old version started once more in between": it is that version's
// music_choice.cpp with a main that takes `make DIR` (the files below, saved twice), `song DIR` (another song for two places), `options DIR`
// (the view is switched) or `lists DIR` (playlist 1 deleted and a new one made, which gets the number 1 again there). It isn't in this
// repository; without it the same is done to the files by hand. A second word: a folder on a small disk of its own (Linux: mount -t tmpfs -o
// size=64k tmpfs DIR), for the run with a full disk. As an ordinary user the read-only folder is a real one; an administrator writes anywhere,
// and gets blocked file names instead. The folders are this run's own.
#include "menu/music_setups.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <random>

#include "colours/colour_editor.h"
#include "menu/music_match.h"

using namespace sf3tsoereborn::menu;
using P = sf3tsoereborn::colours::Presses;
using Wish = MusicMenu::Wish;
using Page = MusicMenu::Page;
namespace fs = std::filesystem;

namespace {

std::map<int, int> g_failed;  // by the line: a check in a loop says it once, and how often
#define SEE(x, what)                                                                            \
    do {                                                                                        \
        if (!(x) && !g_failed[__LINE__]++) std::printf("FAIL line %d: %s\n    (%s)\n", __LINE__, what, #x); \
    } while (0)

// As oldgen.cpp wrote them with the code of 9f5c562 (each with the line end that it writes)
constexpr const char* kOldChoice = "0=1 2=2:9,1:0 4=6:62,2:9:2 9=2 16=2 17=2 ng-hot-spring=2:4,3:13 ng-pier=1:0 training=1:9 win-screen=2:0\n";
constexpr const char* kOldChoiceBefore = "0=1 9=2\n";
constexpr const char* kOldOptions =
    "music-options view=advanced sort=place order.14=random order.2=in-order order.5=in-order favourites=3:4,2:9 never=4:13,2:0:1 "
    "list.1=RYU_MIX/3:4,5:4,2:9 list.3=BOSSES_TWO/3:15,1:0 use.5=1 use.6=bosses use.7=3 use.ng-docks=1 theme.ken=list:1 theme.ryu=3:4,2:0 "
    "theme-order.ryu=in-order theme-off.14=1 theme-on.13=1\n";
constexpr const char* kOldOptionsBefore = "music-options view=simple sort=name\n";

std::string TextOf(const fs::path& from)
{
    std::ifstream in(from, std::ios::binary);
    return std::string{std::istreambuf_iterator<char>(in), {}};
}
void Put(const fs::path& to, std::string_view text) { std::ofstream(to, std::ios::binary) << text; }
// Every file of a folder, by its name: to see that nothing at all was written
std::map<std::string, std::string> Files(const fs::path& folder)
{
    std::map<std::string, std::string> all;
    for (const auto& entry : fs::directory_iterator(folder))
        if (entry.is_regular_file()) all[entry.path().filename().string()] = TextOf(entry.path());
    return all;
}
void PutFiles(const fs::path& folder, const std::map<std::string, std::string>& all)
{
    fs::remove_all(folder);
    fs::create_directories(folder);
    for (const auto& [name, text] : all) Put(folder / name, text);
}

// The packs: 1 and 2 have songs for a few stages. `second`: without it the pack is away (the disc's files were moved, say)
std::vector<Song> Pack(const std::string& name, std::initializer_list<int> stages)
{
    std::vector<Song> songs;
    for (const int stage : stages)
        for (const char* part : {"_A", "_B", "_A"}) songs.push_back({name + std::to_string(stage) + part, 1, stage, 80, 1, 4, 116 + uint32_t(songs.size())});
    songs.push_back({name + "SEL", 2, 16, 50, 0, 0, 190});
    songs.push_back({name + "MENU", 2, 18, 40, 0, 0, 191});
    return songs;
}
MusicPacksSongs Packs(bool second = true)
{
    MusicPacksSongs packs{{1, Pack("ONE", {0, 9})}};
    if (second) packs[2] = Pack("TWO", {0, 2, 9});
    return packs;
}

std::string g_old_tool;  // oldgen, when it's there
fs::path g_root;
bool Old(const std::string& what, const fs::path& folder)
{
    return std::system(("\"" + g_old_tool + "\" " + what + " \"" + folder.string() + "\"").c_str()) == 0;
}

// One PC with the game on: started from the folder, the music menu open. As music_screen.cpp's PrepareMusic, OnMusicMessage and TakeMusicPad.
struct Pc {
    MusicFiles files;
    MusicPacksSongs packs;
    MusicNow now;
    bool fixed = false, stale = false, refused = false, off = false;
    std::string said;
    size_t most = 99, writes = 0;  // most: the power goes after so many writes of the next save. writes: how many the last save had
    std::optional<MusicMenu> menu;

    explicit Pc(const fs::path& data, MusicPacksSongs with = Packs()) : files(MusicFilesIn(data)), packs(std::move(with))
    {
        ReadMusicNow read = ReadMusic(files);
        now = std::move(read.now);
        fixed = read.fixed, stale = read.stale, said = read.said;
        const std::vector<OldPlace> old{{"ng-hot-spring", 1, "HOT SPRING", "Ryu", {}, -1, "JAPAN"}, {"ng-docks", 1, "DOCKS", "Alex", {}, -1, "U.S.A."}};
        menu.emplace(packs, now.choice, std::array<uint8_t, kMusicPlaces>{}, old, now.options, nullptr);
        menu->SetSetups(now.setups, fixed);
    }
    Wish Press(uint32_t button)
    {
        if (off) return Wish::kNothing;
        const Wish wish = menu->Press(button);
        if (wish != Wish::kSave && wish != Wish::kUse) return wish;
        MusicSetups setups = menu->Setups();
        KeepNow(setups, menu->Choice(), menu->Options());
        const MusicNow after{menu->Choice(), menu->Options(), std::move(setups)};
        writes = WritesFor(now, after, fixed, stale).size();
        const StoredMusic stored = StoreMusic(files, now, after, fixed, stale, most);
        if (most < 99) {
            off = true;
            return wish;
        }
        refused = stored.refused;
        if (stored.refused) {
            menu->TakeBack(now.choice, now.options, now.setups);
            return wish;
        }
        stale = !stored.setups;
        now = after;
        return wish;
    }
    const MusicSetup* Setup(std::string_view name) const { return FindSetup(now.setups, name); }
};

// The pad, as a player would use it: only what the page shows says where the cursor is.
void ToPlaces(Pc& pc)
{
    for (int i = 0; i < 8 && pc.menu->Shown() != Page::kPlaces; ++i) pc.Press(P::kB);
}
void ToSetups(Pc& pc)
{
    if (pc.menu->Shown() == Page::kSetups && pc.menu->SetupDoAt() < 0) return;
    ToPlaces(pc);
    pc.Press(P::kStart);
}
// The row of a setup, or with "+" the row that saves the music of now as a new one
bool Row(Pc& pc, std::string_view name)
{
    ToSetups(pc);
    const auto& all = pc.menu->Setups().setups;
    const int want = name == "+" ? int(all.size()) : int(std::ranges::find(all, name, &MusicSetup::name) - all.begin());
    for (int i = 0; i < 40 && (pc.menu->InOptions() || pc.menu->SetupAt() != want); ++i) pc.Press(P::kDown);
    return !pc.menu->InOptions() && pc.menu->SetupAt() == want;
}
void Option(Pc& pc, MusicMenu::Option option)
{
    ToSetups(pc);
    for (int i = 0; i < 40 && !(pc.menu->InOptions() && pc.menu->OptionAt() == option); ++i) pc.Press(P::kDown);
}
// Types a name on the page with the letters and says START. True: it was taken.
bool Type(Pc& pc, std::string_view text)
{
    if (pc.menu->Shown() != Page::kNaming) return false;
    while (!pc.menu->Typed().empty()) pc.Press(P::kX);
    for (const char c : text) {
        if (c == ' ') {
            pc.Press(P::kY);
            continue;
        }
        for (int row = 0; row < MusicMenu::kKeyRows; ++row) {
            const size_t column = std::string_view(MusicMenu::kKeys[row]).find(c);
            if (column == std::string_view::npos) continue;
            while (pc.menu->KeyRow() != row) pc.Press(P::kDown);
            while (pc.menu->KeyColumn() != int(column)) pc.Press(P::kRight);
            pc.Press(P::kA);
        }
    }
    pc.Press(P::kStart);
    return pc.menu->Shown() != Page::kNaming;
}
bool Use(Pc& pc, std::string_view name) { return Row(pc, name) && pc.Press(P::kA) == Wish::kSave; }
bool New(Pc& pc, std::string_view name) { return Row(pc, "+") && (pc.Press(P::kA), Type(pc, name)); }
// Y on a setup, and one of NAME, COPY, DELETE
void Do(Pc& pc, std::string_view name, MusicMenu::SetupDo what)
{
    if (!Row(pc, name)) return;
    pc.Press(P::kY);
    for (int i = 0; i < int(what); ++i) pc.Press(P::kDown);
    pc.Press(P::kA);
}
bool Place(Pc& pc, int place)
{
    ToPlaces(pc);
    for (int group = 0; group < 8; ++group) {
        const size_t count = pc.menu->Groups()[size_t(pc.menu->InGroup())].entries.size();
        for (size_t i = 0; i < count; ++i) {
            if (pc.menu->Here().places == std::vector<int>{place}) return true;
            pc.Press(P::kDown);
        }
        pc.Press(P::kRB);
    }
    return false;
}
// A place back to its normal song: Y on it (twice when it asks)
void Normal(Pc& pc, int place)
{
    if (!Place(pc, place)) return;
    if (pc.Press(P::kY) != Wish::kSave && pc.menu->Asking()) pc.Press(P::kY);
}
// MAKE AND CHANGE PLAYLISTS, on a playlist, START, and one of its rows
void ListDo(Pc& pc, std::string_view id, MusicMenu::Do what)
{
    Option(pc, MusicMenu::kListsOption);
    pc.Press(P::kA);
    for (int i = 0; i < 50 && pc.menu->ListHere() != id; ++i) pc.Press(P::kDown);
    pc.Press(P::kStart);
    for (int i = 0; i < 6 && pc.menu->Doings()[size_t(pc.menu->DoAt())] != what; ++i) pc.Press(P::kDown);
    pc.Press(P::kA);
}
// The row that makes a new playlist, and its name
bool NewList(Pc& pc, std::string_view name)
{
    Option(pc, MusicMenu::kListsOption);
    pc.Press(P::kA);
    for (int i = 0; i < 50 && !pc.menu->ListHere().empty(); ++i) pc.Press(P::kDown);
    pc.Press(P::kA);
    return Type(pc, name);
}
void ResetAll(Pc& pc)
{
    Option(pc, MusicMenu::kResetOption);
    pc.Press(P::kA);
    pc.Press(P::kA);
}

fs::path Folder(const std::string& name)
{
    const fs::path folder = g_root / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}
// A player's folder from before this stage
fs::path OldFolder(const std::string& name)
{
    const fs::path folder = Folder(name);
    if (!g_old_tool.empty() && Old("make", folder)) return folder;
    Put(folder / "music-choice.txt", kOldChoice), Put(folder / "music-choice.txt.bak", kOldChoiceBefore);
    Put(folder / "music-options.txt", kOldOptions), Put(folder / "music-options.txt.bak", kOldOptionsBefore);
    return folder;
}
// The same player some evenings later: MY MUSIC as it always was, NIGHT (in use: without stage 9's song, PLAY: THEIRS) and THIRD (without
// stage 0's song). All three use the playlists 1 and 3.
fs::path Three(const std::string& name)
{
    const fs::path folder = OldFolder(name);
    Pc pc(folder);
    New(pc, "NIGHT");
    Normal(pc, 9);
    Option(pc, MusicMenu::kBothOption);
    pc.Press(P::kA);
    New(pc, "THIRD");
    Normal(pc, 0);
    Use(pc, "NIGHT");
    return folder;
}

// The options as the player set them: without the word that says which setup they are, which changes with the setup in use
MusicOptions Set(MusicOptions options)
{
    options.setup.clear();
    return options;
}

bool UsesList(const MusicSetup& setup, std::string_view id)
{
    return std::ranges::any_of(setup.options.plays, [&](const auto& use) { return use.second == id; }) ||
           std::ranges::any_of(setup.options.themes, [&](const auto& theme) { return theme.second.list == id; });
}
// Every setup of `all` but the one that's in use in `in` is in `in` just as it was: music, options, a newer version's lines
bool AllKept(const MusicSetups& in, const MusicSetups& all)
{
    return std::ranges::all_of(all.setups, [&](const MusicSetup& setup) {
        const MusicSetup* const found = FindSetup(in, setup.name);
        return setup.name == in.current || (found && *found == setup);
    });
}
// Each one of `in` that isn't in use is one of `all`, as it was: never an empty one, or half of one, under a good one's name
bool NoneMadeUp(const MusicSetups& in, const MusicSetups& all, const MusicSetups* older = nullptr)
{
    return std::ranges::all_of(in.setups, [&](const MusicSetup& setup) {
        if (setup.name == in.current) return true;
        const MusicSetup *const one = FindSetup(all, setup.name), *const other = older ? FindSetup(*older, setup.name) : nullptr;
        return (one && *one == setup) || (other && *other == setup);
    });
}

}  // namespace

int main(int count, char** words)
{
    if (count > 1) g_old_tool = words[1];
    g_root = fs::temp_directory_path() / ("sf3-setups-break-" + std::to_string(std::random_device{}()));  // of this run alone
    fs::create_directories(g_root);
    const MusicChoice old_choice = MusicChoiceFrom(kOldChoice);
    const MusicOptions old_options = *MusicOptionsFrom(kOldOptions);

    // 1. The first start after the update. The player expects to hear exactly what he heard yesterday, to find it as one setup, MY MUSIC, and
    // that looking around in the menu writes nothing: he hasn't changed anything.
    {
        const fs::path folder = OldFolder("first");
        const auto files = Files(folder);
        SEE(MusicChoiceFrom(files.at("music-choice.txt")) == old_choice && *MusicOptionsFrom(files.at("music-options.txt")) == old_options,
            "the old version's own files aren't what this test takes them for");
        Pc pc(folder);
        SEE(pc.now.choice == old_choice && pc.now.options == old_options, "after the update other music plays than before it");
        SEE(pc.now.setups.setups.size() == 1 && pc.now.setups.current == kFirstSetup && pc.said.empty() && !pc.fixed, "no setups yet: one, MY MUSIC, and no warning");
        pc.Press(P::kStart);
        SEE(pc.menu->Shown() == Page::kSetups && pc.menu->InOptions() && pc.Press(P::kA) == Wish::kNothing && pc.menu->Shown() == Page::kLists,
            "START, A is what START was: the playlists");
        pc.Press(P::kB), pc.Press(P::kDown), pc.Press(P::kUp), pc.Press(P::kLeft), pc.Press(P::kY), pc.Press(P::kB), pc.Press(P::kB), pc.Press(P::kB);
        SEE(Files(folder) == files, "looking at the page of the setups changed the player's files");
    }

    // A new player: no folder, no files. The first setup he saves makes them.
    {
        const fs::path folder = g_root / "nothing" / "data";
        Pc pc(folder);
        SEE(pc.now.setups.setups.size() == 1 && pc.now.setups.current == kFirstSetup && pc.now.choice == MusicChoice{} && pc.said.empty() && !fs::exists(folder),
            "a new player has MY MUSIC with the game's own songs, and nothing is written for that");
        SEE(New(pc, "FIRST") && Pc(folder).now == pc.now && pc.now.setups.setups.size() == 2, "his first new setup is there the next day");
    }

    // 2. Setups as they're meant: new, changed, switched, and the game started again in between. Each setup has its own places; the playlists, the
    // favourites, "never play", the view and the sorting are everybody's.
    {
        const fs::path folder = OldFolder("use");
        {
            Pc pc(folder);
            SEE(New(pc, "NIGHT") && pc.now.setups.current == "NIGHT" && pc.now.choice == old_choice && Set(pc.now.options) == old_options && pc.now.options.setup == "NIGHT",
                "SAVE AS A NEW SETUP: the same music under the new name, which is in use");
            Normal(pc, 9);
            Option(pc, MusicMenu::kBothOption);
            SEE(pc.Press(P::kA) == Wish::kSave && pc.now.options.theirs && pc.now.choice.places[9].empty() && pc.Setup("MY MUSIC")->choice == old_choice,
                "a change belongs to the setup in use, and to no other");
        }
        {
            Pc pc(folder);  // the next day
            SEE(pc.now.setups.current == "NIGHT" && pc.now.choice.places[9].empty() && pc.now.options.theirs && pc.said.empty(), "the next day NIGHT is still in use");
            SEE(Use(pc, "MY MUSIC") && pc.now.choice == old_choice && Set(pc.now.options) == old_options, "USE THIS SETUP: MY MUSIC is back just as it was left");
            SEE(MusicChoiceFrom(TextOf(pc.files.choice)) == old_choice, "music-choice.txt is what plays now");
            // What's for all setups: a favourite more while MY MUSIC is in use is there in NIGHT too
            Place(pc, 9), pc.Press(P::kA), pc.Press(P::kA);  // advanced view: the place's rows, then its songs
            SEE(pc.menu->Shown() == Page::kSongs && pc.Press(P::kLT) == Wish::kSave && pc.now.options.favourites != old_options.favourites,
                "a favourite is marked in the list of songs");
        }
        {
            Pc pc(folder);
            const SongList favourites = pc.now.options.favourites;
            SEE(Use(pc, "NIGHT") && pc.now.choice.places[9].empty() && pc.now.options.theirs && pc.now.options.favourites == favourites &&
                    pc.now.options.playlists == old_options.playlists && pc.now.options.never == old_options.never && pc.now.options.advanced,
                "NIGHT has its own places and PLAY: THEIRS; favourites, playlists, never play and the view are everybody's");
            SEE(Use(pc, "MY MUSIC") && !pc.now.options.theirs && pc.now.choice == old_choice, "and MINE/THEIRS is the setup's");
        }
        // PLAY: THEIRS is really followed by a match: Ryu (mine) against Ken, both have a theme that can be heard
        {
            Pc pc(folder);
            int ryu = -1, ken = -1, other = -1;
            for (int i = 0; i < 30; ++i) (FighterKey(i) == "ryu" ? ryu : FighterKey(i) == "ken" ? ken : other) = i;
            const SongList library = Library(pc.packs);
            const MatchMusic match = MusicOf({kOnlineMode, ryu, ken, 0}, 1, "1");
            const Plan mine = MatchPlan(pc.packs, library, pc.now.choice, pc.now.options, match);
            Use(pc, "NIGHT");
            const Plan theirs = MatchPlan(pc.packs, library, pc.now.choice, pc.now.options, match);
            // Ryu's theme has one song that can be heard (2:0); Ken's is the playlist RYU MIX, of which 2:9 can
            SEE(mine.songs == SongList({{2, 0, 0}}) && mine.turns.find("ryu") != std::string::npos && theirs.songs == SongList({{2, 9, 0}}),
                "with PLAY: THEIRS the other fighter's theme plays in the match, with MINE my own");
        }
    }

    // 3. Names, copy, rename, delete, reset, and twenty of them.
    {
        const fs::path folder = Three("names");
        Pc pc(folder);
        const MusicNow three = pc.now;
        SEE(three.setups.setups.size() == 3 && three.setups.current == "NIGHT" && three.choice.places[9].empty() && !three.choice.places[0].empty(), "three setups, NIGHT in use");
        // A name that's taken, in any spelling: the page stays and says so; nothing is changed, and nothing is written
        const auto files = Files(folder);
        Row(pc, "+"), pc.Press(P::kA);
        SEE(!Type(pc, "MY MUSIC") && pc.menu->Taken() && pc.now == three && Files(folder) == files, "a second setup called MY MUSIC isn't made, and the page says why");
        ToSetups(pc);
        Do(pc, "THIRD", MusicMenu::SetupDo::kName);
        SEE(!Type(pc, "NIGHT") && pc.menu->Taken() && pc.now == three, "a setup can't be given the name of another one");
        ToSetups(pc);
        Do(pc, "THIRD", MusicMenu::SetupDo::kName);
        SEE(Type(pc, "") && pc.now == three && Files(folder) == files, "no name typed for a setup that has one: it keeps its name");
        // Nothing typed for a new one: it gets a name by itself rather than none
        SEE(New(pc, "") && pc.now.setups.current == "SETUP 1" && pc.now.choice == three.choice, "a new setup without a typed name is SETUP 1");
        // Thirty letters: the page takes twenty. A second one whose first twenty are the same is the same name, and is refused.
        SEE(New(pc, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123") && pc.now.setups.current == "ABCDEFGHIJKLMNOPQRST", "a name of 30 letters is cut to 20");
        Row(pc, "+"), pc.Press(P::kA);
        SEE(!Type(pc, "ABCDEFGHIJKLMNOPQRSTXXXXXXXXXX") && pc.menu->Taken() && pc.now.setups.setups.size() == 5, "two long names that are the same in their first 20 letters");
        ToSetups(pc);
        // Copy: the copy isn't in use, and has the music of the one it was made of, as that is now
        Do(pc, "MY MUSIC", MusicMenu::SetupDo::kCopy);
        SEE(Type(pc, "") && pc.Setup("MY MUSIC 2") && pc.Setup("MY MUSIC 2")->choice == old_choice && pc.now.setups.current == "ABCDEFGHIJKLMNOPQRST",
            "COPY without a typed name: MY MUSIC 2, the same music, and what's in use stays in use");
        // Rename the one in use: it stays in use, also after a restart
        Use(pc, "NIGHT");
        Do(pc, "NIGHT", MusicMenu::SetupDo::kName);
        SEE(Type(pc, "LATE NIGHT") && pc.now.setups.current == "LATE NIGHT" && !pc.Setup("NIGHT") && pc.now.choice == three.choice && Set(pc.now.options) == Set(three.options),
            "a new name for the setup in use: still in use, same music");
        SEE(Pc(folder).now == pc.now && Pc(folder).said.empty(), "after a restart everything is as it was left");
        // Delete one that isn't in use: it asks first; B is no
        Do(pc, "THIRD", MusicMenu::SetupDo::kDelete);
        SEE(pc.menu->Asking() && pc.Setup("THIRD"), "DELETE asks first");
        pc.Press(P::kB);
        SEE(pc.Setup("THIRD") && !pc.menu->Asking(), "B at the question: nothing is deleted");
        pc.Press(P::kB);
        Do(pc, "THIRD", MusicMenu::SetupDo::kDelete), pc.Press(P::kA);
        SEE(!pc.Setup("THIRD") && pc.now.setups.current == "LATE NIGHT" && pc.now.choice == three.choice, "deleting another setup leaves what plays alone");
        // Delete the one in use: the question names the one that's used then, and that one's music plays, as it was kept
        const std::string then = pc.menu->UsedAfter("LATE NIGHT");
        const MusicSetup* const next = pc.Setup(then);
        const MusicChoice next_choice = next ? next->choice : MusicChoice{};
        Do(pc, "LATE NIGHT", MusicMenu::SetupDo::kDelete), pc.Press(P::kA);
        SEE(next && !pc.Setup("LATE NIGHT") && pc.now.setups.current == then && pc.now.choice == next_choice, "deleting the setup in use: the one that the question named is in use");
        SEE(Pc(folder).now == pc.now, "and so it is after a restart");
        // RESET ALL MUSIC asks, then this setup is back to normal; playlists, favourites, "never play" and the other setups stay
        Use(pc, "MY MUSIC");
        const MusicNow before = pc.now;
        Option(pc, MusicMenu::kResetOption);
        SEE(pc.Press(P::kA) == Wish::kNothing && pc.menu->Asking() && pc.now == before, "RESET ALL MUSIC asks first");
        pc.Press(P::kB);
        SEE(pc.now == before && pc.menu->Shown() == Page::kSetups, "B at the question: nothing is reset");
        ResetAll(pc);
        SEE(pc.now.choice == MusicChoice{} && pc.now.options.plays.empty() && pc.now.options.orders.empty() && pc.now.options.themes.empty() && !pc.now.options.theirs &&
                pc.now.options.no_themes.empty() && pc.now.options.with_themes.empty(),
            "RESET ALL MUSIC: nothing is chosen in this setup any more");
        SEE(pc.now.options.playlists == before.options.playlists && pc.now.options.favourites == before.options.favourites && pc.now.options.never == before.options.never &&
                pc.now.options.advanced == before.options.advanced && pc.now.setups.current == "MY MUSIC" && AllKept(pc.now.setups, before.setups),
            "RESET ALL MUSIC keeps the playlists, the favourites, never play, and every other setup");
        // The last one can't be deleted
        while (pc.now.setups.setups.size() > 1) {
            const std::string other = pc.now.setups.setups[pc.now.setups.setups[0].name == pc.now.setups.current ? 1 : 0].name;
            Do(pc, other, MusicMenu::SetupDo::kDelete), pc.Press(P::kA);
            if (pc.Setup(other)) break;
        }
        const std::string last = pc.now.setups.current;
        Do(pc, last, MusicMenu::SetupDo::kDelete), pc.Press(P::kA), pc.Press(P::kA);
        SEE(pc.now.setups.setups.size() == 1 && pc.Setup(last), "the last setup can't be deleted");
        pc.Press(P::kB);
        // Twenty, and no more: the 21st isn't made, by the new row or by COPY, and nothing is lost by trying
        for (int i = 2; i <= 20; ++i) New(pc, "S" + std::to_string(i));
        SEE(pc.now.setups.setups.size() == kMostSetups && pc.menu->SetupsFull(), "twenty setups");
        const MusicNow twenty = pc.now;
        Row(pc, "+"), pc.Press(P::kA);
        SEE(pc.menu->Shown() == Page::kSetups && pc.now == twenty, "there's no 21st setup");
        Do(pc, "S5", MusicMenu::SetupDo::kCopy);
        if (pc.menu->Shown() == Page::kNaming) Type(pc, "ONE MORE");
        SEE(pc.now == twenty, "nor by COPY");
        ToSetups(pc);
        SEE(Use(pc, "S7") && Use(pc, "S20") && Pc(folder).now == pc.now && Pc(folder).now.setups.setups.size() == kMostSetups && Pc(folder).said.empty(),
            "all twenty are there after a restart");
    }

    // 4. Playlists are everybody's. Deleting one that three setups use: the question names the other two, and there the places that had it go back to
    // normal: never a list that's gone, and never another list in its place. Renaming goes along by itself.
    {
        const fs::path folder = Three("lists");
        const auto three = Files(folder);
        {
            Pc pc(folder);
            SEE(UsesList(*pc.Setup("MY MUSIC"), "1") && UsesList(*pc.Setup("NIGHT"), "1") && UsesList(*pc.Setup("THIRD"), "1"), "all three setups use the playlist RYU MIX");
            ListDo(pc, "3", MusicMenu::Do::kName);
            SEE(Type(pc, "BIG BOSSES") && PlaylistName(pc.now.options, "3") == "BIG BOSSES", "the playlist has its new name");
            Pc again(folder);
            SEE(again.said.empty() && again.now == pc.now && again.Setup("MY MUSIC")->options.plays.at("7") == "3" && Use(again, "THIRD") &&
                    again.now.options.plays.at("7") == "3" && PlaylistName(again.now.options, "3") == "BIG BOSSES",
                "a renamed playlist is still where it was, in every setup");
            ToSetups(pc);
            SEE(pc.menu->SetupsWith("1") == std::vector<std::string>({"MY MUSIC", "THIRD"}), "the question names the other setups that use the playlist");
            ListDo(pc, "1", MusicMenu::Do::kDelete);
            SEE(pc.menu->Asking() && UsesList(*pc.Setup("MY MUSIC"), "1"), "deleting a playlist asks first");
            pc.Press(P::kA);
            SEE(pc.now.options.playlists.size() == 1 && !pc.now.options.plays.contains("5") && !pc.now.options.themes.contains("ken"), "the playlist is gone, and where it played");
        }
        for (int day = 0; day < 2; ++day) {
            Pc pc(folder);
            bool clean = pc.said.empty();
            for (const MusicSetup& setup : pc.now.setups.setups) {
                clean &= !UsesList(setup, "1") && setup.options.plays.contains("7") && setup.options.plays.contains("6") && !setup.options.orders.contains("5") &&
                         setup.options.orders.contains("14") && setup.options.themes.contains("ryu") && setup.choice.places[5].empty();
            }
            SEE(clean && pc.Setup("MY MUSIC")->choice == old_choice, "in the other setups those places are back to normal, and nothing else of theirs has changed");
            if (day) break;
            // A new playlist now: the setups that lost RYU MIX mustn't find the new one in its place
            SEE(NewList(pc, "FRESH") && pc.now.options.playlists.size() == 2, "a new playlist");
        }
        {
            Pc pc(folder);
            bool clean = true;
            for (const char* name : {"MY MUSIC", "THIRD"}) clean &= Use(pc, name) && !pc.now.options.plays.contains("5") && !pc.now.options.themes.contains("ken");
            SEE(clean, "a playlist made after RYU MIX was deleted plays in no place that had RYU MIX");
        }
        // The same, but the power goes between the two writes of the delete (the playlists are written, the setups not yet). A playlist made later
        // gets a number; if it's RYU MIX's old one, the setups that had RYU MIX would play the new one without anybody having said so.
        {
            PutFiles(folder, three);
            {
                Pc pc(folder);
                pc.most = 1;
                ListDo(pc, "1", MusicMenu::Do::kDelete), pc.Press(P::kA);
                SEE(pc.off && pc.writes == 2, "deleting a used playlist writes two files");
            }
            {
                Pc pc(folder);
                NewList(pc, "FRESH");
            }
            Pc pc(folder);
            bool clean = pc.now.options.playlists.size() == 2;
            for (const char* name : {"MY MUSIC", "THIRD"}) clean &= Use(pc, name) && !pc.now.options.plays.contains("5") && !pc.now.options.themes.contains("ken");
            SEE(clean, "power cut while a used playlist was deleted, then a new playlist: the other setups play the NEW playlist where RYU MIX was");
        }
        // And the older version does it: started once more, RYU MIX deleted there, a new playlist made there (it gets the number 1 again).
        if (!g_old_tool.empty()) {
            PutFiles(folder, three);
            SEE(Old("lists", folder), "the old version ran");
            Pc pc(folder);
            bool clean = PlaylistName(pc.now.options, "1") == "OTHER SONGS" && !pc.now.options.plays.contains("5");
            for (const char* name : {"MY MUSIC", "THIRD"}) clean &= Use(pc, name) && !pc.now.options.plays.contains("5") && !pc.now.options.themes.contains("ken");
            SEE(clean, "the old version deleted RYU MIX and made OTHER SONGS: the other setups play OTHER SONGS where RYU MIX was");
        }
    }

    // 5. An older version of ours is started once more in between (a second copy of the game, or the update undone for a day). It knows nothing of
    // setups and changes music-choice.txt. The player hears that change in both versions, so it belongs to the setup that was in use; the others
    // are what they were.
    {
        const fs::path folder = Three("older");
        const MusicNow three = Pc(folder).now;
        MusicChoice changed = three.choice;
        changed.places[3] = {{2, 9, 0}}, changed.places[0].clear();
        if (g_old_tool.empty()) SaveMusicChoice(MusicFilesIn(folder).choice, changed);  // the same two files, the same way
        else SEE(Old("song", folder), "the old version ran");
        {
            Pc pc(folder);
            SEE(pc.now.choice == changed && pc.now.setups.current == "NIGHT" && pc.Setup("NIGHT")->choice == changed && pc.said.empty(),
                "what the older version chose plays, and is NIGHT's, which was in use");
            SEE(AllKept(pc.now.setups, three.setups) && pc.now.options == three.options, "the other setups are as they were");
            SEE(Use(pc, "MY MUSIC") && pc.now.choice == old_choice && Use(pc, "NIGHT") && pc.now.choice == changed && pc.now.options == three.options,
                "switching away and back: the older version's change is still NIGHT's");
        }
        // It writes music-options.txt too (the view), and drops the word it doesn't know: PLAY: THEIRS. That's NIGHT's loss alone.
        if (!g_old_tool.empty()) {
            {
                Pc pc(folder);  // THIRD was made of NIGHT, and has PLAY: THEIRS as well
                Use(pc, "MY MUSIC");
            }
            SEE(Old("options", folder), "the old version ran");
            Pc pc(folder);
            SEE(pc.now.setups.current == "MY MUSIC" && !pc.now.options.advanced && pc.now.choice == old_choice && pc.said.empty(), "the view that the older version set");
            SEE(Use(pc, "THIRD") && pc.now.options.theirs && Use(pc, "NIGHT") && pc.now.options.theirs && pc.now.choice == changed,
                "the setups that weren't in use keep PLAY: THEIRS though the older version doesn't know the word");
        }
    }

    // 6. A pack that's away (its files were moved). Its songs can't be heard, but they're still the player's choice: switching, renaming and
    // starting again without the pack must leave them where they are, so that they play again when the pack is back.
    {
        const fs::path folder = Three("away");
        const MusicNow three = Pc(folder).now;
        {
            Pc pc(folder, Packs(false));
            SEE(pc.now == three, "without the pack the same is read");
            Use(pc, "MY MUSIC"), Use(pc, "THIRD");
            Do(pc, "MY MUSIC", MusicMenu::SetupDo::kName), Type(pc, "OLD ONES");
            Do(pc, "OLD ONES", MusicMenu::SetupDo::kCopy), Type(pc, "OLD TWO");
            Use(pc, "OLD TWO");
        }
        Pc pc(folder);
        SEE(pc.now.choice == old_choice && pc.now.options.themes == old_options.themes && pc.now.options.plays == old_options.plays &&
                pc.Setup("OLD ONES")->choice == old_choice && pc.Setup("NIGHT")->choice == three.choice,
            "songs of a pack that was away are still chosen in every setup when it's back");
    }

    // 7. The power goes between the writes. Whatever is done in the menu, after the next start the player has either all of before or all of
    // after: never the songs of one setup with the orders of another, and every other setup as it was.
    {
        const fs::path folder = Three("crash");
        const auto three = Files(folder);
        struct Doing {
            const char* name;
            void (*run)(Pc&);
                };
        const Doing doings[] = {
            {"USE THIS SETUP", [](Pc& pc) { Use(pc, "MY MUSIC"); }},
            {"USE THIS SETUP (THIRD)", [](Pc& pc) { Use(pc, "THIRD"); }},
            {"SAVE AS A NEW SETUP", [](Pc& pc) { New(pc, "FOURTH"); }},
            {"COPY", [](Pc& pc) { Do(pc, "MY MUSIC", MusicMenu::SetupDo::kCopy), Type(pc, "COPY"); }},
            {"NAME", [](Pc& pc) { Do(pc, "NIGHT", MusicMenu::SetupDo::kName), Type(pc, "DAY"); }},
            {"DELETE the one in use", [](Pc& pc) { Do(pc, "NIGHT", MusicMenu::SetupDo::kDelete), pc.Press(P::kA); }},
            {"DELETE another", [](Pc& pc) { Do(pc, "MY MUSIC", MusicMenu::SetupDo::kDelete), pc.Press(P::kA); }},
            {"PLAY: MINE", [](Pc& pc) { Option(pc, MusicMenu::kBothOption), pc.Press(P::kA); }},
            {"a place's song", [](Pc& pc) { Normal(pc, 0); }},
            {"deleting a playlist", [](Pc& pc) { ListDo(pc, "1", MusicMenu::Do::kDelete), pc.Press(P::kA); }},
            {"RESET ALL MUSIC", [](Pc& pc) { ResetAll(pc); }},
        };
        for (const Doing& doing : doings) {
            PutFiles(folder, three);
            Pc whole(folder);
            const MusicNow before = whole.now;
            doing.run(whole);
            const MusicNow after = Pc(folder).now;
            const size_t writes = whole.writes;
            SEE(after == whole.now && !(after == before) && writes > 0, doing.name);
            for (size_t most = 0; most < writes; ++most) {
                PutFiles(folder, three);
                Pc pc(folder);
                pc.most = most;
                doing.run(pc);
                Pc next(folder);
                const bool either = next.now == before || next.now == after;
                if (!either) std::printf("  %s, power cut after write %zu of %zu: %s\n", doing.name, most, writes, next.said.c_str());
                SEE(either, "power cut between the writes: neither the music of before nor that of after");
                SEE(NoneMadeUp(next.now.setups, before.setups, &after.setups), "power cut between the writes: a setup that wasn't in use isn't what it was");
                // And the day after that: it reads the same again, and the next change is saved
                Pc later(folder);
                SEE(later.now == next.now, "the start after a power cut reads one thing, the start after that another");
                Normal(later, 2);
                SEE(Pc(folder).now == later.now && later.now.choice.places[2].empty(), "after a power cut the next change isn't saved whole");
            }
        }
    }

    // 8. Damaged files. The player's music of now stays what the two old files say; the setups come from the backup when the file is cut; an
    // emptied or half-read setup never stands where a good one was; and when something had to give, the log says it (one line).
    {
        const fs::path folder = Three("damage");
        {
            Pc pc(folder);  // one more change, so that the backup is one step behind: without FOURTH
            New(pc, "FOURTH");
            Use(pc, "NIGHT");
        }
        const auto good = Files(folder);
        const MusicNow now = Pc(folder).now;
        SEE(good.contains("music-setups.txt.bak") && now.setups.setups.size() == 4, "four setups and a backup of the file");
        const std::string text = good.at("music-setups.txt");
        const MusicFiles files = MusicFilesIn(folder);
        const MusicNow older = [&] {
            auto with = good;
            with["music-setups.txt"] = with.at("music-setups.txt.bak");
            PutFiles(folder, with);
            return Pc(folder).now;
        }();
        PutFiles(folder, good);
        // Cut at every byte, with the backup there and without it
        for (const bool backup : {true, false}) {
            if (!backup) fs::remove(fs::path(files.setups) += ".bak");
            for (size_t cut = 0; cut < text.size(); ++cut) {
                Put(files.setups, text.substr(0, cut));
                if (backup) Put(fs::path(files.setups) += ".bak", good.at("music-setups.txt.bak"));
                const ReadMusicNow read = ReadMusic(files);
                const bool all = AllKept(read.now.setups, now.setups);
                SEE(read.now.choice == now.choice && read.now.options == now.options, "a cut setups file changed what plays now");
                SEE(NoneMadeUp(read.now.setups, now.setups, backup ? &older.setups : nullptr), "a cut setups file: a setup is there that is neither the good one nor the backup's");
                if (!all && read.said.empty()) std::printf("  cut at byte %zu of %zu (%s): %zu setups left, no line in the log\n", cut, text.size(), backup ? "backup there" : "no backup", read.now.setups.setups.size());
                if (backup) SEE(all || (!read.said.empty() && AllKept(read.now.setups, older.setups)),
                                "setups file cut off, backup there: setups are missing that the backup has, or nothing is said");
                else SEE(all || !read.said.empty(), "setups file cut off, no backup: setups are gone and the log says nothing");
                if (cut % 41 && (all || !read.said.empty())) continue;
                // The player goes on: a new setup, a change, and the next day. What was read then is what's there now, and a backup that had
                // more than was read is still there to be found.
                Pc pc(folder);
                const MusicNow then = pc.now;
                New(pc, "AFTER");
                Normal(pc, 2);
                Pc next(folder);
                SEE(next.now == pc.now && AllKept(next.now.setups, then.setups), "after a cut setups file the next change lost a setup");
                if (backup) SEE(all || AllKept(MusicSetupsFrom(TextOf(fs::path(files.setups) += ".bak")).setups, older.setups) || AllKept(next.now.setups, older.setups),
                                "a cut setups file that reads as whole: the next change puts it in the place of the good backup, and the setups are gone for good");
                PutFiles(folder, good);
                if (!backup) fs::remove(fs::path(files.setups) += ".bak");
            }
            PutFiles(folder, good);
        }
        // Zeros, as after the power went: all of it, its second half; then the backup too
        for (int kind = 0; kind < 3; ++kind) {
            PutFiles(folder, good);
            Put(files.setups, kind == 1 ? text.substr(0, text.size() / 2) + std::string(text.size() / 2, '\0') : std::string(text.size(), '\0'));
            if (kind == 2) Put(fs::path(files.setups) += ".bak", std::string(900, '\0'));
            const ReadMusicNow read = ReadMusic(files);
            SEE(read.now.choice == now.choice && read.now.options == now.options && !read.said.empty(), "zeros in the setups file: what plays stays, and the log says one line");
            // The backup is one save behind: there FOURTH was in use, with the very music that plays now
            if (kind < 2) SEE(AllKept(read.now.setups, older.setups) && read.now.setups.setups.size() == 4, "zeros in the setups file: the backup's setups count");
            else SEE(read.now.setups.setups.size() == 1 && read.now.setups.setups[0].choice == now.choice, "both broken: one setup with the music of now");
            Pc pc(folder);
            New(pc, "AFTER");
            Normal(pc, 2);
            Pc next(folder);
            SEE(next.now == pc.now && next.said.empty() && next.Setup("AFTER"), "after zeros the setups work again");
        }
        // The backup is one save behind, and that save was SAVE AS A NEW SETUP. NIGHT was in use when the backup was written; then FIFTH was made and
        // emptied with RESET ALL MUSIC (which the setups file isn't written for). The file goes; the backup says NIGHT is in use, and what plays
        // is FIFTH's nothing. The player expects NIGHT as he left it: it was never touched.
        {
            PutFiles(folder, good);
            {
                Pc pc(folder);
                New(pc, "FIFTH");
                ResetAll(pc);
                SEE(pc.Setup("NIGHT")->choice == now.choice && pc.now.choice == MusicChoice{}, "FIFTH is emptied, NIGHT isn't");
            }
            Put(files.setups, std::string(text.size(), '\0'));
            const ReadMusicNow read = ReadMusic(files);
            const MusicSetup* const night = FindSetup(read.now.setups, "NIGHT");
            SEE(night && night->choice == now.choice, "setups file broken one save after a new setup was made: the backup's setup in use (NIGHT) gets the new one's music, its own is gone");
        }
        // The two old files: cut at every byte, with good setups beside them. Whatever they give (the file, or its backup), no other setup changes.
        for (const char* name : {"music-choice.txt", "music-options.txt"}) {
            const std::string whole = good.at(name);
            for (size_t cut = 0; cut < whole.size(); ++cut) {
                PutFiles(folder, good);
                Put(folder / name, whole.substr(0, cut));
                const ReadMusicNow read = ReadMusic(files);
                SEE(read.now.setups.setups.size() == 4 && read.now.setups.current == "NIGHT", "a cut file of what plays: setups went");
                for (const char* other : {"MY MUSIC", "THIRD", "FOURTH"}) {
                    const MusicSetup *const is = FindSetup(read.now.setups, other), *const was = FindSetup(now.setups, other);
                    SEE(is && is->choice == was->choice, "a cut file of what plays changed the songs of a setup that isn't in use");
                }
            }
        }
        // Both broken: music-choice.txt and its backup are zeros. The setups file still has NIGHT as it was last left, and that's the only good
        // copy of what the player had chosen: he expects NIGHT's music back rather than an emptied NIGHT.
        {
            PutFiles(folder, good);
            Put(files.choice, std::string(64, '\0')), Put(fs::path(files.choice) += ".bak", std::string(64, '\0'));
            const ReadMusicNow read = ReadMusic(files);
            SEE(read.now.choice == now.choice, "music-choice.txt and its backup broken: NIGHT is emptied though the setups file has its music");
            Put(files.options, std::string(64, '\0')), Put(fs::path(files.options) += ".bak", std::string(64, '\0'));
            const ReadMusicNow both = ReadMusic(files);
            // The playlists went with that file, and the places that had one with them; the rest of NIGHT is in the setups file
            SEE(both.now.options.orders.contains("14") && both.now.options.orders.contains("2") && both.now.options.theirs == now.options.theirs &&
                    both.now.options.themes.contains("ryu"),
                "music-options.txt and its backup broken: NIGHT's orders, themes and PLAY: THEIRS are gone though the setups file has them");
            // The other setups: there as they were, or the file is left alone until the playlists are known again
            const MusicSetup* const first = FindSetup(both.now.setups, "MY MUSIC");
            SEE((first && first->choice == old_choice) || (both.fixed && TextOf(files.setups) == text), "and the other setups keep their songs");
            if (both.fixed) {
                Pc pc(folder);
                Normal(pc, 2);
                ResetAll(pc);
                SEE(TextOf(files.setups) == text, "while the playlists aren't known the setups file is left as it is");
            }
        }
        // Left-overs of a write that never finished lie around
        {
            PutFiles(folder, good);
            for (const char* name : {"music-choice.txt.new", "music-options.txt.new", "music-setups.txt.new"}) Put(folder / name, std::string("music-setups 1\nsetup X\n"));
            Pc pc(folder);
            SEE(pc.now == now && Use(pc, "MY MUSIC") && Pc(folder).now == pc.now && pc.now.choice == old_choice, "left-over .new files are in nobody's way");
        }
    }

    // 9. Nothing can be written (the folder is read-only, the disk is full). What the files can't take didn't happen: the menu shows what was,
    // says so, and after a restart all is as before. When writing works again, so does everything else.
    {
        const fs::path folder = Three("readonly");
        const auto good = Files(folder);
        std::error_code error;
        fs::permissions(folder, fs::perms::owner_read | fs::perms::owner_exec, error);
        const bool shut = !std::ofstream(folder / "probe").is_open();
        if (!shut) {
            // An administrator writes anywhere. Then folders stand where the new files would be written, which stops each of the three writes.
            fs::permissions(folder, fs::perms::owner_all, error);
            fs::remove(folder / "probe");
            for (const char* name : {"music-choice.txt.new", "music-options.txt.new", "music-setups.txt.new"}) fs::create_directories(folder / name / "in the way");
        }
        {
            Pc pc(folder);
            const MusicNow before = pc.now;
            Use(pc, "MY MUSIC");
            SEE(pc.refused && pc.menu->NotSaved() && pc.now == before && pc.menu->Choice() == before.choice && pc.menu->Setups().current == "NIGHT",
                "USE THIS SETUP that can't be saved: nothing switches, and the page says so");
            New(pc, "NOPE");
            SEE(pc.refused && pc.menu->NotSaved() && pc.now == before && !FindSetup(pc.menu->Setups(), "NOPE"), "a new setup that can't be saved isn't shown as if it were there");
            Do(pc, "THIRD", MusicMenu::SetupDo::kDelete), pc.Press(P::kA);
            SEE(pc.now == before && FindSetup(pc.menu->Setups(), "THIRD"), "a delete that can't be saved didn't happen");
            Do(pc, "THIRD", MusicMenu::SetupDo::kName), Type(pc, "OTHER");
            SEE(pc.now == before && FindSetup(pc.menu->Setups(), "THIRD"), "nor a new name");
        }
        if (shut) fs::permissions(folder, fs::perms::owner_all, error);
        else for (const char* name : {"music-choice.txt.new", "music-options.txt.new", "music-setups.txt.new"}) fs::remove_all(folder / name);
        SEE(Files(folder) == good, "with nothing writable, not one byte of the player's files changed");
        Pc pc(folder);
        SEE(Use(pc, "MY MUSIC") && !pc.refused && pc.now.choice == old_choice && Pc(folder).now == pc.now, "writable again: the switch works");
        if (!shut) std::printf("note: run as an administrator; the read-only folder was stood in for by blocked file names\n");
    }

    // Only the setups file can't be written (it's open elsewhere, say), and a playlist that other setups use is deleted. The playlist goes, as the
    // player said; the setups file is due, and the next change that can be written brings it up to date.
    {
        const fs::path folder = Three("due");
        const fs::path block = folder / "music-setups.txt.new" / "in the way";
        Pc pc(folder);
        fs::create_directories(block);
        ListDo(pc, "1", MusicMenu::Do::kDelete), pc.Press(P::kA);
        SEE(!pc.refused && pc.stale && pc.now.options.playlists.size() == 1 && TextOf(pc.files.setups).find("use.5=1") != std::string::npos,
            "the playlist is deleted though the setups couldn't be written");
        fs::remove_all(block.parent_path());
        Normal(pc, 2);
        SEE(!pc.stale && TextOf(pc.files.setups).find("use.5=1") == std::string::npos && Pc(folder).now == pc.now && Pc(folder).said.empty(),
            "the setups file that was due is written with the next change");
    }

    // The disk is full (the second word: a folder on a small disk of its own, at least 40 KB). As with the read-only folder: what can't be saved
    // didn't happen, and no file of the player's is shorter, emptied or half-written afterwards.
    if (count > 2) {
        const fs::path folder = fs::path(words[2]) / "full";
        PutFiles(folder, Files(Three("full")));
        const auto good = Files(folder);
        const MusicNow before = Pc(folder).now;
        {
            std::ofstream filler(folder / "filler", std::ios::binary);
            const std::string block(4096, 'x');
            for (int i = 0; i < 100000 && filler; ++i) filler << block << std::flush;
        }
        SEE(!SaveMusicSetups(folder / "probe.txt", before.setups), "the disk isn't full: give the test a small disk of its own");
        {
            Pc pc(folder);
            Use(pc, "MY MUSIC");
            SEE(pc.refused && pc.menu->NotSaved() && pc.now == before, "disk full: USE THIS SETUP didn't happen, and the page says so");
            New(pc, "NOPE");
            Do(pc, "THIRD", MusicMenu::SetupDo::kDelete), pc.Press(P::kA);
            SEE(pc.now == before, "disk full: no new setup, no delete");
            Normal(pc, 0);
            ListDo(pc, "1", MusicMenu::Do::kDelete), pc.Press(P::kA);
            ResetAll(pc);
        }
        auto after = Files(folder);
        for (const char* name : {"filler", "probe.txt", "probe.txt.new", "music-choice.txt.new", "music-options.txt.new", "music-setups.txt.new"}) after.erase(name);
        SEE(after == good, "disk full: a file of the player's was changed, cut or emptied");
        std::error_code ignored;
        fs::remove(folder / "filler", ignored);
        Pc pc(folder);
        SEE(pc.now == before && pc.said.empty() && Use(pc, "MY MUSIC") && Pc(folder).now == pc.now && pc.now.choice == old_choice, "room again: all is as before, and a switch works");
        fs::remove_all(folder, ignored);
    }

    // 10. A newer version's file. Its number is higher: then it isn't ours to write, whatever the player presses, and what plays stays. With our own
    // number, lines that we don't know inside a setup are kept and written back through every change.
    {
        const fs::path folder = Three("newer");
        const MusicFiles files = MusicFilesIn(folder);
        const MusicNow three = Pc(folder).now;
        const auto three_files = Files(folder);
        const std::string text = TextOf(files.setups);
        std::string newer = text;
        newer.replace(0, newer.find('\n'), "music-setups 2");
        newer.insert(newer.find("setup "), "share-with everybody\n");
        newer.insert(newer.find("end\n"), "crossfade 3 seconds\n");
        Put(files.setups, newer);
        {
            Pc pc(folder);
            SEE(pc.fixed && !pc.said.empty() && pc.now.choice == three.choice && pc.now.options == three.options && pc.now.setups.current == "NIGHT",
                "a newer version's setups: what plays stays, NIGHT is shown as in use, the log says it");
            Row(pc, "+"), pc.Press(P::kA);
            if (pc.menu->Shown() == Page::kNaming) Type(pc, "MINE");
            ToSetups(pc);
            pc.Press(P::kUp), pc.Press(P::kA), pc.Press(P::kY), pc.Press(P::kA), pc.Press(P::kA), pc.Press(P::kB);
            Normal(pc, 2);
            ResetAll(pc);
            SEE(TextOf(files.setups) == newer && pc.now.choice == MusicChoice{} && MusicChoiceFrom(TextOf(files.choice)) == MusicChoice{},
                "a newer version's setups file is never written; changes to the music of now are still saved");
        }
        SEE(TextOf(files.setups) == newer && Pc(folder).fixed, "and it's still the newer version's after a restart");
        // Our number, unknown lines in two setups
        std::string more = text;
        more.insert(more.find("end\n"), "crossfade 3 seconds\nlit-up yes\n");
        more.insert(more.rfind("end\n"), "crossfade 9 seconds\n");
        PutFiles(folder, three_files);
        Put(files.setups, more);
        {
            Pc pc(folder);
            SEE(!pc.fixed && pc.said.empty() && pc.now.choice == three.choice && pc.now.setups.setups.size() == 3, "unknown lines in a setup: it's read all the same");
            const std::string first = pc.now.setups.setups[0].name, last = pc.now.setups.setups[2].name;
            Use(pc, first), Use(pc, last);
            Do(pc, first, MusicMenu::SetupDo::kName), Type(pc, "RENAMED");
            Do(pc, "RENAMED", MusicMenu::SetupDo::kCopy), Type(pc, "ITS COPY");
            Normal(pc, 2);
            Use(pc, "RENAMED"), ResetAll(pc);
            New(pc, "ANOTHER");
        }
        const std::string after = TextOf(files.setups);
        const auto times = [&](std::string_view line) {
            size_t n = 0;
            for (size_t at = after.find(line); at != std::string::npos; at = after.find(line, at + 1)) ++n;
            return n;
        };
        SEE(times("\ncrossfade 3 seconds\nlit-up yes\n") >= 1 && times("\ncrossfade 9 seconds\n") == 1 && Pc(folder).said.empty(),
            "a newer version's lines in a setup are still in the file after switching, renaming, copying, resetting");
    }

    // 11. The file by hand: two setups with one name, one with none, one with 30 letters. Each is there, under a name of its own.
    {
        const fs::path folder = OldFolder("hand");
        const MusicFiles files = MusicFilesIn(folder);
        Put(files.setups, "music-setups 1\ncurrent TWIN\nsetup TWIN\nchoice 0=1\noptions music-options view=simple sort=name\nend\n"
                          "setup twin\nchoice 9=2\noptions music-options view=simple sort=name\nend\nsetup \nchoice 2=2\noptions music-options\nend\n"
                          "setup ABCDEFGHIJKLMNOPQRSTUVWXYZ0123\nchoice 4=2:9\noptions music-options\nend\n");
        Pc pc(folder);
        SEE(pc.now.setups.setups.size() == 4 && pc.now.choice == old_choice && pc.now.setups.current == "TWIN" && pc.Setup("TWIN")->choice == old_choice,
            "what plays is what the old files say, and it's the setup in use");
        SEE(pc.Setup("TWIN 2") && pc.Setup("TWIN 2")->choice == MusicChoiceFrom("9=2") && pc.Setup("SETUP") && pc.Setup("ABCDEFGHIJKLMNOPQRST") &&
                pc.Setup("ABCDEFGHIJKLMNOPQRST")->choice == MusicChoiceFrom("4=2:9"),
            "equal, empty and too long names in the file: each setup is there under a name of its own");
        SEE(Use(pc, "TWIN 2") && Use(pc, "SETUP") && Use(pc, "ABCDEFGHIJKLMNOPQRST") && Use(pc, "TWIN") && pc.now.choice == old_choice && Pc(folder).now == pc.now,
            "and each can be used");
    }

    std::error_code error;
    if (std::getenv("SF3_KEEP")) std::printf("the folders are kept: %s\n", g_root.string().c_str());  // to look at the files afterwards
    else fs::remove_all(g_root, error);
    int failed = 0;
    for (const auto& [line, times] : g_failed) {
        failed += times > 0;
        if (times > 1) std::printf("line %d failed %d times\n", line, times);
    }
    std::printf(failed ? "%d checks failed\n" : "ok\n", failed);
    return failed != 0;
}
