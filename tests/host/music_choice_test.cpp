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

    // The menu: America, Germany (only in pack 2), Brazil, the character select, the main menu, and everything
    MusicMenu menu(packs, {});
    const auto& tiles = menu.Tiles();
    CHECK(tiles.size() == 6 && tiles[0].name == "AMERICA" && tiles[1].packs == (std::vector<int>{0, 2}) && tiles[3].places.size() == 2 && tiles[5].places.size() == 6);
    for (const auto& tile : tiles) CHECK(menu.InUse(tile) == 0);
    CHECK(menu.Press(P::kDown) == Wish::kNothing && menu.At() == 4);
    menu.Press(P::kLeft), menu.Press(P::kLeft);
    CHECK(menu.At() == 2 && menu.Press(P::kA) == Wish::kNothing && menu.InList() && menu.Row() == 0 && menu.Playing() == -1);
    menu.Press(P::kDown), menu.Press(P::kDown);
    CHECK(menu.Row() == 2 && menu.Pack() == 2 && menu.Place() == 9);
    CHECK(menu.Press(P::kX) == Wish::kPlay && menu.Playing() == 2 && menu.Choice() == MusicChoice{} && menu.Press(P::kX) == Wish::kStop && menu.Playing() == -1);
    CHECK(menu.Press(P::kA) == Wish::kUse && menu.InUse(tiles[2]) == 2 && ToText(menu.Choice()) == "9=2" && menu.InUse(tiles[5]) == -1);
    CHECK(menu.Press(P::kB) == Wish::kStop && !menu.InList() && menu.Playing() == -1);
    CHECK(menu.Press(P::kA) == Wish::kNothing && menu.Row() == 2);  // starts at what's in use
    CHECK(menu.Press(P::kB) == Wish::kNothing);
    // Everything, with a pack that has nothing for one stage
    menu.Press(P::kRight), menu.Press(P::kRight), menu.Press(P::kRight), menu.Press(P::kA);
    CHECK(menu.At() == 5 && menu.Row() == 0);
    menu.Press(P::kDown);
    CHECK(menu.Press(P::kA) == Wish::kUse && ToText(menu.Choice()) == "0=1 9=1 16=1 17=1 18=1" && menu.InUse(tiles[5]) == 1 && menu.InUse(tiles[1]) == 0);
    menu.Press(P::kDown);
    CHECK(menu.Press(P::kA) == Wish::kUse && ToText(menu.Choice()) == "0=2 2=2 9=2 16=2 17=2 18=2" && menu.InUse(tiles[5]) == 2);
    menu.Press(P::kB);
    CHECK(menu.Press(P::kB) == Wish::kClose);

    // A pack that's gone, and none at all
    CHECK(MusicMenu({{1, packs.at(1)}}, MusicChoiceFrom("0=1 2=2 9=2")).Choice() == MusicChoiceFrom("0=1"));
    MusicMenu empty({}, {});
    CHECK(empty.Tiles().empty() && empty.Press(P::kDown) == Wish::kNothing && empty.Press(P::kB) == Wish::kClose);

    // With the player's own files: <data> <the game's files>
    if (count > 2) {
        const auto own = GameSongs(words[2]);
        MusicPacksSongs real;
        for (const int pack : MusicPacks(words[1]))
            if (auto songs = MusicPack(words[1], pack)) real.emplace(pack, *songs);
        CHECK(!own.empty() && real.size() == 2);
        const MusicMenu all(real, {});
        for (const auto& tile : all.Tiles()) std::printf("%s (%zu) ", tile.name.c_str(), tile.packs.size());
        std::printf("\n");
        for (const int pack : {1, 2}) {
            MusicChoice every;
            for (int place = 0; place < kMusicPlaces; ++place)
                if (HasMusic(real, pack, place)) every.pack[size_t(place)] = uint8_t(pack);
            CHECK(ChosenSongs(own, real, every) == WithPack(own, real[pack]));
        }
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
