// Content > Music: what's chosen, the list of songs that comes of it, and the menu.
#include "menu/music_choice.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <set>

#include "colours/colour_editor.h"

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
}  // namespace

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

    // A playlist: each once before any comes again, never twice in a row, and a round in between changes nothing
    Turns turns;
    CHECK(turns.Now("0", 3) == 0);
    size_t was = 9;
    uint32_t random = 7;
    for (int again = 0; again < 200; ++again) {
        std::set<size_t> heard;
        for (int i = 0; i < 5; ++i) {
            turns.Next("0", 5, random = random * 48271u % 2147483647u);
            const size_t now = turns.Now("0", 5);
            CHECK(now < 5 && now != was && turns.Now("0", 5) == now);
            heard.insert(was = now);
        }
        CHECK(heard.size() == 5);
    }
    CHECK(turns.Now("1", 5) == 0);
    turns.Next("0", 2, 1);
    CHECK(turns.Now("0", 2) < 2 && turns.Now("0", 1) == 0);
    const MusicChoice list = MusicChoiceFrom("0=1,2");
    turns = {};
    std::set<std::string> played;
    for (uint32_t i = 0; i < 2; ++i) turns.Next("0", 2, i), played.insert(ChosenSongs(game, packs, list, turns)[0].name);
    CHECK(played == std::set<std::string>({"ONE0_A", "TWO0_A"}));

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
    CHECK(menu.Groups().size() == 4 && menu.Groups()[0].entries.size() == 17 && menu.Groups()[1].entries.size() == 1 && menu.Groups()[2].entries[0].old == "ng-hot-spring" && menu.Groups()[3].entries.size() == 2);
    CHECK(I(all, {}, own).Groups().size() == 2);  // no old stages on this PC
    CHECK(menu.Here().name == "EVERYTHING" && menu.SetInUse() == kArranged && press(menu, {P::kUp}) == Wish::kNothing && menu.Here().name == "UNKNOWN");
    press(menu, {P::kUp, P::kUp});
    CHECK(menu.Here().name == "Q" && menu.InUse(menu.Here()) == SongList({{kArranged, 13, 0}}) && !menu.Changed(menu.Here()));
    press(menu, {P::kLeft});
    CHECK(menu.At() == 5 && press(menu, {P::kRight}) == Wish::kNothing && menu.Here().name == "Q");
    // Another stage's song: listen, use it, add one, take it out, back to normal
    CHECK(press(menu, {P::kA}) == Wish::kNothing && menu.Shown() == I::Page::kSongs && menu.Set() == kArranged && menu.Rows()[size_t(menu.Row())].ref.from == 13);
    CHECK(press(menu, {P::kUp, P::kX}) == Wish::kPlay && menu.Playing() == SongRef(kArranged, 12, 0) && press(menu, {P::kX}) == Wish::kStop && !menu.Playing());
    CHECK(press(menu, {P::kA}) == Wish::kUse && ToText(menu.Choice()) == "13=4:12" && menu.Playing() == SongRef(kArranged, 12, 0));
    press(menu, {P::kRB, P::kRB});
    CHECK(menu.Set() == kSecondImpact && menu.Row() == 0 && press(menu, {P::kDown, P::kDown, P::kY}) == Wish::kSave && ToText(menu.Choice()) == "13=4:12,2:0:2");
    CHECK(press(menu, {P::kLeft, P::kLeft}) == Wish::kNothing && menu.Set() == kArranged && menu.Rows()[size_t(menu.Row())].ref.from == 0);  // the same stage's
    CHECK(press(menu, {P::kLB}) == Wish::kNothing && menu.Set() == kArcade && menu.Rows().empty() && press(menu, {P::kA}) == Wish::kNothing && press(menu, {P::kDown}) == Wish::kNothing);
    CHECK(press(menu, {P::kB}) == Wish::kStop && menu.Shown() == I::Page::kPlaces && menu.InUse(menu.Here()).size() == 2);
    CHECK(press(menu, {P::kA}) == Wish::kNothing && menu.Rows()[size_t(menu.Row())].ref.from == 12);  // starts at the first of them
    CHECK(press(menu, {P::kY}) == Wish::kSave && ToText(menu.Choice()) == "13=2:0:2" && press(menu, {P::kDown, P::kY}) == Wish::kSave && ToText(menu.Choice()) == "13=2:0:2,4");
    CHECK(press(menu, {P::kA}) == Wish::kUse && menu.Choice() == none);  // the normal one alone is no choice
    press(menu, {P::kUp, P::kY});
    CHECK(ToText(menu.Choice()) == "13=4,4:12" && press(menu, {P::kB, P::kY}) == Wish::kSave && menu.Choice() == none && press(menu, {P::kY}) == Wish::kNothing);
    // The old stages, one with its own song and one without
    press(menu, {P::kRB, P::kA, P::kY});
    CHECK(menu.Here().old == "san-francisco" && menu.Choice() == none && menu.Set() == kArcade && menu.Rows().empty());
    press(menu, {P::kRB, P::kY});
    CHECK(ToText(menu.Choice()) == "san-francisco=4:0" && press(menu, {P::kY}) == Wish::kSave && menu.Choice() == none);
    press(menu, {P::kB, P::kRB, P::kA});
    CHECK(menu.Set() == kNewGeneration && press(menu, {P::kDown, P::kY}) == Wish::kSave && menu.Choice().old.at("ng-hot-spring").size() == 2);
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
    press(follows, {P::kA, P::kLB, P::kLB, P::kLB});  // to 3rd Strike's own songs
    while (follows.Set() != kArranged) press(follows, {P::kRB});
    while (follows.Rows()[size_t(follows.Row())].ref.from != 7) press(follows, {P::kDown});
    CHECK(press(follows, {P::kA}) == Wish::kUse && ToText(follows.Choice()) == "7=2:9 3s-red-moon=4:7");  // Akuma's normal one, while his stage has another
    CHECK(press(follows, {P::kB, P::kY}) == Wish::kSave && ToText(follows.Choice()) == "7=2:9");

    // Songs of a pack that's away stay in the list
    MusicMenu less({{1, Pack("ONE", {0, 9})}}, MusicChoiceFrom("0=1,2:9"));
    CHECK(less.Choice() == MusicChoiceFrom("0=1,2:9"));
    press(less, {P::kDown, P::kA, P::kDown, P::kY});
    CHECK(ToText(less.Choice()) == "0=1,1:9,2:9" || (std::fprintf(stderr, "%s\n", ToText(less.Choice()).c_str()), false));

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
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
