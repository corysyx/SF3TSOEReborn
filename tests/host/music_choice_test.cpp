// Content > Music: what's chosen, the list of songs that comes of it, and the menu.
#include "menu/music_choice.h"
#include "menu/music_setups.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <set>

#include "colours/colour_editor.h"
#include "menu/old_music.h"

using namespace sf3tsoereborn::menu;
using P = sf3tsoereborn::colours::Presses;
using Wish = MusicMenu::Wish;

namespace {
int g_failed = 0;
#define CHECK(x) \
    if (!(x)) std::printf("line %d: %s\n", __LINE__, #x), ++g_failed

std::vector<Song> Game()
{
    std::vector<Song> songs;
    for (int stage = 0; stage < 16; ++stage)
        for (int part = 0; part < 3; ++part) songs.push_back({"G" + std::to_string(stage), 1, part ? -1 : stage, 60, 1, 8, uint32_t(songs.size())});
    songs.push_back({"over", 0, -1, 60, 0, 0, 48});
    songs.push_back({"select", 1, 16, 60, 1, 8, 49});
    songs.push_back({"versus", 1, 17, 60, 1, 8, 50});
    songs.push_back({"menu", 2, 18, 60, 0, 0, 51});
    return songs;
}
std::vector<Song> Pack(const std::string& name, std::initializer_list<int> stages)
{
    std::vector<Song> songs;
    for (const int stage : stages)
        for (const char* part : {"_A", "_B", "_A"}) songs.push_back({name + std::to_string(stage) + part, 1, stage, 80, 1, 4, 116 + uint32_t(songs.size())});
    songs.push_back({name + "SEL", 2, 16, 50, 0, 0, 190});
    songs.push_back({name + "MENU", 2, 18, 40, 0, 0, 191});
    return songs;
}
bool IsNumber(const std::string& text) { return text.find_first_not_of("0123456789") == std::string::npos; }
}  // namespace

// Of this run alone: two at once would read each other's files
std::filesystem::path OwnFolder()
{
    static const auto folder = std::filesystem::temp_directory_path() / ("sf3-music-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(folder);
    return folder;
}

int main(int count, char** words)
{
    const auto game = Game();
    const MusicPacksSongs packs{{1, Pack("ONE", {0, 9})}, {2, Pack("TWO", {0, 2, 9})}};

    const auto named = [](const std::vector<Song>& songs, size_t i) { return songs[i].name; };

    // As older versions saved it, and what's new
    const MusicChoice none;
    CHECK(ToText(none).empty() && MusicChoiceFrom("") == none && ChosenSongs(game, packs, none) == game);
    const MusicChoice before = MusicChoiceFrom("0=1 9=2 16=2 17=2");
    CHECK(ToText(before) == "0=1 9=2 16=2 17=2" && before.places[9] == SongList({{2, 9, 0}}) && before.places[17] == SongList({{2, 16, 0}}));
    CHECK(MusicChoiceFrom("0=1 junk 9=2 99=1 3=7 =1 4= 5=0 6=2:99 7=2:1:9 8=2:1:1:1 A-b=1:0 ng-x=2 16=2 17=2\r\n") == before);
    const std::string more = "0=1,2:9 4=6:62,2:9:2 ng-hot-spring=2:4,3:13 san-francisco=1:0";
    CHECK(ToText(MusicChoiceFrom(more)) == more && MusicChoiceFrom(more).old.size() == 2 && ToText(MusicChoiceFrom("0=1,1,x,2")) == "0=1,2");
    const auto mixed = ChosenSongs(game, packs, before);
    for (size_t i = 0; i < game.size(); ++i) {
        CHECK(mixed[i].id == game[i].id && mixed[i].place == game[i].place);
        const std::string want = i == 0 || i == 2 ? "ONE0_A" : i == 1 ? "ONE0_B" : i == 27 || i == 29 ? "TWO9_A" : i == 28 ? "TWO9_B" : i == 49 || i == 50 ? "TWOSEL" : game[i].name;
        CHECK(mixed[i].name == want);
    }

    // Any song in any place: another stage's with its rounds, only one of its two, one that belongs to no stage, a menu's in a fight and the other way round
    MusicPacksSongs all = packs;
    all[kArranged] = ArrangedSongs(game);
    all[kOtherSongs] = {{"over", 0, 58, 60, 3, 4, 58}};
    const auto any = ChosenSongs(game, all, MusicChoiceFrom("1=2:9 2=2:9:2 3=6:58 4=2:16 5=4:7 18=1:0"));
    CHECK(named(any, 3) == "TWO9_A" && named(any, 4) == "TWO9_B" && named(any, 5) == "TWO9_A" && any[3].place == 1 && any[3].id == 3 && any[4].place == -1);
    CHECK(named(any, 6) == "TWO9_B" && named(any, 7) == "TWO9_B" && named(any, 8) == "TWO9_B" && named(any, 12) == "TWOSEL" && any[12].kind == 2);
    CHECK(named(any, 9) == "over" && named(any, 11) == "over" && any[9].kind == 2 && any[9].last == 0);  // begins again at its end
    CHECK(named(any, 15) == "G7" && named(any, 51) == "ONE0_A" && any[51].id == 51 && any[51].place == 18 && named(any, 0) == "G0");
    CHECK(PlaceOfSong(game, 0) == 0 && PlaceOfSong(game, 47) == 15 && PlaceOfSong(game, 48) == -1 && PlaceOfSong(game, 51) == 18 && PlaceOfSong(game, 99) == -1);
    // An old stage's song by its name
    CHECK(FindSong(packs, "TWO9_B") == SongRef(2, 9, 2) && FindSong(packs, "ONE0_A") == SongRef(1, 0, 1) && !FindSong(packs, "") && !FindSong(packs, "TWO3_A"));
    // One whose pack is gone: the others of the list, or else the normal song
    CHECK(ChosenSongs(game, {{1, packs.at(1)}}, MusicChoiceFrom("0=2 9=2,1")) == ChosenSongs(game, {{1, packs.at(1)}}, MusicChoiceFrom("9=1")));

    uint32_t random = 7;
    const MusicChoice list = MusicChoiceFrom("0=1,2");
    const auto shuffled = [](const std::string& place, SongList songs, Order order) { return Plan{place, std::move(songs), order}; };
    const SongList five{{1, 0, 0}, {1, 9, 0}, {2, 0, 0}, {2, 2, 0}, {2, 9, 0}};
    {
        // SHUFFLE: each once before any comes again, never twice in a row, also where one round ends and the next begins, and each as often as the others there
        Turns turns(11);
        CHECK(!turns.Now("0") && !turns.Upcoming("0") && !turns.Next("0"));
        CHECK(turns.Sync(shuffled("0", five, Order::kShuffle)) && !turns.Sync(shuffled("0", five, Order::kShuffle)));
        CHECK(turns.Upcoming("0") == turns.Now("0") && !turns.Next("0") && turns.Upcoming("0") != turns.Now("0"));  // the first match has what was said
        std::map<int, int> begins;
        std::optional<SongRef> was;
        for (int again = 0; again < 20000; ++again) {
            std::set<std::pair<int, int>> heard;
            for (int i = 0; i < 5; ++i) {
                const auto now = *turns.Now("0"), next = *turns.Upcoming("0");
                CHECK(now != was);
                if (i == 0) ++begins[now.set * 100 + now.from];
                heard.insert({now.set, now.from});
                was = now;
                CHECK(turns.Next("0") && turns.Now("0") == next);
            }
            CHECK(heard.size() == 5);
        }
        CHECK(begins.size() == 5);
        for (const auto& [song, times] : begins) CHECK(times > 3700 && times < 4300);
        // RANDOM: all about as often, never the same one twice in a row
        turns.Sync(shuffled("0", five, Order::kRandom));
        std::map<int, int> heard;
        for (int i = 0; i < 50000; ++i) {
            const auto before_it = *turns.Now("0");
            CHECK(turns.Next("0") && turns.Now("0") != before_it);
            ++heard[turns.Now("0")->set * 100 + turns.Now("0")->from];
        }
        for (const auto& [song, times] : heard) CHECK(times > 9600 && times < 10400);
        // IN ORDER begins with the first, REPEAT ONE stays with it
        turns.Sync(shuffled("3", five, Order::kInOrder));
        for (int i = 0; i < 12; ++i) {
            turns.Next("3");
            CHECK(turns.Now("3") == five[size_t(i % 5)] && turns.Upcoming("3") == five[size_t((i + 1) % 5)]);
        }
        turns.Sync(shuffled("3", five, Order::kRepeatOne));
        for (int i = 0; i < 3; ++i) CHECK(turns.Now("3") == five[0] && !turns.Next("3"));
        // The menu's song plays already: one more in its list doesn't stop it, without it another begins, and the next match has the next one
        turns.Sync(shuffled("18", {five[1]}, Order::kShuffle), true);
        CHECK(!turns.Sync(shuffled("18", five, Order::kShuffle), true) && turns.Now("18") == five[1] && turns.Upcoming("18") != five[1]);
        CHECK(turns.Next("18") && turns.Sync(shuffled("18", {five[1]}, Order::kShuffle), true) && turns.Now("18") == five[1] && !turns.Next("18"));
        CHECK(turns.Sync(shuffled("18", {}, Order::kShuffle), true) && !turns.Now("18") && !turns.Next("18"));
        // What plays in a match is what's said there, and a song that isn't in the list any more is never said
        turns.Sync(shuffled("0", {five[0], five[2]}, Order::kShuffle));
        std::set<std::string> played;
        for (uint32_t i = 0; i < 2; ++i) played.insert(ChosenSongs(game, packs, list, {}, {}, turns)[0].name), turns.Next("0"), turns.Next("0"), turns.Next("0");
        CHECK(played == std::set<std::string>({"ONE0_A", "TWO0_A"}));
    }

    // What a place plays from
    {
        const SongList library = Library(all);
        CHECK(std::ranges::find(library, SongRef(2, 9, 1)) != library.end() && std::ranges::find(library, SongRef(2, 9, 2)) != library.end());  // each of the two once, not both as well
        CHECK(std::ranges::find(library, SongRef(2, 9, 0)) == library.end() && std::ranges::find(library, SongRef(2, 2, 0)) != library.end());
        CHECK(std::ranges::find(library, SongRef(kOtherSongs, 58, 0)) == library.end());  // short
        const auto plan = [&](const char* choice, const char* options, const char* place, int like = -1) {
            return PlanOf(all, library, MusicChoiceFrom(choice), *MusicOptionsFrom(std::string("music-options ") + options), place, like);
        };
        CHECK(plan("0=1,2", "", "0").songs.size() == 2 && plan("", "", "0").songs.empty() && plan("0=1,2", "", "nowhere").songs.empty());
        CHECK(plan("", "order.0=random", "0").songs == library && plan("0=1,2", "order.0=random never=1:0", "0").songs.size() == library.size() - 1);
        CHECK(plan("", "order.0=random never=2:9", "0").songs.size() == library.size() - 2);  // both that share the stage
        // Never play: only in SHUFFLE and RANDOM, not for one song, and not when none would be left
        CHECK(plan("0=1,2", "never=1:0", "0").songs == SongList({{2, 0, 0}}) && plan("0=1,2", "never=1:0 order.0=in-order", "0").songs.size() == 2);
        CHECK(plan("0=1", "never=1:0", "0").songs.size() == 1 && plan("0=1,2", "never=1:0,2:0", "0").songs.size() == 2);
        CHECK(ChosenSongs(game, packs, MusicChoiceFrom("0=1"), *MusicOptionsFrom("music-options never=1:0"))[0].name == "ONE0_A");
        std::string none_left = "never=";
        for (const SongRef& ref : library) none_left += std::to_string(ref.set) + ":" + std::to_string(ref.from) + ":" + std::to_string(ref.part) + ",";
        CHECK(plan("", (none_left + " order.0=random").c_str(), "0").songs == library);
        // The red moon has Akuma's songs and his turns, until it has something of its own
        CHECK(plan("7=1:0,2:0", "order.7=in-order", "3s-red-moon", 7).turns == "7" && plan("7=1:0,2:0", "order.7=in-order", "3s-red-moon", 7).order == Order::kInOrder);
        CHECK(plan("7=1:0,2:0", "order.3s-red-moon=repeat-one", "3s-red-moon", 7).turns == "3s-red-moon" && plan("7=1:0,2:0", "order.3s-red-moon=repeat-one", "3s-red-moon", 7).songs.size() == 2);
        CHECK(plan("7=1:0 3s-red-moon=2:0", "", "3s-red-moon", 7).songs == SongList({{2, 0, 0}}));
        // One set for all takes the orders of its places too
        MusicChoice choice = MusicChoiceFrom("0=1,2 ng-hot-spring=1:0");
        MusicOptions options = *MusicOptionsFrom("music-options order.0=random order.3=random order.ng-hot-spring=random never=1:0");
        UseSet(all, 1, choice, options);
        CHECK(choice.places[0] == SongList({{1, 0, 0}}) && options.orders.size() == 2 && options.orders.contains("3"));
        UseSet(all, 0, choice, options);
        CHECK(ToText(choice) == "ng-hot-spring=1:0" && options.orders.size() == 1 && options.never.size() == 1);
    }

    // The menu
    using I = MusicMenu;
    std::array<uint8_t, kMusicPlaces> own{};
    own.fill(kArranged);
    const std::vector<OldPlace> old{{"ng-hot-spring", 1, "ONSEN RESORT", "Ken", SongRef{1, 0, 0}}, {"san-francisco", 2, "PIER", "Ken", {}}};
    I menu(all, {}, own, old);
    const auto press = [&](I& on, std::initializer_list<uint32_t> buttons) {
        Wish wish = Wish::kNothing;
        for (const uint32_t button : buttons) wish = on.Press(button);
        return wish;
    };
    // The fighters are a group too, but only the advanced view shows it; training and the page after a match are with the menus
    CHECK(menu.Groups().size() == 5 && menu.Groups()[0].entries.size() == 17 && menu.Groups()[1].entries.size() == 1 && menu.Groups()[2].entries[0].old == "ng-hot-spring" && menu.Groups()[4].entries.size() == 4);
    CHECK(menu.Groups()[3].themes && menu.Groups()[3].entries.size() == 20 && menu.Tabs() == std::vector<int>({0, 1, 2, 4}));
    CHECK(I(all, {}, own).Groups().size() == 3 && I(all, {}, own).Tabs().size() == 2);  // no old stages on this PC
    CHECK(menu.Here().name == "EVERYTHING" && menu.SetInUse() == kArranged && press(menu, {P::kUp}) == Wish::kNothing && menu.Here().name == "UNKNOWN");
    press(menu, {P::kUp, P::kUp});
    CHECK(menu.Here().name == "Q" && menu.InUse(menu.Here()) == SongList({{kArranged, 13, 0}}) && !menu.Changed(menu.Here()));
    CHECK(press(menu, {P::kLeft, P::kRight}) == Wish::kNothing && menu.Here().name == "Q" && menu.Choice() == none);  // no other set here has it
    // Another stage's song: listen, use it, add one, take it out, back to normal
    const auto to = [&](I& on, const SongRef& ref) {
        for (size_t i = 0; i <= on.Rows().size(); ++i, on.Press(P::kDown))
            if (on.Rows()[size_t(on.RowAt())].ref == ref) return true;
        return false;
    };
    CHECK(press(menu, {P::kA}) == Wish::kNothing && menu.Shown() == I::Page::kSongs && menu.AtTab() == I::kAll && menu.Rows()[size_t(menu.RowAt())].ref == SongRef(kArranged, 13, 0));
    CHECK(to(menu, {kArranged, 12, 0}) && press(menu, {P::kX}) == Wish::kPlay && menu.Playing() == SongRef(kArranged, 12, 0) && press(menu, {P::kX}) == Wish::kStop && !menu.Playing());
    CHECK(press(menu, {P::kA}) == Wish::kUse && ToText(menu.Choice()) == "13=4:12" && menu.Playing() == SongRef(kArranged, 12, 0));
    CHECK(to(menu, {2, 0, 2}) && press(menu, {P::kY}) == Wish::kSave && ToText(menu.Choice()) == "13=4:12,2:0:2");
    // Several songs aren't lost by one press, and any other button is a no
    CHECK(press(menu, {P::kA}) == Wish::kNothing && menu.Asking() && press(menu, {P::kDown}) == Wish::kNothing && !menu.Asking() && press(menu, {P::kA}) == Wish::kNothing && ToText(menu.Choice()) == "13=4:12,2:0:2");
    CHECK(press(menu, {P::kB}) == Wish::kStop && menu.Shown() == I::Page::kPlaces && menu.InUse(menu.Here()).size() == 2);
    CHECK(press(menu, {P::kA}) == Wish::kNothing && menu.Rows()[size_t(menu.RowAt())].ref.from == 12);  // starts at the first of them
    CHECK(press(menu, {P::kY}) == Wish::kSave && ToText(menu.Choice()) == "13=2:0:2" && to(menu, {kArranged, 13, 0}) && press(menu, {P::kY}) == Wish::kSave && ToText(menu.Choice()) == "13=2:0:2,4");
    CHECK(press(menu, {P::kA, P::kA}) == Wish::kUse && menu.Choice() == none);  // the normal one alone is no choice
    CHECK(to(menu, {kArranged, 12, 0}) && press(menu, {P::kY}) == Wish::kSave);
    CHECK(ToText(menu.Choice()) == "13=4,4:12" && press(menu, {P::kB, P::kY, P::kY}) == Wish::kSave && menu.Choice() == none && press(menu, {P::kY}) == Wish::kNothing);
    // The old stages, one with its own song and one without
    CHECK(press(menu, {P::kRB, P::kA}) == Wish::kNothing && menu.Here().old == "san-francisco" && menu.RowAt() == 0 && to(menu, {kArranged, 0, 0}));
    CHECK(press(menu, {P::kY}) == Wish::kSave && ToText(menu.Choice()) == "san-francisco=4:0" && press(menu, {P::kY}) == Wish::kSave && menu.Choice() == none);
    press(menu, {P::kB, P::kRB, P::kA});
    CHECK(to(menu, {1, 9, 1}) && press(menu, {P::kY}) == Wish::kSave && menu.Choice().old.at("ng-hot-spring").size() == 2);
    // Everything, and all back
    press(menu, {P::kB, P::kLB, P::kLB, P::kA});
    CHECK(menu.Shown() == I::Page::kSets && menu.Set() == kArranged && press(menu, {P::kUp}) == Wish::kNothing && menu.Set() == kSecondImpact);
    CHECK(press(menu, {P::kA}) == Wish::kUse && ToText(menu.Choice()).starts_with("0=2 2=2 9=2 16=2 17=2 18=2 ng-hot-spring=") && menu.SetInUse() == kSecondImpact && menu.Playing() == SongRef(2, 18, 0));
    CHECK(press(menu, {P::kUp, P::kA}) == Wish::kUse && ToText(menu.Choice()).starts_with("0=1 2=2 9=1 16=1 17=1 18=1 ng"));
    CHECK(press(menu, {P::kB}) == Wish::kStop && press(menu, {P::kY}) == Wish::kNothing && menu.Asking() && press(menu, {P::kDown}) == Wish::kNothing && !menu.Asking());
    CHECK(press(menu, {P::kUp, P::kY, P::kY}) == Wish::kSave && menu.Choice() == none && press(menu, {P::kB}) == Wish::kClose);

    // The red moon has what Akuma's stage has, until something is chosen for it
    I moon(all, {}, own, {{"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7}});
    CHECK(moon.Groups()[0].entries.size() == 18 && press(moon, {P::kUp}) == Wish::kNothing && moon.Here().old == "3s-red-moon" && !moon.Changed(moon.Here()));
    CHECK(moon.InUse(moon.Here()) == SongList({{kArranged, 7, 0}}));
    I follows(all, MusicChoiceFrom("7=2:9"), own, {{"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7}});
    press(follows, {P::kUp});
    CHECK(follows.InUse(follows.Here()) == SongList({{2, 9, 0}}) && !follows.Changed(follows.Here()));
    press(follows, {P::kA});
    CHECK(to(follows, {kArranged, 7, 0}) && press(follows, {P::kA}) == Wish::kUse && ToText(follows.Choice()) == "7=2:9 3s-red-moon=4:7");  // Akuma's normal one, while his stage has another
    CHECK(press(follows, {P::kB, P::kY}) == Wish::kSave && ToText(follows.Choice()) == "7=2:9");

    // Left and right: the versions of a place's own song, heard and saved at once, and round again
    all[kOnlineEdition] = all[kArranged];
    std::erase_if(all[kOnlineEdition], [](const Song& song) { return song.place == 9; });
    I simple(all, {}, own, old);
    press(simple, {P::kDown});
    CHECK(simple.Versions(simple.Here()) == SongList({{1, 0, 0}, {2, 0, 0}, {4, 0, 0}, {5, 0, 0}}));  // there's no arcade set
    CHECK(press(simple, {P::kRight}) == Wish::kUse && ToText(simple.Choice()) == "0=5" && simple.Playing() == SongRef(5, 0, 0));
    CHECK(press(simple, {P::kRight}) == Wish::kUse && ToText(simple.Choice()) == "0=1" && press(simple, {P::kLeft, P::kLeft}) == Wish::kUse && simple.Choice() == none && simple.Playing() == SongRef(4, 0, 0));
    CHECK(press(simple, {P::kX}) == Wish::kStop && press(simple, {P::kLeft}) == Wish::kUse && ToText(simple.Choice()) == "0=2" && press(simple, {P::kDown}) == Wish::kStop && !simple.Playing());
    CHECK(simple.Press(P::kLeft, P::kLeft) == Wish::kNothing && simple.Press(P::kLeft, P::kDown) == Wish::kNothing && ToText(simple.Choice()) == "0=2");  // held on, or down as well
    // The character select: two places at once. The main menu.
    press(simple, {P::kLB, P::kRight});
    CHECK(simple.Here().name == "CHARACTER SELECT" && ToText(simple.Choice()) == "0=2 16=1 17=1");
    CHECK(press(simple, {P::kLeft, P::kDown, P::kLeft}) == Wish::kUse && ToText(simple.Choice()) == "0=2 16=2 17=2 18=2");

    // Several songs, or another stage's: it asks first, and anything else is a no
    const std::string asks = "0=1,2:9,4 1=2:9 9=2:9:1,1";
    I ask(all, MusicChoiceFrom(asks), own, old);
    CHECK(press(ask, {P::kDown, P::kRight}) == Wish::kNothing && ask.Replacing() == 3 && ToText(ask.Choice()) == asks);
    CHECK(ask.Press(P::kRight, P::kRight) == Wish::kNothing && ask.Replacing() == 3);  // held on, it's no answer
    CHECK(press(ask, {P::kDown}) == Wish::kNothing && !ask.Replacing() && press(ask, {P::kLeft}) == Wish::kNothing && ask.Replacing() == 1 && ToText(ask.Choice()) == asks);
    CHECK(press(ask, {P::kLeft}) == Wish::kUse && !ask.Replacing() && ToText(ask.Choice()) == "0=1,2:9,4 1=5 9=2:9:1,1" && ask.Playing() == SongRef(5, 1, 0));
    CHECK(press(ask, {P::kUp, P::kX, P::kRight}) == Wish::kNothing && ask.Playing() && press(ask, {P::kRight}) == Wish::kUse && ToText(ask.Choice()) == "0=5 1=5 9=2:9:1,1");
    // Songs that can't play now would be lost as well
    I away({{1, packs.at(1)}, {kArranged, all[kArranged]}}, MusicChoiceFrom("0=1,2:9 1=2:9 9=2"), own);
    CHECK(press(away, {P::kDown, P::kRight}) == Wish::kNothing && away.Replacing() == 2);
    CHECK(press(away, {P::kDown, P::kRight}) == Wish::kNothing && away.Replacing() == 1 && press(away, {P::kRight}) == Wish::kUse && ToText(away.Choice()) == "0=1,2:9 9=2");
    while (away.Here().name != "BRAZIL") press(away, {P::kDown});
    CHECK(press(away, {P::kRight}) == Wish::kUse && ToText(away.Choice()) == "0=1,2:9 9=1");  // its own of a pack that's gone: no question

    // An old stage's: its own, and its fighter's in the other sets
    CHECK(SongOfFighter(kNewGeneration, "Ken", "") == SongRef(1, 4, 0) && SongOfFighter(kSecondImpact, "Ken", "") == SongRef(2, 0, 2) && SongOfFighter(kArcade, "Ken", "") == SongRef(3, 0, 0));
    CHECK(SongOfFighter(kArcade, "", "GERMANY") == SongRef(3, 2, 0) && !SongOfFighter(kArcade, "", "AMAZON") && !SongOfFighter(kArcade, "Nobody", "GERMANY"));
    I theirs(all, {}, own, {{"2i-pier", 2, "PIER", "Ken", SongRef{2, 0, 2}, -1, "AMERICA"}, {"2i-fair", 2, "FAIR", "", {}, -1, "GERMANY"}, {"2i-cave", 2, "CAVE", "", SongRef{2, 9, 1}, -1, "AMAZON"}});
    press(theirs, {P::kRB});
    CHECK(theirs.Versions(theirs.Here()) == SongList({{2, 0, 2}, {4, 0, 0}, {5, 0, 0}}));
    CHECK(press(theirs, {P::kRight}) == Wish::kUse && ToText(theirs.Choice()) == "2i-pier=4:0" && press(theirs, {P::kLeft}) == Wish::kUse && theirs.Choice() == none);
    CHECK(press(theirs, {P::kDown, P::kLeft}) == Wish::kUse && ToText(theirs.Choice()) == "2i-fair=5:2" && press(theirs, {P::kY}) == Wish::kSave);  // it had Mexico's: nothing to lose
    CHECK(press(theirs, {P::kDown, P::kLeft}) == Wish::kNothing && theirs.Versions(theirs.Here()).size() == 1 && theirs.Choice() == none);
    // The red moon has the versions of Akuma's, and they stay his alone
    I red(all, MusicChoiceFrom("7=5"), own, {{"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7, {}}});
    CHECK(press(red, {P::kUp, P::kLeft}) == Wish::kUse && ToText(red.Choice()) == "7=5 3s-red-moon=4:7" && press(red, {P::kLeft}) == Wish::kUse && ToText(red.Choice()) == "7=5");

    // None of the songs chosen for the red moon is there: then Akuma's playlist plays, and it's the one that has to move on (sub_8231E928)
    const auto gone = MusicChoiceFrom("7=4,5 3s-red-moon=2:9,1:0");
    CHECK(Playable({{kArranged, all[kArranged]}, {kOnlineEdition, all[kOnlineEdition]}}, gone.old.at("3s-red-moon")).empty() && Playable(all, gone.places[7]).size() == 2);

    // The order in the simple view: only with several songs
    I turned(all, MusicChoiceFrom("0=1,2:9 1=2:9"), own, old);
    CHECK(press(turned, {P::kDown, P::kLT}) == Wish::kSave && turned.OrderHere(turned.Here()) == Order::kInOrder && ToText(turned.Options()) == "music-options view=simple sort=name order.0=in-order");
    CHECK(press(turned, {P::kLT}) == Wish::kSave && turned.OrderHere(turned.Here()) == Order::kRandom && turned.CanOrder(turned.Here()) && ToText(turned.Choice()) == "0=1,2:9 1=2:9");
    CHECK(press(turned, {P::kLT, P::kLT}) == Wish::kSave && turned.Options() == MusicOptions{} && press(turned, {P::kDown, P::kLT}) == Wish::kNothing && turned.Options() == MusicOptions{});
    CHECK(press(turned, {P::kRT}) == Wish::kNothing && turned.Shown() == I::Page::kPlaces);  // copying is for the advanced view
    // RANDOM: one's own version ends it, and so does picking a song
    press(turned, {P::kUp, P::kLT, P::kLT});
    CHECK(press(turned, {P::kRight}) == Wish::kNothing && turned.Replacing() == 2 && press(turned, {P::kRight}) == Wish::kUse && turned.Options() == MusicOptions{} && ToText(turned.Choice()) == "1=2:9");

    // The advanced view
    const auto here_is = [](const I& on, const char* name) { return on.Here().name == name; };
    I more_of(all, MusicChoiceFrom("0=1,2:9"), own, {old[0], old[1], {"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7, {}}});
    CHECK(press(more_of, {P::kDown, P::kBack}) == Wish::kSave && more_of.Advanced() && press(more_of, {P::kLT}) == Wish::kNothing && here_is(more_of, "AMERICA") && !more_of.InRows());
    CHECK(press(more_of, {P::kA}) == Wish::kNothing && more_of.InRows() && more_of.AtRow() == I::kMusicRow && press(more_of, {P::kDown, P::kLeft}) == Wish::kSave && more_of.OrderHere(more_of.Here()) == Order::kRepeatOne);
    CHECK(more_of.Press(P::kLeft, P::kLeft) == Wish::kNothing && press(more_of, {P::kA}) == Wish::kSave && more_of.Options().orders.empty());  // held on it does nothing
    CHECK(press(more_of, {P::kUp, P::kA}) == Wish::kNothing && more_of.Shown() == I::Page::kSongs && press(more_of, {P::kB}) == Wish::kNothing && more_of.InRows());
    CHECK(press(more_of, {P::kB}) == Wish::kNothing && !more_of.InRows() && press(more_of, {P::kDown, P::kRight, P::kDown, P::kRight}) == Wish::kSave && more_of.OrderHere(more_of.Here()) == Order::kRandom);
    CHECK(more_of.Changed(more_of.Here()) && press(more_of, {P::kY}) == Wish::kSave && !more_of.Changed(more_of.Here()) && more_of.Options().orders.empty());
    // Akuma's plays any song: the red moon can still have its normal one
    press(more_of, {P::kB});
    while (!here_is(more_of, "JAPAN HOUSYU")) press(more_of, {P::kDown});
    press(more_of, {P::kRight, P::kDown, P::kRight, P::kB});
    while (!here_is(more_of, "RED MOON")) press(more_of, {P::kDown});
    CHECK(more_of.OrderHere(more_of.Here()) == Order::kRandom && !more_of.Changed(more_of.Here()) && press(more_of, {P::kRight, P::kDown, P::kRight}) == Wish::kSave);
    CHECK(more_of.OrderHere(more_of.Here()) == Order::kShuffle && ToText(more_of.Choice()) == "0=1,2:9 3s-red-moon=4:7" && press(more_of, {P::kY}) == Wish::kSave && !more_of.Changed(more_of.Here()));

    // Copying: ticks, what goes, then the question
    I copy(all, MusicChoiceFrom("0=1,2:9,2 1=2:9 9=1,2,4:3"), own, {old[0], old[1], {"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7, {}}}, *MusicOptionsFrom("music-options view=advanced order.0=in-order order.9=random"));
    const std::string all_before = ToText(copy.Choice());
    CHECK(press(copy, {P::kRT}) == Wish::kNothing && copy.Shown() == I::Page::kPlaces && press(copy, {P::kDown, P::kRT}) == Wish::kNothing && copy.Shown() == I::Page::kCopy);
    CHECK(copy.Targets().size() == 16 && copy.Targets()[0]->name == "RUSSIA" && press(copy, {P::kRT}) == Wish::kNothing && !copy.Asking());  // no ticks yet
    press(copy, {P::kA, P::kDown, P::kA});
    CHECK(copy.Ticks() == 2 && copy.Replaced().size() == 1 && copy.Replaced()[0]->name == "RUSSIA" && press(copy, {P::kRT}) == Wish::kNothing && copy.Asking() && ToText(copy.Choice()) == all_before);
    CHECK(press(copy, {P::kB}) == Wish::kNothing && !copy.Asking() && copy.Shown() == I::Page::kCopy && press(copy, {P::kX}) == Wish::kNothing && copy.Ticks() == 16 && press(copy, {P::kX}) == Wish::kNothing && copy.Ticks() == 0);
    press(copy, {P::kLB, P::kA, P::kRB, P::kUp, P::kA, P::kRB, P::kA});  // the character select, the red moon, San Francisco
    CHECK(copy.Ticks() == 3 && press(copy, {P::kRT, P::kRT}) == Wish::kSave && copy.Shown() == I::Page::kPlaces && here_is(copy, "AMERICA"));
    CHECK(ToText(copy.Choice()) == "0=1,2:9,2 1=2:9 9=1,2,4:3 16=1:0,2:9,2:0 17=1:0,2:9,2:0 3s-red-moon=1:0,2:9,2:0 san-francisco=1:0,2:9,2:0" || (std::printf("%s\n", ToText(copy.Choice()).c_str()), false));
    CHECK(copy.Options().orders.size() == 5 && copy.Options().orders.at("16") == Order::kInOrder && copy.Options().orders.at("3s-red-moon") == Order::kInOrder && copy.Options().orders.at("san-francisco") == Order::kInOrder);

    // A fighter's theme: as it's saved, and what a match plays with it
    {
        const std::string text = "music-options view=simple sort=name list.1=MIX/4:4,2:9:1,4:13 theme.chun-li=list:1 theme.ken=list:bosses theme.ryu=4:4,2:9:1 theme-order.ryu=in-order theme-off.14=1 "
                                 "theme-off.ng-hot-spring=1";
        const auto read = MusicOptionsFrom(text);
        CHECK(read && ToText(*read) == text && read->themes.size() == 3 && read->themes.at("ryu").order == Order::kInOrder && read->themes.at("ryu").songs.size() == 2);
        CHECK(read && read->themes.at("chun-li").list == "1" && read->themes.at("chun-li").songs.empty() && read->no_themes.contains("14"));
        // What can't be: no songs, a playlist that isn't there, any song, an order alone, a name that's none. The last word of two counts
        const auto odd = MusicOptionsFrom("music-options theme.ryu= theme.ken=list:9 theme.alex=1:0 theme-order.alex=random theme-order.q=in-order theme.Ryu=1:0 theme.=1:0 theme.yun=1:0 theme.yun=list:arcade "
                                          "theme-off.3=0 theme-off.A=1 theme.sean=9:9,x");
        CHECK(odd && ToText(*odd) == "music-options view=simple sort=name theme.alex=1:0 theme.yun=list:arcade" || (std::printf("%s\n", ToText(*odd).c_str()), false));
        CHECK(ToText(MusicOptions{}) == "music-options view=simple sort=name" && MusicOptionsFrom(ToText(*read)) == read);

        CHECK(FighterKey(2) == "ryu" && FighterKey(0) == "gill" && FighterKey(15) == "chun-li" && FighterKey(19) == "remy" && FighterKey(20).empty() && FighterKey(-1).empty());
        // Mine first; without one of my own, player 1's. Two of the same fighter are one
        using Keys = std::vector<std::string>;
        CHECK(ThemesOf(2, 11) == Keys({"ryu", "ken"}) && ThemesOf(2, 11, 1) == Keys({"ken", "ryu"}) && ThemesOf(2, 11, 0) == Keys({"ryu", "ken"}));
        CHECK(ThemesOf(2, 2, 1) == Keys({"ryu"}) && ThemesOf(99, 17) == Keys({"q"}) && ThemesOf(-1, 40).empty());

        const SongList library = Library(all);
        const MusicChoice choice = MusicChoiceFrom("8=1:0,2:0 training=2:9 win-screen=1:0");
        MusicOptions use = *MusicOptionsFrom("music-options list.1=MIX/4:4,2:9:1,4:13 list.2=GONE/3:1 use.5=1 theme.ryu=4:4,2:9:1 theme-order.ryu=in-order theme.chun-li=list:1 theme.q=3:1 theme.yun=list:2 "
                                             "theme.necro=2:0 theme-off.3=1 theme-off.ng-hot-spring=1 never=4:4");
        const auto plan = [&](const char* place, Keys fighters, int like = -1) { return PlanOf(all, library, choice, use, place, like, fighters); };
        const auto same = [](const Plan& a, const Plan& b) { return a.turns == b.turns && a.songs == b.songs && a.order == b.order; };
        // The theme comes before the place's songs, and those before the normal song; it has its own turns, in every place
        CHECK(plan("8", {"ryu", "ken"}).songs == SongList({{4, 4, 0}, {2, 9, 1}}) && plan("8", {"ryu"}).turns == "theme ryu" && plan("8", {"ryu"}).order == Order::kInOrder);
        CHECK(plan("0", {"ryu"}).turns == plan("8", {"ryu"}).turns && plan("san-francisco", {"ryu"}).songs.size() == 2);
        CHECK(same(plan("8", {"ken", "alex"}), PlanOf(all, library, choice, use, "8")) && plan("8", {"ken"}).songs.size() == 2 && plan("0", {"ken"}).songs.empty() && same(plan("8", {}), PlanOf(all, library, choice, use, "8")));
        // Both have one: mine. Only theirs has one: theirs
        CHECK(plan("0", {"ryu", "necro"}).turns == "theme ryu" && plan("0", {"necro", "ryu"}).turns == "theme necro" && plan("0", {"ken", "necro"}).songs == SongList({{2, 0, 0}}));
        // A playlist as a theme goes on where the stages with it are; "never" counts in a shuffle, and not for a song that's alone
        CHECK(plan("0", {"chun-li"}).turns == PlanOf(all, library, choice, use, "5").turns && plan("0", {"chun-li"}).songs == SongList({{2, 9, 1}, {4, 13, 0}}));
        CHECK(plan("0", {"ryu"}).songs.size() == 2);
        // Its songs aren't there now (a pack that's away, a playlist that's gone): the next fighter's, or the place's
        CHECK(plan("0", {"q", "ryu"}).turns == "theme ryu" && same(plan("8", {"q"}), plan("8", {})) && same(plan("8", {"yun"}), plan("8", {})) && plan("0", {"yun", "necro"}).turns == "theme necro");
        // A place that keeps its own music, and one that's like another
        CHECK(same(plan("3", {"ryu"}), plan("3", {})) && same(plan("ng-hot-spring", {"ryu"}), plan("ng-hot-spring", {})) && plan("3s-red-moon", {"ryu"}, 7).turns == "theme ryu");
        CHECK(same(plan("3s-red-moon", {"ken"}, 8), PlanOf(all, library, choice, use, "3s-red-moon", 8)) && plan("3s-red-moon", {"ken"}, 8).songs.size() == 2);
        // Training and the page after a match are places as an old stage is: saved with the choice, with orders, playlists and themes as the others
        CHECK(ToText(choice) == "8=1:0,2:0 training=2:9 win-screen=1:0" && plan(kTrainingMusic, {}).songs == SongList({{2, 9, 0}}) && plan(kTrainingMusic, {"ryu"}).turns == "theme ryu");
        CHECK(plan(kWinMusic, {}).songs == SongList({{1, 0, 0}}) && plan(kWinMusic, {}).turns == kWinMusic);
        // Also by a playlist: it's heard at another time than the stages, and the menu's "next" has to name the song that the page plays
        use.plays[kWinMusic] = use.plays.at("5");
        CHECK(plan(kWinMusic, {}).songs.size() == 2 && plan(kWinMusic, {}).turns == kWinMusic);
        use.plays.erase(kWinMusic);
        use.no_themes.insert(kTrainingMusic);
        CHECK(plan(kTrainingMusic, {"ryu"}).songs == SongList({{2, 9, 0}}));
        // Each theme has its turn once a match, whatever the stage
        Turns turns(3);
        turns.Sync(plan("0", {"ryu"}));
        std::vector<SongRef> heard;
        for (const char* place : {"0", "8", "14"}) turns.Next(plan(place, {"ryu"}).turns), heard.push_back(*turns.Now(plan(place, {"ryu"}).turns));
        CHECK(heard[0] != heard[1] && heard[0] == heard[2]);
    }

    // The fighters' themes in the menu: a tab of the advanced view, with the same pages as a place has. Training and the page after a match: two more places
    {
        MusicPacksSongs with_win = all;
        with_win[kOtherSongs].push_back({"win", 0, 54, 60, 3, 4, 54});
        const std::vector<OldPlace> stages{old[0], old[1], {"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7, {}}};
        const SongList library = Library(with_win);
        const auto group = [](const I& on) { return on.Groups()[size_t(on.InGroup())].name; };
        const auto to = [&](I& on, const char* name) {
            for (int i = 0; i < 40 && !here_is(on, name); ++i) on.Press(P::kDown);
            return here_is(on, name);
        };
        const auto text = [](const I& on) { return ToText(on.Options()); };
        const auto has = [&](const I& on, const char* words) { return text(on).find(words) != std::string::npos; };
        const auto at_row = [](const I& on) { return on.Rows()[size_t(on.RowAt())].ref; };
        const auto plays = [&](const I& on, const char* place, std::vector<std::string> fighters) { return PlanOf(with_win, library, on.Choice(), on.Options(), place, -1, fighters); };

        // The simple view: training has what the stage has, the page after a match its own song, and each can have any other
        I simple(with_win, {}, own, stages);
        press(simple, {P::kLB});
        CHECK(group(simple) == "MENUS" && to(simple, "TRAINING") && simple.Here().Extra() && !simple.Here().Stage() && simple.InUse(simple.Here()).empty() && !simple.Changed(simple.Here()));
        CHECK(simple.Here().about == "Instead of the stage's music, in Training." && press(simple, {P::kLeft, P::kRight, P::kY, P::kX, P::kLT, P::kRT}) == Wish::kNothing && simple.Choice() == none);
        CHECK(press(simple, {P::kA}) == Wish::kNothing && simple.Shown() == I::Page::kSongs);
        const SongRef first = at_row(simple);
        CHECK(press(simple, {P::kA}) == Wish::kUse && simple.Choice().old.at(kTrainingMusic) == SongList{first} && press(simple, {P::kDown, P::kY, P::kB}) == Wish::kStop && simple.Changed(simple.Here()));
        CHECK(simple.InUse(simple.Here()).size() == 2 && simple.CanOrder(simple.Here()) && press(simple, {P::kLT}) == Wish::kSave && simple.Options().orders.at(kTrainingMusic) == Order::kInOrder);
        CHECK(ToText(simple.Choice()).starts_with("training=") && plays(simple, kTrainingMusic, {}).songs.size() == 2 && plays(simple, kTrainingMusic, {}).order == Order::kInOrder);
        CHECK(press(simple, {P::kY}) == Wish::kNothing && simple.Asking() && press(simple, {P::kY}) == Wish::kSave && simple.Choice() == none && simple.Options().orders.empty());
        CHECK(to(simple, "WIN SCREEN") && simple.Here().about == "The page after a match." && simple.InUse(simple.Here()) == SongList({{kOtherSongs, 54, 0}}) && !simple.Changed(simple.Here()));
        CHECK(press(simple, {P::kA}) == Wish::kNothing && at_row(simple) == SongRef(kOtherSongs, 54, 0) && press(simple, {P::kA}) == Wish::kUse && simple.Choice() == none);  // its normal one is no choice
        CHECK(press(simple, {P::kDown, P::kA, P::kB}) == Wish::kStop && simple.Choice().old.contains(kWinMusic) && simple.Changed(simple.Here()) && plays(simple, kWinMusic, {}).songs.size() == 1);
        CHECK(press(simple, {P::kX}) == Wish::kPlay && press(simple, {P::kY}) == Wish::kSave && simple.Choice() == none);
        CHECK(I(all, {}, own).Groups()[2].entries[3].normal == std::nullopt);  // without the game's file for it

        // The advanced view has the fighters, by the game's numbers
        I themes(with_win, {}, own, stages, *MusicOptionsFrom("music-options list.1=MIX/4:4,2:9:1,4:13"));
        CHECK(press(themes, {P::kBack}) == Wish::kSave && themes.Tabs().size() == 5 && press(themes, {P::kRB, P::kRB, P::kRB}) == Wish::kNothing && group(themes) == "CHARACTERS");
        const auto& fighters = themes.Groups()[3].entries;
        for (size_t i = 0; i < fighters.size(); ++i) CHECK(fighters[i].Theme() && fighters[i].fighter == FighterKey(int(i)) && !fighters[i].Stage() && themes.RowsOf(fighters[i]).empty() && themes.InUse(fighters[i]).empty());
        CHECK(fighters[0].name == std::string("GILL") && fighters[15].name == std::string("CHUN-LI") && fighters[19].name == std::string("REMY") && themes.WithTheme().empty());
        // 20 rows: the cursor is always among those that are seen
        for (int i = 0; i < 20; ++i) {
            CHECK(themes.At() == i && themes.At() >= themes.First() && themes.At() < themes.First() + themes.Seen());
            press(themes, {P::kDown});
        }
        CHECK(themes.At() == 0 && to(themes, "RYU") && press(themes, {P::kX, P::kY, P::kLT, P::kRT, P::kRight, P::kLeft}) == Wish::kNothing && !themes.InRows() && themes.Shown() == I::Page::kPlaces);
        // A: the songs at once. One, then another with it, and an order: never any song
        CHECK(press(themes, {P::kA}) == Wish::kNothing && themes.Shown() == I::Page::kSongs && !themes.InRows());
        const SongRef one = at_row(themes);
        CHECK(press(themes, {P::kA}) == Wish::kUse && themes.Options().themes.at("ryu").songs == SongList{one} && themes.Playing() == one && themes.Changed(themes.Here()) && themes.Choice() == none);
        CHECK(press(themes, {P::kDown, P::kY}) == Wish::kSave && themes.Options().themes.at("ryu").songs.size() == 2 && press(themes, {P::kB}) == Wish::kStop && themes.Shown() == I::Page::kPlaces);
        CHECK(themes.WithTheme().size() == 1 && themes.WithTheme()[0]->name == "RYU" && plays(themes, "0", {"ryu"}).turns == "theme ryu" && plays(themes, "0", {"ryu"}).songs.size() == 2);
        CHECK(press(themes, {P::kLT}) == Wish::kSave && themes.OrderHere(themes.Here()) == Order::kInOrder && has(themes, "theme-order.ryu=in-order") && plays(themes, "0", {"ryu"}).order == Order::kInOrder);
        CHECK(press(themes, {P::kLT}) == Wish::kSave && themes.OrderHere(themes.Here()) == Order::kRepeatOne && press(themes, {P::kLT}) == Wish::kSave && themes.OrderHere(themes.Here()) == Order::kShuffle && !has(themes, "theme-order"));
        CHECK(press(themes, {P::kX}) == Wish::kPlay && themes.Playing() == one && press(themes, {P::kX}) == Wish::kStop && !themes.Playing());
        // Y takes it away: several songs only after a question, and anything else is a no
        CHECK(press(themes, {P::kY}) == Wish::kNothing && themes.Asking() && press(themes, {P::kLT}) == Wish::kSave && press(themes, {P::kY}) == Wish::kNothing && themes.Options().themes.at("ryu").songs.size() == 2);
        // Copying: to other fighters, and to places; the order goes with it
        CHECK(press(themes, {P::kUp, P::kRT}) == Wish::kNothing && themes.Shown() == I::Page::kPlaces && to(themes, "RYU") && press(themes, {P::kRT}) == Wish::kNothing && themes.Shown() == I::Page::kCopy);
        CHECK(themes.CopyGroup() == 3 && themes.Targets().size() == 19 && themes.Targets()[0]->name == "GILL" && themes.Targets()[2]->name == "YUN");
        press(themes, {P::kA, P::kRB});
        CHECK(themes.CopyGroup() == 4 && themes.Targets().size() == 4 && press(themes, {P::kDown, P::kDown, P::kA, P::kRT}) == Wish::kNothing && themes.Ticks() == 2 && themes.Asking());
        CHECK(press(themes, {P::kRT}) == Wish::kSave && themes.Options().themes.at("gill") == themes.Options().themes.at("ryu") && themes.Options().themes.at("gill").order == Order::kInOrder);
        CHECK(themes.Choice().old.at(kTrainingMusic) == themes.Options().themes.at("ryu").songs && themes.Options().orders.at(kTrainingMusic) == Order::kInOrder && here_is(themes, "RYU"));
        CHECK(press(themes, {P::kY, P::kY}) == Wish::kSave && !themes.Changed(themes.Here()) && !themes.Options().themes.contains("ryu") && themes.WithTheme().size() == 1 && !has(themes, "theme-order.ryu"));

        // A playlist as a theme, from the same tab as for a place; taken off again; and one made while picking is the theme at once
        CHECK(to(themes, "KEN") && press(themes, {P::kA, P::kRB, P::kRB}) == Wish::kNothing && themes.AtTab() == I::kPlaylists && themes.ListHere() == "1");
        CHECK(press(themes, {P::kA}) == Wish::kSave && themes.ListOf(themes.Here()) == "1" && has(themes, "theme.ken=list:1") && themes.InUse(themes.Here()).size() == 3 && press(themes, {P::kA}) == Wish::kNothing);
        CHECK(themes.UsedIn("1").size() == 1 && themes.UsedIn("1")[0]->name == "KEN" && plays(themes, "0", {"ken"}).turns == "list 1 shuffle");
        CHECK(press(themes, {P::kY}) == Wish::kSave && !themes.Options().themes.contains("ken") && press(themes, {P::kA}) == Wish::kSave && press(themes, {P::kB}) == Wish::kNothing);
        CHECK(press(themes, {P::kLT}) == Wish::kSave && themes.Options().themes.at("ken").order == Order::kInOrder && has(themes, "theme-order.ken=in-order"));
        // A new name: it stays his. Songs taken out: it stays, and when none is left the stage's music plays. Deleted: the theme goes with it
        CHECK(press(themes, {P::kStart, P::kA}) == Wish::kNothing && themes.Shown() == I::Page::kLists && themes.ListHere() == "1" && press(themes, {P::kStart, P::kDown, P::kA}) == Wish::kNothing && themes.Shown() == I::Page::kNaming);
        CHECK(press(themes, {P::kX, P::kX, P::kX, P::kA, P::kStart}) == Wish::kSave && themes.ListName("1") == "A" && themes.ListOf(themes.Here()) == "1" && themes.InUse(themes.Here()).size() == 3);
        CHECK(press(themes, {P::kA, P::kY}) == Wish::kSave && themes.InUse(themes.Here()).size() == 2 && plays(themes, "0", {"ken"}).songs.size() == 2);
        CHECK(press(themes, {P::kY, P::kY}) == Wish::kSave && themes.InUse(themes.Here()).empty() && themes.Changed(themes.Here()) && has(themes, "theme.ken=list:1") && themes.WithTheme().size() == 1);
        CHECK(plays(themes, "0", {"ken"}).turns == "0" && plays(themes, "0", {"ken", "gill"}).turns == "theme gill" && MusicOptionsFrom(text(themes)) == themes.Options());
        CHECK(press(themes, {P::kB, P::kStart, P::kUp, P::kA}) == Wish::kNothing && themes.Asking() && press(themes, {P::kA}) == Wish::kSave && themes.Options().playlists.empty() && !themes.Options().themes.contains("ken"));
        // "Use it on stages": the fighters are there too
        I use(with_win, {}, own, stages, *MusicOptionsFrom("music-options view=advanced list.1=MIX/4:4,2:9:1,4:13 theme.unknown=list:1"));
        CHECK(press(use, {P::kStart, P::kA, P::kStart, P::kA}) == Wish::kNothing && use.Shown() == I::Page::kCopy && use.CopyList() == "1" && press(use, {P::kRB, P::kRB, P::kRB}) == Wish::kNothing && use.CopyGroup() == 3);
        CHECK(use.Targets().size() == 20 && press(use, {P::kA, P::kUp, P::kA, P::kRT, P::kRT}) == Wish::kSave && use.Options().themes.at("gill").list == "1" && use.Options().themes.at("remy").list == "1");
        // Deleting takes it off fighters that the menu doesn't know as well
        CHECK(use.Shown() == I::Page::kLists && press(use, {P::kStart, P::kUp, P::kA, P::kA}) == Wish::kSave && use.Options().themes.empty());
        // In the simple view the same page has no fighters
        I plain(with_win, {}, own, stages, *MusicOptionsFrom("music-options list.1=MIX/4:4,2:9:1,4:13"));
        CHECK(press(plain, {P::kStart, P::kA, P::kStart, P::kA}) == Wish::kNothing && plain.Shown() == I::Page::kCopy && plain.Tabs() == std::vector<int>({0, 1, 2, 4}));
        for (int i = 0; i < 8; ++i) CHECK(press(plain, {P::kRB}) == Wish::kNothing && plain.CopyGroup() != 3);

        // Songs of a pack that's away: the theme keeps them, and plays the others; with none left it's as if there was no theme
        MusicPacksSongs away = with_win;
        away.erase(2);
        I gone(away, {}, own, stages, *MusicOptionsFrom("music-options view=advanced theme.oro=2:9:1,4:4 theme.sean=2:9:2 theme-order.oro=in-order"));
        press(gone, {P::kRB, P::kRB, P::kRB});
        CHECK(group(gone) == "CHARACTERS" && to(gone, "ORO") && gone.InUse(gone.Here()) == SongList({{4, 4, 0}}) && !gone.CanOrder(gone.Here()) && press(gone, {P::kLT}) == Wish::kNothing);
        CHECK(to(gone, "SEAN") && gone.Changed(gone.Here()) && gone.InUse(gone.Here()).empty() && gone.WithTheme().size() == 1 && gone.WithTheme()[0]->name == "ORO" && press(gone, {P::kX}) == Wish::kNothing);
        CHECK(press(gone, {P::kA, P::kY}) == Wish::kSave && gone.Options().themes.at("sean").songs.size() == 2 && gone.Options().themes.at("sean").songs[1] == SongRef(2, 9, 2) && gone.InUse(gone.Here()).size() == 1);
        CHECK(has(gone, "theme.oro=2:9:1,4:4") && has(gone, "theme-order.oro=in-order") && press(gone, {P::kB, P::kY, P::kY}) == Wish::kSave && !gone.Options().themes.contains("sean"));

        // CHARACTER THEMES HERE, on every stage and nowhere else: on, unless it's Q's
        I rows(with_win, {}, own, stages, *MusicOptionsFrom("music-options view=advanced theme.ryu=4:4"));
        using Rows = std::vector<I::Row>;
        CHECK(to(rows, "JAPAN SUZAKU") && rows.Here().Stage() && rows.RowsOf(rows.Here()) == Rows({I::kMusicRow, I::kOrderRow, I::kThemesRow}) && rows.ThemesHere(rows.Here()) == I::Themes::kOn && rows.ThemesAsUsual(rows.Here()));
        CHECK(rows.ThemeFirst(rows.Here()) && press(rows, {P::kRight, P::kDown, P::kDown}) == Wish::kNothing && rows.InRows() && rows.AtRow() == I::kThemesRow && press(rows, {P::kA}) == Wish::kSave);
        CHECK(rows.ThemesHere(rows.Here()) == I::Themes::kOff && has(rows, "theme-off.4=1") && !rows.ThemesAsUsual(rows.Here()) && !rows.ThemeFirst(rows.Here()) && plays(rows, "4", {"ryu"}).turns == "4" && plays(rows, "5", {"ryu"}).turns == "theme ryu");
        CHECK(rows.WithoutThemes().size() == 2 && rows.WithoutThemes()[0]->name == "JAPAN SUZAKU" && rows.WithoutThemes()[1]->name == "Q" && !rows.Changed(rows.Here()));
        CHECK(press(rows, {P::kLeft}) == Wish::kSave && rows.InRows() && !has(rows, "theme-off") && press(rows, {P::kRight}) == Wish::kSave && has(rows, "theme-off.4=1") && rows.Press(P::kRight, P::kRight) == Wish::kNothing);
        // Down from the last row is the first again; Y puts the place back as it was, this as well
        CHECK(press(rows, {P::kDown}) == Wish::kNothing && rows.AtRow() == I::kMusicRow && press(rows, {P::kUp}) == Wish::kNothing && rows.AtRow() == I::kThemesRow && press(rows, {P::kY}) == Wish::kSave && rows.Options().no_themes.empty());
        CHECK(press(rows, {P::kY}) == Wish::kNothing && press(rows, {P::kB}) == Wish::kNothing && !rows.InRows());
        // Q keeps his own song until it's turned on there
        CHECK(to(rows, "Q") && rows.ThemesHere(rows.Here()) == I::Themes::kOff && rows.ThemesAsUsual(rows.Here()) && !rows.ThemeFirst(rows.Here()) && plays(rows, "13", {"ryu"}).turns == "13");
        CHECK(press(rows, {P::kRight, P::kUp, P::kA}) == Wish::kSave && rows.ThemesHere(rows.Here()) == I::Themes::kOn && has(rows, "theme-on.13=1") && rows.ThemeFirst(rows.Here()) && plays(rows, "13", {"ryu"}).turns == "theme ryu");
        CHECK(MusicOptionsFrom(text(rows)) == rows.Options() && press(rows, {P::kA}) == Wish::kSave && !has(rows, "theme-on") && !has(rows, "theme-off") && press(rows, {P::kB}) == Wish::kNothing);
        // The old stages and the red moon have it, the menus don't
        press(rows, {P::kRB});
        CHECK(rows.Here().old == "san-francisco" && rows.Here().Stage() && press(rows, {P::kRight, P::kUp, P::kRight}) == Wish::kSave && has(rows, "theme-off.san-francisco=1") && press(rows, {P::kB, P::kRB, P::kRB, P::kRB}) == Wish::kNothing);
        CHECK(group(rows) == "MENUS" && rows.RowsOf(rows.Here()) == Rows({I::kMusicRow, I::kOrderRow}) && !rows.ThemeFirst(rows.Here()) && to(rows, "TRAINING") && rows.RowsOf(rows.Here()).size() == 2);
        CHECK(press(rows, {P::kRight, P::kDown, P::kDown}) == Wish::kNothing && rows.AtRow() == I::kMusicRow && press(rows, {P::kB, P::kRB}) == Wish::kNothing && here_is(rows, "EVERYTHING"));
        // Everything: all stages at once, the old ones too. Q's is left alone by "on", and doesn't make it "mixed"
        CHECK(rows.RowsOf(rows.Here()) == Rows({I::kMusicRow, I::kThemesRow}) && rows.ThemesHere(rows.Here()) == I::Themes::kMixed && rows.Changed(rows.Here()));
        CHECK(press(rows, {P::kRight}) == Wish::kNothing && rows.InRows() && press(rows, {P::kA}) == Wish::kNothing && rows.Shown() == I::Page::kSets && press(rows, {P::kB, P::kDown, P::kA}) == Wish::kSave);
        CHECK(rows.ThemesHere(rows.Here()) == I::Themes::kOn && rows.Options().no_themes.empty() && !rows.Changed(rows.Here()) && press(rows, {P::kRight}) == Wish::kSave && rows.ThemesHere(rows.Here()) == I::Themes::kOff);
        CHECK(rows.Options().no_themes.size() == 18 && !rows.Options().no_themes.contains("13") && !rows.Options().no_themes.contains("16") && !rows.Options().no_themes.contains("training") && rows.WithoutThemes().size() == 19);
        CHECK(MusicOptionsFrom(text(rows)) == rows.Options() && press(rows, {P::kB, P::kDown}) == Wish::kNothing && here_is(rows, "AMERICA") && rows.ThemesHere(rows.Here()) == I::Themes::kOff);
        CHECK(press(rows, {P::kRight, P::kUp, P::kA, P::kB, P::kUp}) == Wish::kNothing && rows.ThemesHere(rows.Here()) == I::Themes::kMixed && press(rows, {P::kRight, P::kDown, P::kA}) == Wish::kSave && rows.Options().no_themes.empty());
        // All back to normal: asked first, and the fighters keep their themes
        CHECK(press(rows, {P::kA, P::kY}) == Wish::kNothing && rows.Asking() && !rows.Options().no_themes.empty() && press(rows, {P::kY}) == Wish::kSave && rows.Options().no_themes.empty() && rows.Options().themes.size() == 1);
        // Back to the simple view from the fighters: the first group
        CHECK(press(rows, {P::kB, P::kLB, P::kLB}) == Wish::kNothing && group(rows) == "CHARACTERS" && press(rows, {P::kDown, P::kDown, P::kBack}) == Wish::kSave && rows.InGroup() == 0 && rows.At() == 0 && !rows.Advanced());
        // What the simple view says isn't all then: only where a theme counts
        CHECK(to(rows, "CHINA") && rows.ThemeFirst(rows.Here()) && to(rows, "Q") && !rows.ThemeFirst(rows.Here()) && !I(with_win, {}, own, stages).ThemeFirst(rows.Here()));
        // Where only RANDOM is copied there are no fighters to copy it to
        I random_only(with_win, {}, own, stages, *MusicOptionsFrom("music-options view=advanced order.0=random"));
        CHECK(to(random_only, "AMERICA") && press(random_only, {P::kRT}) == Wish::kNothing && random_only.Shown() == I::Page::kCopy && random_only.OnlyOrder() && random_only.Tabs() == std::vector<int>({0, 1, 2, 4}));
        // A place's songs go to a fighter as they are, and RANDOM with songs as SHUFFLE
        I to_fighter(with_win, MusicChoiceFrom("0=1,2:9"), own, stages, *MusicOptionsFrom("music-options view=advanced order.0=random"));
        CHECK(to(to_fighter, "AMERICA") && press(to_fighter, {P::kRT, P::kRB, P::kRB, P::kRB, P::kA, P::kRT, P::kRT}) == Wish::kSave && to_fighter.Options().themes.at("gill").songs == SongList({{1, 0, 0}, {2, 9, 0}}));
        CHECK(to_fighter.Options().themes.at("gill").order == Order::kShuffle && MusicOptionsFrom(text(to_fighter)) == to_fighter.Options());

        // A file from before reads as it did, and is written as it was
        const std::string before_this = "music-options view=advanced sort=place order.4=in-order favourites=4:4 never=2:9:1 list.1=RYU_MIX/4:4,2:9:1 use.4=1 theme.ryu=4:4 theme-off.14=1";
        const auto before_read = MusicOptionsFrom(before_this);
        CHECK(before_read && ToText(*before_read) == before_this && before_read->with_themes.empty() && ThemesOn(*before_read, "4") && !ThemesOn(*before_read, "14") && !ThemesOn(*before_read, "13"));
        const auto with_q = MusicOptionsFrom(before_this + " theme-on.13=1 theme-on.5=1 theme-on.14=1 theme-on.13=0 theme-on.=1");
        CHECK(with_q && ToText(*with_q) == before_this + " theme-on.13=1" && ThemesOn(*with_q, "13") && !ThemesOn(*with_q, "14"));
        // One song has no order
        CHECK(ToText(*MusicOptionsFrom("music-options theme.ryu=4:4 theme-order.ryu=in-order theme.ken=4:4,4:5 theme-order.ken=repeat-one")) == "music-options view=simple sort=name theme.ken=4:4,4:5 theme-order.ken=repeat-one theme.ryu=4:4");
    }

    // Playlists
    {
        const std::string text = "music-options view=simple sort=name order.4=in-order list.1=RYU_MIX/4:4,2:9:1,3:13 list.7=EMPTY_ONE/ use.4=1 use.ng-hot-spring=arcade";
        const auto read = MusicOptionsFrom(text);
        CHECK(read && ToText(*read) == text && read->playlists.size() == 2 && read->playlists[0].name == "RYU MIX" && read->playlists[0].songs.size() == 3);
        // What can't be: a list twice, one that isn't there, letters that a name can't have, too many letters
        const auto odd = MusicOptionsFrom("music-options list.1=ryu_mix__/4:4,4:4 list.1=TWICE/ list.x=NO/1:0 list.2=/9:9 list.3=A=B/C/1:0 list.4=ABCDEFGHIJKLMNOPQRSTU list.5 use.0=9 use.1=1 use.2=bosses use.A=1");
        CHECK(odd && ToText(*odd) == "music-options view=simple sort=name list.1=RYU_MIX/4:4 list.2=PLAYLIST/ list.3=AB/ list.4=ABCDEFGHIJKLMNOPQRST/ use.1=1 use.2=bosses" || (std::printf("%s\n", ToText(*odd).c_str()), false));
        CHECK(NameFrom("  my  song's mix!! _/=") == "MY SONG'S MIX!!" && NameFrom("==").empty());

        // The place plays its songs, the stages with it share the turns, and the menus have their own
        const SongList library = Library(all);
        MusicOptions use = *MusicOptionsFrom("music-options list.1=MIX/4:4,2:9:1,4:13 use.4=1 use.5=1 use.16=1 use.3s-red-moon=1 order.6=in-order use.6=1 use.8=7 use.9=favourites");
        const auto plan = [&](const char* place, int like = -1) { return PlanOf(all, library, MusicChoiceFrom("8=1:0,2:0"), use, place, like); };
        CHECK(plan("4").songs == SongList({{4, 4, 0}, {2, 9, 1}, {4, 13, 0}}) && plan("4").turns == plan("5").turns && plan("3s-red-moon", 7).turns == plan("4").turns);
        CHECK(plan("16").turns == "16" && plan("6").turns != plan("4").turns && plan("6").order == Order::kInOrder && plan("9").songs.empty() && plan("9").turns == "9");
        CHECK(plan("8").songs.size() == 2);  // a playlist that isn't there doesn't count
        Turns turns(5);
        turns.Sync(plan("4")), turns.Sync(plan("5"));
        std::set<std::string> heard;
        for (const char* place : {"4", "5", "4"}) turns.Next(plan(place).turns), heard.insert(SongLabel(all, *turns.Now(plan(place).turns)));
        CHECK(heard.size() == 3);  // three matches on two stages: each song once
        use.never = {{2, 9, 1}};
        CHECK(plan("4").songs.size() == 2 && plan("6").songs.size() == 3);
        use.orders["4"] = Order::kRandom;
        CHECK(plan("4").songs.size() == library.size() - 1 && plan("4").turns == "4");
        MusicChoice choice;
        UseSet(all, 1, choice, use);
        CHECK(use.plays.contains("4") && !use.plays.contains("16") && !use.plays.contains("9"));  // only where the set has a song
        // The ready-made ones: only what's there, and each song of two by itself
        CHECK(PlaylistSongs(library, {}, "arcade").empty() && PlaylistSongs(library, {}, "three-games").size() == 8 && PlaylistSongs(library, {}, "bosses").empty() && PlaylistSongs(library, {}, "nothing").empty());
        const SongList some{{1, 15, 0}, {2, 7, 0}, {3, 7, 0}, {3, 13, 0}, {3, 16, 0}, {4, 15, 0}, {kOtherSongs, 60, 0}};
        CHECK(PlaylistSongs(some, {}, "hidden") == SongList({{kOtherSongs, 60, 0}}) && PlaylistSongs(some, {}, "bosses").size() == 4 && PlaylistSongs(some, {}, "arcade").size() == 2);
        CHECK(PlaylistName({}, "bosses") == "BOSSES" && PlaylistName({}, "1").empty());

        // The first one: a name, then its songs
        I lists(all, MusicChoiceFrom("0=1,2:9 1=2:9"), own, old);
        CHECK(press(lists, {P::kDown, P::kStart, P::kA}) == Wish::kNothing && lists.Shown() == I::Page::kLists && lists.ListHere().empty() && press(lists, {P::kStart, P::kX, P::kRight}) == Wish::kNothing && lists.DoAt() < 0 && !lists.InSongs());
        CHECK(press(lists, {P::kA}) == Wish::kNothing && lists.Shown() == I::Page::kNaming && !lists.Renaming() && lists.Suggested() == "PLAYLIST 1");
        press(lists, {P::kY, P::kA, P::kDown, P::kRight, P::kA, P::kY, P::kY, P::kUp, P::kA, P::kX, P::kLeft, P::kUp, P::kLeft, P::kA});  // no space at the start, and no two
        CHECK(lists.Typed() == "AL ." && press(lists, {P::kX, P::kX}) == Wish::kNothing && lists.Options().playlists.empty() && press(lists, {P::kStart}) == Wish::kSave);
        CHECK(lists.Shown() == I::Page::kLists && lists.InSongs() && lists.ListHere() == "1" && lists.ListName("1") == "AL" && ToText(lists.Options()) == "music-options view=simple sort=name list.1=AL/");
        CHECK(press(lists, {P::kY, P::kLT, P::kRT, P::kA}) == Wish::kNothing && lists.Shown() == I::Page::kSongs && lists.Picking() == "1" && lists.AtTab() == I::kAll);
        CHECK(to(lists, {kArranged, 7, 0}) && press(lists, {P::kA}) == Wish::kSave && to(lists, {2, 9, 1}) && press(lists, {P::kY}) == Wish::kSave && to(lists, {1, 0, 0}) && press(lists, {P::kA, P::kA, P::kA}) == Wish::kSave);
        CHECK(lists.SongsIn("1") == SongList({{4, 7, 0}, {2, 9, 1}, {1, 0, 0}}) && ToText(lists.Choice()) == "0=1,2:9 1=2:9" && lists.ListsWith({1, 0, 0}) == "AL");
        for (int i = 0; i < I::kTabs; ++i) {
            press(lists, {P::kRB});
            CHECK(lists.AtTab() != I::kPlaylists);
        }
        // Up, down, out of it
        CHECK(press(lists, {P::kB}) == Wish::kNothing && lists.Shown() == I::Page::kLists && lists.InSongs() && lists.Picking().empty() && press(lists, {P::kUp, P::kLT}) != Wish::kNothing);
        CHECK(lists.SongsIn("1") == SongList({{2, 9, 1}, {4, 7, 0}, {1, 0, 0}}) || lists.SongsIn("1") == SongList({{4, 7, 0}, {1, 0, 0}, {2, 9, 1}}) || lists.SongAt() == 0);
        while (lists.SongAt()) press(lists, {P::kUp});
        const SongRef first = lists.SongsIn("1")[0];
        CHECK(press(lists, {P::kLT}) == Wish::kNothing && press(lists, {P::kRT, P::kRT}) == Wish::kSave && lists.SongAt() == 2 && lists.SongsIn("1")[2] == first && press(lists, {P::kRT}) == Wish::kNothing);
        CHECK(press(lists, {P::kX}) == Wish::kPlay && lists.Playing() == first && press(lists, {P::kY}) == Wish::kSave && lists.SongsIn("1").size() == 2 && press(lists, {P::kB}) == Wish::kStop && !lists.InSongs());

        // Used in a place: the player's songs there only go after a question, and a new playlist of them loses nothing
        CHECK(press(lists, {P::kB, P::kB, P::kA, P::kRB, P::kRB}) == Wish::kNothing && lists.AtTab() == I::kPlaylists && lists.ListHere() == "1" && lists.Here().name == "AMERICA");
        CHECK(press(lists, {P::kA}) == Wish::kNothing && lists.Asking() && press(lists, {P::kY}) == Wish::kNothing && !lists.Asking() && press(lists, {P::kDown, P::kA}) == Wish::kNothing && lists.Shown() == I::Page::kNaming);
        CHECK(press(lists, {P::kStart}) == Wish::kSave && lists.Shown() == I::Page::kSongs && lists.ListOf(lists.Here()) == "2" && ToText(lists.Choice()) == "1=2:9" && lists.SongsIn("2") == SongList({{1, 0, 0}, {2, 9, 0}}) && lists.ListName("2") == "PLAYLIST 1");
        CHECK(lists.InUse(lists.Here()).size() == 2 && lists.Changed(lists.Here()) && press(lists, {P::kUp, P::kA}) == Wish::kSave && lists.ListOf(lists.Here()) == "1" && press(lists, {P::kA}) == Wish::kNothing);
        // Its songs changed from the place: a question, and then the place has its own and the playlist is as it was
        const auto kept = lists.Options().playlists;
        CHECK(press(lists, {P::kLB, P::kLB}) == Wish::kNothing && to(lists, {kArranged, 12, 0}) && press(lists, {P::kY}) == Wish::kNothing && lists.AskedWith() == P::kY && press(lists, {P::kY}) == Wish::kSave);
        CHECK(lists.ListOf(lists.Here()).empty() && lists.InUse(lists.Here()).size() == 3 && lists.Options().playlists == kept);
        // The question answered: the playlist takes the place of the three songs
        press(lists, {P::kRB, P::kRB});
        while (lists.ListHere() != "1") press(lists, {P::kDown});
        CHECK(press(lists, {P::kA}) == Wish::kNothing && lists.Asking() && press(lists, {P::kA}) == Wish::kSave && lists.ListOf(lists.Here()) == "1" && ToText(lists.Choice()) == "1=2:9");
        CHECK(press(lists, {P::kY}) == Wish::kSave && press(lists, {P::kLB, P::kLB, P::kStart}) == Wish::kNothing && lists.Choice().places[0].empty());  // START does nothing among the songs
        // Y asked, then A: no answer
        press(lists, {P::kB, P::kA, P::kRB, P::kRB, P::kA});
        CHECK(lists.ListOf(lists.Here()) == "1" && press(lists, {P::kLB, P::kLB, P::kY}) == Wish::kNothing && lists.Asking() && press(lists, {P::kA}) == Wish::kUse && lists.ListOf(lists.Here()).empty());
        // Left and right ask as well
        press(lists, {P::kRB, P::kRB, P::kA, P::kB});
        CHECK(lists.ListOf(lists.Here()) == "1" && press(lists, {P::kRight}) == Wish::kNothing && lists.Replacing() && press(lists, {P::kRight}) == Wish::kUse && lists.ListOf(lists.Here()).empty() && lists.Options().playlists == kept);

        // START: into places, name, copy, delete
        press(lists, {P::kStart, P::kA});
        CHECK(lists.ListHere() == "1" && press(lists, {P::kStart, P::kA}) == Wish::kNothing && lists.Shown() == I::Page::kCopy && lists.CopyList() == "1" && lists.Targets().size() == 16);
        CHECK(press(lists, {P::kX, P::kRT}) == Wish::kNothing && lists.Asking() && press(lists, {P::kRT}) == Wish::kSave && lists.Shown() == I::Page::kLists && lists.UsedIn("1").size() == 16 && lists.Options().plays.size() == 16 && lists.Choice() == none);
        CHECK(press(lists, {P::kStart, P::kDown, P::kA}) == Wish::kNothing && lists.Renaming() && lists.Typed() == "AL" && press(lists, {P::kA, P::kStart}) == Wish::kSave && lists.ListName("1") == "ALA" && lists.UsedIn("1").size() == 16);
        CHECK(press(lists, {P::kStart, P::kDown, P::kDown, P::kA}) == Wish::kNothing && !lists.Renaming() && lists.Typed() == "ALA 2" && press(lists, {P::kStart}) == Wish::kSave && lists.ListHere() == "3" && lists.SongsIn("3") == lists.SongsIn("1") && lists.UsedIn("3").empty());
        CHECK(press(lists, {P::kStart, P::kDown, P::kA, P::kX, P::kX, P::kStart}) == Wish::kNothing && lists.Taken() && lists.Shown() == I::Page::kNaming && press(lists, {P::kB}) == Wish::kNothing && lists.ListName("3") == "ALA 2");
        press(lists, {P::kLeft, P::kUp, P::kUp});
        CHECK(lists.ListHere() == "1" && press(lists, {P::kStart, P::kUp, P::kA}) == Wish::kNothing && lists.Asking() && press(lists, {P::kB}) == Wish::kNothing && !lists.Asking() && lists.DoAt() == 3 && lists.Yours("1"));
        CHECK(press(lists, {P::kA, P::kA}) == Wish::kSave && !lists.Yours("1") && lists.Options().plays.empty() && lists.Options().playlists.size() == 2 && lists.Choice() == none && !lists.Changed(lists.Here()));
        // The number of one that's gone never comes again: a setup may still have the old one in mind. A ready-made one can only be used and copied.
        while (lists.ListHere() != "three-games") press(lists, {P::kDown});
        const size_t hidden = lists.SongsIn("three-games").size();
        CHECK(lists.Doings().size() == 2 && press(lists, {P::kA, P::kY, P::kRT}) == Wish::kNothing && lists.InSongs() && press(lists, {P::kStart, P::kDown, P::kA, P::kStart}) == Wish::kSave && lists.ListHere() == "4" && lists.ListName("4") == "ALL THREE GAMES 2" && lists.SongsIn("4").size() == hidden);
        // Back where it was opened
        CHECK(press(lists, {P::kB, P::kB, P::kB}) == Wish::kNothing && lists.Shown() == I::Page::kPlaces && press(lists, {P::kA, P::kRB, P::kRB, P::kStart}) == Wish::kNothing && lists.Shown() == I::Page::kLists);
        press(lists, {P::kA, P::kUp, P::kA});
        CHECK(lists.Shown() == I::Page::kSongs && !lists.Picking().empty() && press(lists, {P::kB, P::kB, P::kB}) == Wish::kNothing && lists.Shown() == I::Page::kSongs && lists.AtTab() == I::kPlaylists && lists.Picking().empty());

        // Copying a place's music takes its playlist along. A set for everything asks first.
        I along(all, {}, own, old, *MusicOptionsFrom("music-options view=advanced order.0=in-order list.1=MIX/4:4,2:9:1 use.0=1"));
        press(along, {P::kDown, P::kRT, P::kA});
        CHECK(press(along, {P::kRT, P::kRT}) == Wish::kSave && along.Options().plays.at("1") == "1" && along.Options().orders.at("1") == Order::kInOrder && along.SetInUse() == -1);
        CHECK(press(along, {P::kUp, P::kA, P::kUp, P::kUp, P::kA}) == Wish::kNothing && along.Asking() && press(along, {P::kA}) == Wish::kUse && !along.Options().plays.contains("0") && along.Yours("1"));
        CHECK(press(along, {P::kB, P::kY, P::kY}) == Wish::kSave && along.Options().plays.empty() && along.Options().orders.empty() && along.Yours("1"));
        // The order stays with another playlist, and with a new one of the same songs. RANDOM goes.
        I orders(all, MusicChoiceFrom("1=1:0,2:0"), own, old, *MusicOptionsFrom("music-options order.0=in-order order.1=repeat-one order.2=random list.1=MIX/4:4,2:9:1 use.0=1 use.2=1"));
        press(orders, {P::kStart, P::kA, P::kStart, P::kA});
        press(orders, {P::kA, P::kDown, P::kA, P::kDown, P::kA});
        CHECK(orders.Replaced().size() == 2 && press(orders, {P::kRT, P::kRT}) == Wish::kSave && ToText(orders.Options()) == "music-options view=simple sort=name order.0=in-order order.1=repeat-one list.1=MIX/4:4,2:9:1 use.0=1 use.1=1 use.2=1" || (std::printf("%s\n", ToText(orders.Options()).c_str()), false));
        // Any song plays, and a new song is put in: one that was there already stays
        I put(all, MusicChoiceFrom("0=1,2"), own, old, *MusicOptionsFrom("music-options order.0=random"));
        press(put, {P::kDown, P::kA});
        CHECK(to(put, {1, 0, 0}) && press(put, {P::kY}) == Wish::kSave && ToText(put.Choice()) == "0=1,2" && put.Options().orders.empty());
        // IN ORDER goes on where it was when the song just heard is taken out
        {
            Turns going(1);
            SongList five{{1, 0, 0}, {2, 0, 0}, {4, 0, 0}, {4, 1, 0}, {4, 2, 0}};
            going.Sync({"list 1 in-order", five, Order::kInOrder});
            for (int i = 0; i < 3; ++i) going.Next("list 1 in-order");
            CHECK(going.Now("list 1 in-order") == five[2]);
            five.erase(five.begin() + 2);
            going.Sync({"list 1 in-order", five, Order::kInOrder});
            going.Next("list 1 in-order");
            CHECK(going.Now("list 1 in-order") == SongRef(4, 1, 0) || (std::printf("%s\n", SongLabel(all, *going.Now("list 1 in-order")).c_str()), false));
        }
        // The sets' question goes with B
        press(orders, {P::kB, P::kB, P::kA, P::kA});
        CHECK(orders.Shown() == I::Page::kSets && orders.Asking() && press(orders, {P::kB}) == Wish::kNothing && !orders.Asking());
        // The red moon has Akuma's playlist until it has something of its own; an empty one is as if there was none
        const std::vector<OldPlace> moon_too{{"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7, {}}};
        I his(all, {}, own, moon_too, *MusicOptionsFrom("music-options list.1=MIX/4:4,2:9:1 list.2=NONE/ use.7=1 use.4=2"));
        press(his, {P::kUp});
        CHECK(his.InUse(his.Here()).size() == 2 && !his.Changed(his.Here()) && his.ListOf(his.Here()).empty());
        while (his.Here().name != "JAPAN SUZAKU") press(his, {P::kDown});
        CHECK(his.InUse(his.Here()) == SongList({{4, 4, 0}}) && his.Changed(his.Here()) && press(his, {P::kY}) == Wish::kSave && !his.Changed(his.Here()));
        // Songs of a pack that's away stay in it
        I away_too({{kArranged, all[kArranged]}}, {}, own, {}, *MusicOptionsFrom("music-options list.1=MIX/2:9:1,4:4"));
        press(away_too, {P::kStart, P::kA, P::kA, P::kDown, P::kLT});
        CHECK(ToText(away_too.Options()) == "music-options view=simple sort=name list.1=MIX/4:4,2:9:1" && away_too.PlayableIn("1").size() == 1 && press(away_too, {P::kDown, P::kX}) == Wish::kNothing);
        // Thirty are the most
        std::string many = "music-options";
        for (int i = 1; i <= 31; ++i) many += " list." + std::to_string(i) + "=L" + std::to_string(i) + "/";
        I full(all, {}, own, {}, *MusicOptionsFrom(many));
        CHECK(full.Options().playlists.size() == 30 && full.Full() && press(full, {P::kStart, P::kA}) == Wish::kNothing);
        while (!full.ListHere().empty()) press(full, {P::kDown});
        CHECK(press(full, {P::kA}) == Wish::kNothing && full.Shown() == I::Page::kLists && press(full, {P::kUp, P::kStart, P::kDown, P::kDown, P::kA}) == Wish::kNothing && full.Shown() == I::Page::kLists);
    }

    // The songs to pick from: tabs, sorting, letters, favourites and never play
    {
        I pick(all, {}, own, old);
        press(pick, {P::kDown, P::kA});
        CHECK(pick.Rows().size() > 25 && std::ranges::is_sorted(pick.Rows(), {}, &Picked::key) && pick.SortNow() == Sort::kName && !pick.Lengths());
        // The packs' songs by their place in their own game (Oro's is "AMAZON" on the disc), and a place's two together by the place in 3rd Strike
        CHECK(pick.Rows()[0].name == "Amazon" && pick.Rows()[0].from == "Oro" && std::ranges::count(pick.Rows(), "Jazzy NYC '99", &Picked::name) == 2);
        CHECK(std::ranges::any_of(pick.Rows(), [](const Picked& song) { return song.name == "America" && song.from == "Both, one each round"; }));
        const auto letter = [&] { return pick.Rows()[size_t(pick.RowAt())].key[0]; };
        std::string letters;
        while (pick.RowAt()) press(pick, {P::kUp});
        do letters += letter(), press(pick, {P::kRight});
        while (pick.RowAt());
        CHECK(std::set<char>(letters.begin(), letters.end()).size() == letters.size() && std::ranges::is_sorted(letters) && letters.size() > 8);
        press(pick, {P::kLeft});
        CHECK(letter() == letters.back() && pick.Press(P::kLeft, P::kLeft) == Wish::kNothing && letter() == letters[letters.size() - 2]);  // and it may be held
        CHECK(press(pick, {P::kRB}) == Wish::kNothing && pick.AtTab() == I::kFavourites && pick.Rows().empty() && press(pick, {P::kA}) == Wish::kNothing && press(pick, {P::kRight, P::kLT, P::kDown}) == Wish::kNothing);
        press(pick, {P::kRB, P::kRB});
        CHECK(pick.AtTab() == I::kThirdStrike && std::ranges::all_of(pick.Rows(), [](const Picked& song) { return song.ref.set >= kArcade && song.ref.set <= kOnlineEdition; }));
        CHECK(to(pick, {kArranged, 7, 0}) && press(pick, {P::kRT}) == Wish::kSave && pick.Never({kArranged, 7, 0}) && press(pick, {P::kLT}) == Wish::kSave && !pick.Never({kArranged, 7, 0}) && pick.Favourite({kArranged, 7, 0}));
        CHECK(to(pick, {kArranged, 8, 0}) && press(pick, {P::kLT, P::kLB, P::kLB}) == Wish::kNothing && pick.Rows().size() == 2 && ToText(pick.Options()) == "music-options view=simple sort=name favourites=4:7,4:8");
        CHECK(press(pick, {P::kLT}) == Wish::kSave && pick.Rows().size() == 1 && pick.RowAt() == 0 && pick.Choice() == none);
        // By place, and by length once that's known
        press(pick, {P::kLB});
        CHECK(press(pick, {P::kBack}) == Wish::kSave && pick.SortNow() == Sort::kPlace && std::ranges::is_sorted(pick.Rows(), {}, &Picked::place) && press(pick, {P::kBack}) == Wish::kSave && pick.SortNow() == Sort::kName);
        const auto was_on = pick.Rows()[size_t(pick.RowAt())].ref;
        pick.SetLengths({{"G0", 100}, {"G1", 61}, {"TWO9_A", 30}});
        CHECK(pick.Lengths() && pick.Rows()[size_t(pick.RowAt())].ref == was_on && press(pick, {P::kBack, P::kBack}) == Wish::kSave && pick.SortNow() == Sort::kLength);
        CHECK(pick.Rows()[0].ref == SongRef(2, 9, 1) && pick.Rows()[1].seconds == std::vector<int>{61} && pick.Rows().back().seconds.empty());
        CHECK(SongLabel(all, {kArranged, 0, 0}) == "Jazzy NYC '99, Arranged" && SongLabel(all, {2, 9, 2}) == "Amazon (Oro), 2nd Impact" && SongLabel(all, {kOtherSongs, 58, 0}) == "Game Over");
        // A pack's song is called by its place in its own game, as the Double Impact disc's sound test has it, and not by the place in 3rd Strike
        // that the pack's file is named after: Urien's was "Mexico, 2nd Impact" and Gill's "Unknown, New Generation". The numbers stay as they are.
        {
            MusicPacksSongs both{{1, Pack("ONE", {0, 1, 4, 5, 8, 9, 10, 11, 15})}, {2, Pack("TWO", {0, 1, 2, 4, 5, 7, 8, 9, 10, 11, 14, 15})}};
            both[kArranged] = ArrangedSongs(game);
            const auto label = [&](int set, int place, int part = 0) { return SongLabel(both, {uint8_t(set), uint8_t(place), uint8_t(part)}); };
            CHECK(label(1, 0) == "New York (Alex), New Generation" && label(1, 1) == "Moscow (Necro), New Generation" && label(1, 4) == "Tokyo (Ryu, Ken), New Generation");
            CHECK(label(1, 5) == "Kyoto (Ibuki), New Generation" && label(1, 8) == "Nairobi (Elena), New Generation" && label(1, 9, 1) == "New York (Sean), New Generation");
            CHECK(label(1, 9, 2) == "Amazon (Oro), New Generation" && label(1, 10) == "London (Dudley), New Generation" && label(1, 11) == "Hong Kong (Yun, Yang), New Generation");
            CHECK(label(1, 15) == "Mediterranean Sea (Gill), New Generation" && label(1, 9) == "Brazil, New Generation");
            CHECK(label(2, 0, 1) == "New York (Alex), 2nd Impact" && label(2, 0, 2) == "San Francisco (Ken), 2nd Impact" && label(2, 0) == "America, 2nd Impact");
            CHECK(label(2, 1) == "Moscow (Necro), 2nd Impact" && label(2, 2) == "Munich (Hugo), 2nd Impact" && label(2, 4) == "Tokyo (Ryu), 2nd Impact" && label(2, 5) == "Kyoto (Ibuki), 2nd Impact");
            CHECK(label(2, 7) == "Mt. Fuji (Akuma), 2nd Impact" && label(2, 8) == "Nairobi (Elena), 2nd Impact" && label(2, 9, 1) == "Sao Paulo (Sean), 2nd Impact");
            CHECK(label(2, 9, 2) == "Amazon (Oro), 2nd Impact" && label(2, 10) == "London (Dudley), 2nd Impact" && label(2, 11, 1) == "Hong Kong (Yun), 2nd Impact");
            CHECK(label(2, 11, 2) == "Hong Kong (Yang), 2nd Impact" && label(2, 14) == "Egypt (Urien), 2nd Impact" && label(2, 15) == "Hidden Shrine (Gill), 2nd Impact");
            CHECK(label(2, 9) == "Brazil, 2nd Impact" && label(2, 11) == "Hong Kong, 2nd Impact" && label(kArranged, 14) == "Crazy Chili Dog, Arranged" && label(kArranged, 15) == "Psych Out, Arranged");
            // No two songs of one set are called the same, and each row has its fighter beside it.
            for (const int set : {1, 2}) {
                const auto rows = SongRows(both, set);
                CHECK(rows.size() == (set == 1 ? 13u : 20u));  // with the character select's and the main menu's
                for (const SongRow& one : rows) {
                    CHECK(!one.name.empty() && (one.ref.from >= 16 || !one.about.empty()));
                    CHECK(one.name != "UNKNOWN" && one.name != "MEXICO" && one.name != "JAPAN HOUSYU" && one.name != "JAPAN SUZAKU");
                    for (const SongRow& other : rows) CHECK(one.ref == other.ref || SongName(both, one.ref) != SongName(both, other.ref));
                }
            }
            // The place in 3rd Strike still finds them: that's what a saved "14=2" and "ng-beer-fair=2:2" mean.
            CHECK(SongOfFighter(2, "Urien", "") == SongRef(2, 14, 0) && SongOfFighter(2, "", "GERMANY") == SongRef(2, 2, 0) && SongOfFighter(1, "Sean", "") == SongRef(1, 9, 1));
            CHECK(ToText(MusicChoiceFrom("14=2 15=1 ng-beer-fair=2:2 ng-hot-spring=2:0:2")) == "14=2 15=1 ng-beer-fair=2:2 ng-hot-spring=2:0:2");
        }
    }

    // What's made from the Double Impact disc (old_music.h), and the arranged set's second song for the character select
    {
        MusicPacksSongs with = all;
        for (const OldSong& old : OldSongs()) with[kOtherSongs].push_back({OldSongFile(old), old.number == 0x1B ? 1u : 0u, OldSongPlace(old), 127, 1, 1, uint32_t(1000 + OldSongPlace(old))});
        with[kOtherSongs].push_back({"p_se2", 1, 69, 64, 1, 1, 69});
        CHECK(SongRows(all, kOtherSongs).size() == 1 && SongRows(with, kOtherSongs).size() == 42);
        CHECK(SongLabel(with, {kOtherSongs, 120, 0}) == "Ending 1, New Generation" && SongLabel(with, {kOtherSongs, 167, 0}) == "Staff Roll, 2nd Impact");
        CHECK(SongLabel(with, {kOtherSongs, 69, 0}) == "Character Select 2" && SongLabel(with, {kOtherSongs, 58, 0}) == "Game Over");
        CHECK(ShownSet({kOtherSongs, 120, 0}) == kNewGeneration && ShownSet({kOtherSongs, 177, 0}) == kSecondImpact && ShownSet({kOtherSongs, 69, 0}) == kOtherSongs && ShownSet({2, 9, 0}) == 2);
        // Without the files: as a song of a pack that's away
        CHECK(SongLabel(all, {kOtherSongs, 120, 0}) == "Needs the old songs" && SongsOf(all, {kOtherSongs, 120, 0}).empty() && Playable(all, {{kOtherSongs, 120, 0}, {2, 9, 1}}) == SongList({{2, 9, 1}}));
        // RANDOM gets the long ones and none of the jingles; nothing that was picked before changes
        const SongList before = Library(all), after = Library(with);
        SongList added;
        std::ranges::copy_if(after, std::back_inserter(added), [&](const SongRef& ref) { return std::ranges::find(before, ref) == before.end(); });
        CHECK(added.size() == 13 && std::ranges::all_of(added, [](const SongRef& ref) { return ShownSet(ref) != kOtherSongs && !OldSongAt(ref.from)->brief; }));
        CHECK(std::ranges::find(added, SongRef(kOtherSongs, 127, 0)) != added.end() && std::ranges::find(added, SongRef(kOtherSongs, 177, 0)) != added.end());
        CHECK(std::ranges::find(after, SongRef(kOtherSongs, 103, 0)) == after.end() && std::ranges::find(after, SongRef(kOtherSongs, 69, 0)) == after.end());
        for (const char* ready : {"hidden", "arcade", "three-games", "bosses", "favourites"}) CHECK(PlaylistSongs(after, {}, ready) == PlaylistSongs(before, {}, ready));
        MusicChoice one = MusicChoiceFrom("0=1 9=2"), other = one;
        MusicOptions options, other_options;
        UseSet(all, 1, one, options);
        UseSet(with, 1, other, other_options);
        CHECK(one == other && options == other_options);
        // In a place, and in a playlist
        const MusicChoice staff = MusicChoiceFrom("18=6:167,6:69 3=6:104");
        CHECK(ToText(staff) == "3=6:104 18=6:167,6:69" && staff.places[18] == SongList({{kOtherSongs, 167, 0}, {kOtherSongs, 69, 0}}));
        const auto chosen = ChosenSongs(game, with, staff);
        CHECK(named(chosen, 51) == "OLD_2I_1B" && chosen[51].kind == 1 && chosen[51].first == 1 && chosen[51].id == 51 && chosen[51].place == 18 && chosen[51].volume == 127);
        CHECK(named(chosen, 9) == "OLD_NG_04" && chosen[9].kind == 2 && chosen[9].id == 9);  // heard once: in a stage it begins again at its end
        CHECK(ChosenSongs(game, all, staff) == game);  // the files aren't there: the game's own
        const auto kept = *MusicOptionsFrom("music-options list.1=ENDS/6:167,6:120,2:9:1 use.4=1");
        CHECK(PlaylistSongs(after, kept, "1").size() == 3 && Playable(all, PlaylistSongs(before, kept, "1")) == SongList({{2, 9, 1}}) && Playable(with, PlaylistSongs(after, kept, "1")).size() == 3);
        // The song list: each game's tab has its own, "Other" has 3rd Strike's
        MusicMenu list(with, {});
        press(list, {P::kDown, P::kA});
        CHECK(list.Shown() == I::Page::kSongs && list.AtTab() == I::kAll);
        size_t made = 0;
        for (const Picked& song : list.Rows()) made += song.ref.set == kOtherSongs && ShownSet(song.ref) != kOtherSongs;
        CHECK(made == 40);
        while (list.AtTab() != I::kNew) press(list, {P::kRB});
        CHECK(std::ranges::all_of(list.Rows(), [](const Picked& song) { return ShownSet(song.ref) == kNewGeneration; }));
        CHECK(std::ranges::count_if(list.Rows(), [](const Picked& song) { return song.ref.set == kOtherSongs; }) == 20);
        const auto ending = std::ranges::find(list.Rows(), SongRef(kOtherSongs, 120, 0), &Picked::ref);
        CHECK(ending != list.Rows().end() && ending->name == "Ending 1" && list.LabelOf(ending->ref) == "Ending 1, New Generation");
        while (list.AtTab() != I::kSecond) press(list, {P::kLB});
        CHECK(std::ranges::count_if(list.Rows(), [](const Picked& song) { return song.ref.set == kOtherSongs; }) == 20);
        while (list.AtTab() != I::kOther) press(list, {P::kRB});
        CHECK(list.Rows().size() == 2 && std::ranges::none_of(list.Rows(), [](const Picked& song) { return OldSongAt(song.ref.from) != nullptr; }));
    }

    // How long a song is: samples to be played by samples a second
    {
        namespace fs = std::filesystem;
        const auto head = [](uint32_t rate, uint32_t samples) {
            std::vector<uint8_t> file(kXmaHead + 20);
            const auto put = [&](size_t at, uint32_t value) { for (int i = 0; i < 4; ++i) file[at + size_t(i)] = uint8_t(value >> (8 * i)); };
            std::ranges::copy(std::string_view("RIFF"), file.begin()), std::ranges::copy(std::string_view("WAVEfmt "), file.begin() + 8);
            put(16, 0x34), put(20, 0x166 | 2 << 16), put(24, rate), put(56, samples);
            return file;
        };
        CHECK(XmaSeconds(head(48000, 96000)) == 2.0 && !XmaSeconds(head(0, 96000)) && !XmaSeconds(std::vector<uint8_t>(200)) && !XmaSeconds({}));
        const fs::path folder = OwnFolder() / "sf3-music-length-test", in = folder / "b" / "Sound" / "BGM";
        fs::remove_all(folder);
        fs::create_directories(in);
        const auto write = [&](const std::string& name, uint32_t seconds) { const auto file = head(48000, seconds * 48000); std::ofstream(in / name, std::ios::binary).write(reinterpret_cast<const char*>(file.data()), long(file.size())); };
        for (int i = 0; i < 12; ++i) write(i < 10 ? "P_0" + std::to_string(i) + ".xma" : i == 10 ? "P_0A.xma" : "P_0B.xma", 10);
        write("ONE.xma", 95), write("Q_00.xma", 10);
        const std::map<int, std::vector<Song>> of{{1, {{"P", 1, 0, 0, 1, 11, 0}, {"ONE", 2, 1, 0, 0, 0, 1}, {"Q", 1, 2, 0, 1, 2, 2}, {"GONE", 0, 3, 0, 0, 0, 3}}}};
        CHECK(LengthsOf(of, {folder / "a", folder / "b"}) == SongLengths({{"ONE", 95}, {"P", 120}}));  // not the one with a piece missing
        fs::remove_all(folder);
    }

    // Any buttons, on every page and every tab: nothing changes without being saved, a question changes nothing, and what's saved can be read again.
    // The first half as it was before there were setups: their page only leads to the playlists and to MINE or THEIRS there. Then all of it:
    // setups are made, copied, named, deleted and switched, and the one in use is reset.
    constexpr int kWithoutSetups = 150000, kPresses = 240000;
    const std::filesystem::path any_folder = OwnFolder() / "sf3-music-any-test";
    std::filesystem::remove_all(any_folder);
    for (const auto& have : {all, packs, MusicPacksSongs{}}) {
        Turns turns(3);
        const SongList library = Library(have);
        const std::vector<OldPlace> stages{old[0], old[1], {"3s-red-moon", 0, "RED MOON", "Shin Akuma", {}, 7, {}}};
        // Q's place begins with the themes on: few get there by chance
        I any_menu(have, MusicChoiceFrom(asks + " ng-hot-spring=2:0,1:9,5:3 16=2,1:0 17=2,1:0"), own, stages, *MusicOptionsFrom("music-options theme-on.13=1"), &turns);
        std::set<I::Page> pages;
        std::set<int> tabs, sorts, orders;
        size_t most_lists = 0, most_uses = 0, deleted = 0, asked = 0, replaced = 0, copied = 0, advanced = 0, said = 0;
        size_t most_themes = 0, theme_lists = 0, theme_orders = 0, theme_said = 0, among_fighters = 0, switched = 0, with_q = 0, all_off = 0, trained = 0, won = 0, files = 0;
        size_t most_setups = 0, setups_made = 0, setups_gone = 0, setups_used = 0, setups_named = 0, resets = 0, theirs = 0, lists_gone_elsewhere = 0, setup_pages = 0;
        // What a setup has, without the names of the playlists that it uses: those follow a playlist's new name
        const auto has = [](const MusicSetup& setup) {
            MusicOptions options = setup.options;
            options.playlists.clear();
            return std::pair(setup.choice, options);
        };
        MusicSetups were = any_menu.Setups();  // before the press
        for (int i = 0; i < kPresses; ++i) {
            random = random * 48271u % 2147483647u;
            uint32_t button = 1u << random / 7 % 14;
            const uint32_t held = random / 98 % 5 ? 0 : 1u << random / 490 % 4;
            const bool on_setups = any_menu.Shown() == I::Page::kSetups, on_setup = on_setups && !any_menu.InOptions();
            if (i < kWithoutSetups && button == P::kA && on_setups && (on_setup || any_menu.OptionAt() == I::kResetOption)) button = P::kB;
            // Then their page is opened more often than chance would, and left less often
            if (i >= kWithoutSetups && any_menu.Shown() == I::Page::kPlaces && random / 13 % 6 == 0) button = P::kStart;
            if (i >= kWithoutSetups && on_setups && (button == P::kB || button == P::kStart) && random / 13 % 3) button = random / 39 % 2 ? P::kLeft : P::kUp;
            const MusicChoice was_chosen = any_menu.Choice();
            const MusicOptions was_set = any_menu.Options();
            const auto page = any_menu.Shown();
            const auto was_at = std::pair(any_menu.InGroup(), any_menu.At());
            const size_t question = any_menu.Replacing();
            const bool was_asking = any_menu.Asking();
            const Wish wish = any_menu.Press(button, held);
            if (random / 1000 % 500 == 0) any_menu.SetLengths(random / 500000 % 2 ? SongLengths{{"G0", 100}, {"ONE9_A", 60}} : SongLengths{});
            const bool changed = any_menu.Choice() != was_chosen || any_menu.Options() != was_set;
            CHECK(!changed || wish == Wish::kSave || wish == Wish::kUse);
            // The setups. One is always in use, and it has what's chosen now; none points at a playlist that isn't there.
            {
                const MusicSetups& now = any_menu.Setups();
                // Looked at after every press that says it changed something, and now and then after the others
                const bool other = (wish == Wish::kSave || wish == Wish::kUse || i % 40 == 0) && now != were;
                CHECK(!other || wish == Wish::kSave || wish == Wish::kUse);
                if (other || i % 500 == 0) {
                    const MusicSetup* const used = FindSetup(now, now.current);
                    CHECK(!now.setups.empty() && now.setups.size() <= kMostSetups && used && used->choice == any_menu.Choice());
                    CHECK(used && used->options == SetupPart(any_menu.Options(), any_menu.Options().playlists));
                    std::set<std::string> names;
                    for (const MusicSetup& setup : now.setups) {
                        CHECK(names.insert(setup.name).second && NameFrom(setup.name) == setup.name && !setup.name.empty());
                        CHECK(setup.options == SetupPart(setup.options, any_menu.Options().playlists) && setup.options.favourites.empty() && setup.options.never.empty());
                        CHECK(MusicOptionsFrom(ToText(setup.options)) == setup.options && MusicChoiceFrom(ToText(setup.choice)) == setup.choice);
                    }
                }
                if (i < kWithoutSetups) CHECK(now.setups.size() == 1 && now.current == kFirstSetup);
                if (other) {
                    // A press is about the one in use, or about one other: a new one has what one had before, and at most one goes. Any other
                    // setup is as it was, but for what pointed at a playlist that this press deleted.
                    size_t fresh = 0, gone = 0;
                    for (const MusicSetup& setup : now.setups) {
                        const MusicSetup* const before = FindSetup(were, setup.name);
                        if (!before) {
                            ++fresh;
                            CHECK(std::ranges::any_of(were.setups, [&](const MusicSetup& one) { return has(one) == has(setup); }));
                            continue;
                        }
                        if (setup.name == now.current && setup.name == were.current) continue;
                        MusicSetup kept = *before;
                        kept.options = SetupPart(kept.options, any_menu.Options().playlists);
                        CHECK(has(kept) == has(setup) && before->more == setup.more);
                        lists_gone_elsewhere += before->options.plays != setup.options.plays || before->options.themes != setup.options.themes;
                    }
                    for (const MusicSetup& setup : were.setups) gone += !FindSetup(now, setup.name);
                    CHECK(fresh <= 1 && gone <= 1);
                    // Another one in use: the one from before kept what it had, unless it was deleted or got a new name
                    if (const MusicSetup* const left = FindSetup(now, were.current); left && now.current != were.current)
                        CHECK(has(*left) == has(MusicSetup{"", was_chosen, SetupPart(was_set, was_set.playlists), {}}));
                    // Only what a setup has changes with a switch: never the playlists, the favourites, "never play", the view, the sorting
                    if (now.current != were.current) {
                        MusicOptions shared = UsedOptions(MusicSetup{}, any_menu.Options()), shared_before = UsedOptions(MusicSetup{}, was_set);
                        CHECK(shared.setup == now.current);  // what plays says whose it is
                        shared.setup = shared_before.setup;
                        CHECK(shared == shared_before);
                        CHECK(page == I::Page::kSetups || page == I::Page::kNaming);
                    }
                    // Starting again: this setup as if nothing had been chosen, and nothing else
                    const bool reset = page == I::Page::kSetups && was_asking && changed && now.current == were.current && now.setups.size() == were.setups.size();
                    resets += reset;
                    if (reset) CHECK(any_menu.Choice() == MusicChoice{} && any_menu.Options() == UsedOptions(MusicSetup{}, was_set));
                    setups_made += fresh && !gone, setups_gone += gone && !fresh, setups_named += fresh && gone, setups_used += now.current != were.current && !fresh && !gone;
                    were = now;
                }
                most_setups = std::max(most_setups, now.setups.size());
                theirs += any_menu.Options().theirs != was_set.theirs;
                setup_pages += any_menu.Shown() == I::Page::kSetups && any_menu.SetupDoAt() >= 0;
                CHECK(any_menu.SetupAt() >= 0 && any_menu.SetupAt() <= int(now.setups.size()) && (any_menu.SetupDoAt() < 0 || any_menu.SetupAt() < int(now.setups.size())));
            }
            CHECK(!changed || (MusicChoiceFrom(ToText(any_menu.Choice())) == any_menu.Choice() && MusicOptionsFrom(ToText(any_menu.Options())) == any_menu.Options()));
            for (int place = 0; changed && place < kMusicPlaces; ++place) turns.Sync(PlanOf(have, library, any_menu.Choice(), any_menu.Options(), std::to_string(place)));
            for (const OldPlace& stage : stages)
                if (changed) turns.Sync(PlanOf(have, library, any_menu.Choice(), any_menu.Options(), stage.id, stage.like));
            for (const char* place : {kTrainingMusic, kWinMusic})
                if (changed) turns.Sync(PlanOf(have, library, any_menu.Choice(), any_menu.Options(), place));
            for (int fighter = 0; changed && fighter < 20; ++fighter) turns.Sync(PlanOfTheme(have, library, any_menu.Options(), std::string(FighterKey(fighter))));
            // Themes: never empty, never any song, a playlist that's there or songs of its own, and one song has no order. Only Q's place is turned on
            for (const auto& [fighter, theme] : any_menu.Options().themes) {
                CHECK(!theme.Empty() && theme.order != Order::kRandom && (theme.list.empty() ? theme.songs.size() > 1 || theme.order == Order::kShuffle : theme.songs.empty() && !any_menu.ListName(theme.list).empty()));
                theme_lists += !theme.list.empty(), theme_orders += theme.order != Order::kShuffle;
            }
            for (const std::string& place : any_menu.Options().with_themes) CHECK(place == "13");
            for (const std::string& place : any_menu.Options().no_themes) CHECK(place != "13" && place != "16" && place != "18" && place != kTrainingMusic && place != kWinMusic);
            // The fighters are only in the advanced view, on the places and where music is copied to
            CHECK(!any_menu.Groups()[size_t(any_menu.InGroup())].themes || any_menu.Advanced());
            CHECK(any_menu.Shown() != I::Page::kCopy || !any_menu.Hidden(any_menu.CopyGroup()));
            // The buttons change either the places or the fighters, never both: but a copy, a playlist that's deleted, and all back to normal
            most_themes = std::max(most_themes, any_menu.Options().themes.size());
            among_fighters += any_menu.Here().Theme();
            switched += any_menu.Options().no_themes != was_set.no_themes, with_q += any_menu.Options().with_themes != was_set.with_themes, all_off += any_menu.Options().no_themes.size() == 18;
            trained += any_menu.Choice().old.contains(kTrainingMusic) || any_menu.Options().plays.contains(kTrainingMusic);
            won += any_menu.Choice().old.contains(kWinMusic) || any_menu.Options().plays.contains(kWinMusic);
            if (any_menu.Options().themes != was_set.themes && page == I::Page::kPlaces && any_menu.Shown() == I::Page::kPlaces) CHECK(any_menu.Here().Theme() && any_menu.Choice() == was_chosen);
            // And the files: what's read again is what was saved
            if (changed && i % 97 == 0) {
                ++files;
                CHECK(SaveMusicChoice(any_folder / "music-choice.txt", any_menu.Choice()) && SaveMusicOptions(any_folder / "music-options.txt", any_menu.Options()));
                CHECK(ReadMusicChoice(any_folder / "music-choice.txt").choice == any_menu.Choice() && ReadMusicOptions(any_folder / "music-options.txt") == any_menu.Options());
            }
            CHECK(any_menu.At() >= any_menu.First() && any_menu.At() < any_menu.First() + any_menu.Seen() && any_menu.First() >= 0);
            CHECK(!any_menu.Replacing() || (any_menu.Shown() == I::Page::kPlaces && any_menu.Choice() == was_chosen));
            CHECK(!any_menu.Asking() || !changed);
            // Playlists: what a place has is there, a ready-made one never changes, and names aren't given twice
            for (const auto& [place, id] : any_menu.Options().plays) CHECK(!any_menu.ListName(id).empty() && (IsNumber(place) ? any_menu.Choice().places[size_t(std::stoi(place))].empty() : !any_menu.Choice().old.contains(place)));
            std::set<std::string> names;
            for (const Playlist& one : any_menu.Options().playlists) CHECK(names.insert(one.name).second && NameFrom(one.name) == one.name && one.name.size() <= kNameLength);
            CHECK(any_menu.Options().playlists.size() <= kMostPlaylists && any_menu.ListAt() >= 0 && any_menu.ListAt() < int(any_menu.ListRows().size()));
            if (any_menu.Options().playlists.size() < was_set.playlists.size()) {
                ++deleted;
                CHECK(was_asking && page == I::Page::kLists);
            }
            if (any_menu.Shown() == I::Page::kLists) {
                const int in_it = int(any_menu.SongsIn(any_menu.ListHere()).size());
                CHECK(any_menu.SongAt() >= 0 && (!any_menu.InSongs() || any_menu.SongAt() < in_it + int(any_menu.Yours(any_menu.ListHere()))));
                CHECK(any_menu.DoAt() < int(any_menu.Doings().size()) && (any_menu.DoAt() < 0 || !any_menu.ListHere().empty()));
            }
            CHECK(any_menu.Shown() == I::Page::kSongs || any_menu.Picking().empty());
            CHECK(any_menu.Picking().empty() || (any_menu.Yours(any_menu.Picking()) && any_menu.AtTab() != I::kPlaylists));
            most_lists = std::max(most_lists, any_menu.Options().playlists.size()), most_uses = std::max(most_uses, any_menu.Options().plays.size());
            // More than one song of the player's in a place only goes after a question. Of two one can be taken out, and the normal one alone is no choice.
            if (page == I::Page::kPlaces || page == I::Page::kSongs)
                for (size_t place = 0; place < was_chosen.places.size(); ++place)
                    CHECK(was_chosen.places[place].size() < 3 || any_menu.Choice().places[place].size() + 1 >= was_chosen.places[place].size() || question || was_asking);
            CHECK((wish != Wish::kUse && wish != Wish::kPlay) || any_menu.Playing());
            CHECK(was_at == std::pair(any_menu.InGroup(), any_menu.At()) || !any_menu.Playing());
            CHECK(any_menu.Shown() != I::Page::kSongs || (any_menu.RowAt() >= 0 && any_menu.RowAt() < std::max(1, int(any_menu.Rows().size()))));
            CHECK(any_menu.Shown() != I::Page::kCopy || (any_menu.CopyAt() < std::max(1, int(any_menu.Targets().size())) && (!any_menu.Here().Everything() || !any_menu.CopyList().empty())));
            const auto rows_here = any_menu.RowsOf(any_menu.Here());
            CHECK(!any_menu.InRows() || (any_menu.Advanced() && !any_menu.Here().Theme() && std::ranges::find(rows_here, any_menu.AtRow()) != rows_here.end()));
            if (page == I::Page::kPlaces && wish == Wish::kUse) {
                const auto now_plays = any_menu.InUse(any_menu.Here());
                CHECK(now_plays.size() == 1 && any_menu.Own(any_menu.Here(), now_plays[0]) && any_menu.Playing() == now_plays[0] && any_menu.OrderHere(any_menu.Here()) != Order::kRandom);
                replaced += question != 0;
            }
            CHECK(page != I::Page::kSongs || any_menu.Picking().empty() || wish != Wish::kUse);
            if (page == I::Page::kSongs && wish == Wish::kUse) CHECK(any_menu.InUse(any_menu.Here()) == SongList{*any_menu.Playing()} && any_menu.OrderHere(any_menu.Here()) != Order::kRandom);
            if (const auto next = any_menu.Upcoming(any_menu.Here()); next && i % 50 == 0) {
                ++said;
                const auto& entry = any_menu.Here();
                const Plan plan = entry.Theme() ? PlanOfTheme(have, library, any_menu.Options(), entry.fighter) : PlanOf(have, library, any_menu.Choice(), any_menu.Options(), entry.Key(), entry.like);
                theme_said += entry.Theme();
                turns.Next(plan.turns);
                CHECK(turns.Now(plan.turns) == next && std::ranges::find(plan.songs, *next) != plan.songs.end());
            }
            copied += page == I::Page::kCopy && wish == Wish::kSave;
            advanced += any_menu.Advanced();
            asked += any_menu.Replacing() != 0;
            pages.insert(any_menu.Shown());
            tabs.insert(any_menu.AtTab()), sorts.insert(int(any_menu.SortNow())), orders.insert(int(any_menu.OrderHere(any_menu.Here())));
            if (i + 1 != kWithoutSetups) continue;
            // As far as before there were setups, and as much as then
            CHECK(have.empty() || (pages.size() == 7 && tabs.size() == 7 && most_lists > 3 && most_uses > 5 && deleted > 2 && orders.size() == 4 && asked > 20 && replaced > 5 && copied > 20 && advanced > 20000 && said > 100));
            CHECK(have.empty() || sorts.size() == 3);
            // The new tab and rows were reached, and used
            CHECK(among_fighters > 2000 && files > 20);
            // (theme_lists was 5 with all songs, and is 3 since the packs' songs have other names and so another order by name: 2027-01-01)
            CHECK(have.empty() || (most_themes > 5 && theme_lists > 2 && theme_orders > 100 && theme_said > 5 && switched > 20 && with_q > 0 && all_off > 20 && trained > 100 && won > 100));
            CHECK(theirs > 20 && setups_made + setups_gone + setups_named + setups_used + resets == 0);
            if (g_failed) std::printf("themes %zu, lists %zu, orders %zu, said %zu, switched %zu, q %zu, all off %zu, training %zu, win %zu\n", most_themes, theme_lists, theme_orders, theme_said, switched, with_q, all_off, trained, won);
            if (g_failed) std::printf("pages %zu tabs %zu lists %zu uses %zu deleted %zu orders %zu asked %zu replaced %zu copied %zu advanced %zu said %zu sorts %zu\n", pages.size(), tabs.size(), most_lists, most_uses, deleted, orders.size(), asked, replaced, copied, advanced, said, sorts.size());
        }
        // The setups' page was used in every way
        CHECK(most_setups == kMostSetups && setups_made > 10 && setups_gone > 2 && setups_used > 40 && setups_named > 5 && resets > 2 && setup_pages > 100);
        CHECK(have.empty() || theme_lists > 100);
        if (g_failed) std::printf("setups: most %zu, made %zu, gone %zu, used %zu, named %zu, resets %zu, theirs %zu, playlists gone elsewhere %zu\n", most_setups, setups_made, setups_gone, setups_used, setups_named, resets, theirs, lists_gone_elsewhere);
        if (g_failed) std::printf("themes %zu, lists %zu, orders %zu, said %zu, fighters %zu, switched %zu, q %zu, all off %zu, training %zu, win %zu, files %zu\n", most_themes, theme_lists, theme_orders, theme_said, among_fighters, switched, with_q, all_off, trained, won, files);
        CHECK(SaveMusicChoice(any_folder / "music-choice.txt", any_menu.Choice()) && SaveMusicOptions(any_folder / "music-options.txt", any_menu.Options()));
        CHECK(ReadMusicChoice(any_folder / "music-choice.txt").choice == any_menu.Choice() && ReadMusicOptions(any_folder / "music-options.txt") == any_menu.Options());
    }
    std::filesystem::remove_all(any_folder);

    // The file: whole or not at all, and the one from before if it can't be read
    {
        namespace fs = std::filesystem;
        const fs::path folder = OwnFolder() / "sf3-music-choice-test", file = folder / "data" / "music-choice.txt", backup = folder / "data" / "music-choice.txt.bak";
        fs::remove_all(folder);
        const auto write = [](const fs::path& to, std::string_view text) { std::ofstream(to, std::ios::binary) << text; };
        const auto text = [](const fs::path& from) { std::ifstream in(from, std::ios::binary); return std::string{std::istreambuf_iterator<char>(in), {}}; };
        CHECK(ReadMusicChoice(file).from == SavedMusic::kNone);
        CHECK(SaveMusicChoice(file, before) && text(file) == "0=1 9=2 16=2 17=2\n" && !fs::exists(backup));
        CHECK(SaveMusicChoice(file, list) && ReadMusicChoice(file).choice == list && text(backup) == "0=1 9=2 16=2 17=2\n" && !fs::exists(folder / "data" / "music-choice.txt.new"));
        for (const std::string& broken : {std::string(), std::string(20, '\0'), std::string("0=1\0\0", 5), std::string("\x7f junk")}) {
            write(file, broken);
            CHECK(ReadMusicChoice(file).from == SavedMusic::kBackup && ReadMusicChoice(file).choice == before);
        }
        CHECK(SaveMusicChoice(file, none) && text(backup) == "0=1 9=2 16=2 17=2\n");  // the broken one didn't take the good one's place
        CHECK(ReadMusicChoice(file).from == SavedMusic::kFile && ReadMusicChoice(file).choice == none);  // all back to normal is a choice too
        write(file, "0=1 9=2 16=2 17=2\r\n");  // as older versions wrote it
        CHECK(ReadMusicChoice(file).from == SavedMusic::kFile && ReadMusicChoice(file).choice == before);
        write(file, ""), write(backup, "");
        CHECK(ReadMusicChoice(file).from == SavedMusic::kBroken && ReadMusicChoice(file).choice == none);
        fs::remove(file), write(backup, "0=1\n");
        CHECK(ReadMusicChoice(file).from == SavedMusic::kNone);  // taken away by hand: afresh
        fs::remove(backup);
        fs::create_directories(file / "in the way");
        CHECK(!SaveMusicChoice(file, list));
        fs::remove_all(folder);
    }

    // Favourites, orders and so on, in a file of their own
    {
        namespace fs = std::filesystem;
        const std::string text = "music-options view=advanced sort=place order.0=random order.2i-pier=in-order favourites=3:7,2:0:1 never=6:63";
        const auto options = MusicOptionsFrom(text);
        CHECK(options && ToText(*options) == text && options->orders.at("0") == Order::kRandom && !MusicOptionsFrom("") && !MusicOptionsFrom("0=1") && MusicOptionsFrom("music-options") == MusicOptions{});
        // What it doesn't know is left out: a newer version may have written it
        CHECK(MusicOptionsFrom("music-options view=huge sort=9 order.0=backwards order.A=random order.=random themes=1 favourites=x,3:7,3:7,9:1,2:0:1 never=3:7,6:63 view=advanced sort=place order.0=random order.2i-pier=in-order\r\n") == options);
        const fs::path folder = OwnFolder() / "sf3-music-options-test", file = folder / "data" / "music-options.txt";
        fs::remove_all(folder);
        CHECK(!ReadMusicOptions(file) && SaveMusicOptions(file, *options) && ReadMusicOptions(file) == options && SaveMusicOptions(file, {}) && ReadMusicOptions(file) == MusicOptions{});
        std::ofstream(file, std::ios::binary) << std::string(30, '\0');
        CHECK(ReadMusicOptions(file) == options && SaveMusicOptions(file, {}) && fs::exists(file.string() + ".bak"));
        std::ofstream(file, std::ios::binary) << "";
        CHECK(ReadMusicOptions(file) == options);  // the broken one didn't take the backup's place
        fs::remove_all(folder);
    }

    // Several songs aren't lost by one press: not by Y, and not by a set for everything
    MusicMenu careful(packs, MusicChoiceFrom("0=1,2:9 2=2"));
    press(careful, {P::kDown});
    CHECK(press(careful, {P::kY}) == Wish::kNothing && careful.Asking() && ToText(careful.Choice()) == "0=1,2:9 2=2");
    CHECK(press(careful, {P::kUp, P::kA}) == Wish::kNothing && !careful.Asking() && careful.Shown() == MusicMenu::Page::kSets);
    CHECK(press(careful, {P::kA}) == Wish::kNothing && careful.Asking() && ToText(careful.Choice()) == "0=1,2:9 2=2");
    CHECK(press(careful, {P::kX}) == Wish::kPlay && !careful.Asking() && press(careful, {P::kA}) == Wish::kNothing);
    CHECK(press(careful, {P::kA}) == Wish::kUse && careful.Choice().places[0].size() == 1);

    // Songs of a pack that's away stay in the list
    MusicMenu less({{1, Pack("ONE", {0, 9})}}, MusicChoiceFrom("0=1,2:9"));
    CHECK(less.Choice() == MusicChoiceFrom("0=1,2:9"));
    press(less, {P::kDown, P::kA});
    CHECK(to(less, {1, 9, 0}) && press(less, {P::kY}) == Wish::kSave);
    CHECK(ToText(less.Choice()) == "0=1,1:9,2:9" || (std::fprintf(stderr, "%s\n", ToText(less.Choice()).c_str()), false));

    // None of a place's songs is there, and its normal one isn't either: it still comes only once
    std::array<uint8_t, kMusicPlaces> theirs_too{};
    theirs_too.fill(kArranged);
    MusicMenu none_there({{1, Pack("ONE", {0, 9})}}, MusicChoiceFrom("0=4,4:16"), theirs_too);
    press(none_there, {P::kDown, P::kA});
    CHECK(to(none_there, {1, 9, 0}) && press(none_there, {P::kY}) == Wish::kSave && ToText(none_there.Choice()) == "0=4,1:9,4:16");

    // Without the game's songs there's nothing to pick
    MusicMenu empty({}, {});
    CHECK(press(empty, {P::kA}) == Wish::kNothing && empty.Shown() == I::Page::kPlaces && press(empty, {P::kDown, P::kX}) == Wish::kNothing);
    CHECK(press(empty, {P::kA, P::kA, P::kY, P::kX, P::kDown, P::kRB, P::kB, P::kB}) == Wish::kClose && empty.Choice() == none);

    // With the player's own files: <data> <the game's files>. The arcade's pieces that were left out are written to <data>.
    if (count > 2) {
        const auto own = GameSongs(words[2]);
        MusicPacksSongs real;
        for (const int pack : MusicPacks(words[1]))
            if (auto songs = MusicPack(words[1], pack)) real.emplace(pack, *songs);
        CHECK(!own.empty());
        real.emplace(kArranged, ArrangedSongs(own));
        real.emplace(kOnlineEdition, OnlineEditionSongs(own));
        auto arcade = ArcadeSongs(words[2], words[1]);
        CHECK(arcade && arcade->size() == 49);
        if (arcade) real.emplace(kArcade, *arcade);
        CHECK(real[kArranged].size() == 50 && real[kOnlineEdition].size() == 47);
        for (const int set : {int(kArcade), int(kArranged), int(kOnlineEdition)})
            for (int place = 0; place < 18; ++place) CHECK(HasMusic(real, set, place) == (set != kOnlineEdition || place != 15));  // Gill's stage has none
        for (const auto& [set, songs] : real) {
            MusicChoice every;
            for (int place = 0; place < kMusicPlaces; ++place)
                if (HasMusic(real, set, place)) every.places[size_t(place)] = {{uint8_t(set), uint8_t(OwnSongs(place)), 0}};
            const auto all = ChosenSongs(own, real, every);
            auto want = WithPack(own, songs);
            for (Song& song : want)
                if (song.place >= 16 && song.kind == 0) song.kind = 2;  // the arcade's character select, which is one file
            CHECK(all == want);
            std::printf("%s:", SetName(set));
            for (const Song& song : all)
                if (song.id < 6 || song.id == 64 || song.id == 67 || (song.id > 111 && song.id < 115)) std::printf(" %u=%s,%u,%u-%u", song.id, song.name.c_str(), song.volume, song.first, song.last);
            std::printf("\n");
        }
    }
    std::error_code left;
    std::filesystem::remove_all(OwnFolder(), left);
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
