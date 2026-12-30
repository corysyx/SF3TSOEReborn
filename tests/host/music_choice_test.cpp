// Content > Music Packs: what's chosen, the list of songs that comes of it, and the menu.
#include "menu/music_choice.h"

#include <cstdio>
#include <filesystem>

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

    MusicChoice choice;
    CHECK(ToText(choice).empty() && MusicChoiceFrom("") == choice && ChosenSongs(game, packs, choice) == game);
    choice.pack[0] = 1, choice.pack[9] = 2, choice.pack[17] = 2, choice.pack[16] = 2;
    CHECK(ToText(choice) == "0=1 9=2 16=2 17=2" && MusicChoiceFrom(ToText(choice)) == choice);
    CHECK(MusicChoiceFrom("0=1 junk 9=2 99=1 3=7 =1 4= 16=2 17=2\r\n") == choice);
    const auto mixed = ChosenSongs(game, packs, choice);
    for (size_t i = 0; i < game.size(); ++i) {
        CHECK(mixed[i].id == game[i].id && mixed[i].place == game[i].place);
        const std::string want = i == 0 || i == 2 ? "ONE0_A" : i == 1 ? "ONE0_B" : i == 27 || i == 29 ? "TWO9_A" : i == 28 ? "TWO9_B" : i == 49 || i == 50 ? "TWOSEL" : game[i].name;
        CHECK(mixed[i].name == want);
    }

    // The menu: everything, then each place, and five sets of which two are there
    using I = MusicMenu;
    I menu(packs, {}, MusicChoiceFrom("0=1 2=2"));
    const auto& entries = menu.Entries();
    CHECK(entries.size() == 19 && entries[0].name == "EVERYTHING" && entries[0].places.size() == size_t(kMusicPlaces) && entries[1].name == "AMERICA" && entries[17].places.size() == 2);
    CHECK(menu.InUse(1) == 1 && menu.InUse(3) == 2 && menu.InUse(10) == -1 && menu.InUse(0) == -1);  // by the game's options
    CHECK(menu.Has(1, 1) && !menu.Has(3, 1) && menu.Has(3, 2) && !menu.Has(1, kArcade) && menu.Has(0, 1));
    CHECK(menu.Press(P::kUp) == Wish::kNothing && menu.At() == 18 && menu.Press(P::kDown) == Wish::kNothing && menu.At() == 0);
    menu.Press(P::kDown), menu.Press(P::kDown);
    CHECK(menu.At() == 2 && menu.Press(P::kA) == Wish::kNothing && !menu.InSongs());  // Russia: no song at all here
    for (int i = 0; i < 8; ++i) menu.Press(P::kDown);
    CHECK(menu.At() == 10 && menu.Press(P::kRight) == Wish::kNothing && menu.InSongs() && menu.Set() == 1 && menu.Playing() == 0 && menu.Place() == 9);
    menu.Press(P::kDown);
    CHECK(menu.Set() == 2 && menu.Press(P::kX) == Wish::kPlay && menu.Playing() == 2 && menu.PlayingAt() == 10 && menu.Choice() == MusicChoice{});
    CHECK(menu.Press(P::kX) == Wish::kStop && menu.Playing() == 0);
    CHECK(menu.Press(P::kA) == Wish::kUse && menu.InUse(10) == 2 && ToText(menu.Choice()) == "9=2");
    menu.Press(P::kDown);
    CHECK(menu.Set() == 1);  // past those without a song
    CHECK(menu.Press(P::kB) == Wish::kStop && !menu.InSongs() && menu.Playing() == 0);
    CHECK(menu.Press(P::kA) == Wish::kNothing && menu.Set() == 2 && menu.Press(P::kLeft) == Wish::kNothing);  // starts at what's in use
    // Everything: a place that the set has nothing for keeps its own
    for (int i = 0; i < 10; ++i) menu.Press(P::kUp);
    CHECK(menu.At() == 0 && menu.Press(P::kA) == Wish::kNothing && menu.Set() == 1 && menu.Place() == 18);
    CHECK(menu.Press(P::kA) == Wish::kUse && ToText(menu.Choice()) == "0=1 9=1 16=1 17=1 18=1" && menu.InUse(0) == 1 && menu.InUse(3) == 2);
    menu.Press(P::kDown);
    CHECK(menu.Press(P::kA) == Wish::kUse && ToText(menu.Choice()) == "0=2 2=2 9=2 16=2 17=2 18=2" && menu.InUse(0) == 2);
    menu.Press(P::kUp);
    CHECK(menu.Press(P::kA) == Wish::kUse && ToText(menu.Choice()) == "0=1 2=2 9=1 16=1 17=1 18=1" && menu.InUse(3) == 2);
    menu.Press(P::kB);
    CHECK(menu.Press(P::kB) == Wish::kClose);

    // A pack that's gone, and none at all
    CHECK(MusicMenu({{1, packs.at(1)}}, MusicChoiceFrom("0=1 2=2 9=2")).Choice() == MusicChoiceFrom("0=1"));
    MusicMenu empty({}, {});
    CHECK(empty.Press(P::kA) == Wish::kNothing && !empty.InSongs() && empty.Press(P::kB) == Wish::kClose);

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
                if (HasMusic(real, set, place)) every.pack[size_t(place)] = uint8_t(set);
            const auto all = ChosenSongs(own, real, every);
            CHECK(all == WithPack(own, songs));
            std::printf("%s:", SetName(set));
            for (const Song& song : all)
                if (song.id < 6 || song.id == 64 || song.id == 67 || (song.id > 111 && song.id < 115)) std::printf(" %u=%s,%u,%u-%u", song.id, song.name.c_str(), song.volume, song.first, song.last);
            std::printf("\n");
        }
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
