// The music of one match: who's mine, what the match plays by in each mode, training's songs, and the song of the page after a match.
#include "menu/music_match.h"

#include <algorithm>
#include <cstdio>

#include "check.h"
#include "menu/game_sets.h"

using namespace sf3tsoereborn::menu;

namespace {

// As the game's list is: three songs a stage, then those of no stage, by their numbers
std::vector<Song> Game()
{
    std::vector<Song> songs;
    for (int stage = 0; stage < 16; ++stage)
        for (int part = 0; part < 3; ++part) songs.push_back({"G" + std::to_string(stage), 1, part ? -1 : stage, 60, 1, 8, uint32_t(songs.size())});
    for (const char* name : {"49_END", "50_END", "51_VS", "52_Open"}) songs.push_back({name, 0, -1, 72, 0, 0, uint32_t(songs.size())});
    songs.push_back({"select", 1, 16, 50, 1, 8, 52});
    songs.push_back({"54_Name", 0, -1, 56, 0, 0, 53});
    songs.push_back({"55_Win", 0, -1, 76, 0, 0, 54});
    songs.push_back({"56_Judge", 0, -1, 72, 0, 0, 55});
    songs.push_back({"57_S_Sel", 1, -1, 72, 1, 1, 56});
    songs.push_back({"58_Conti", 0, -1, 64, 0, 0, 57});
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

MatchFacts Facts(int mode, int first, int second, std::optional<int> own = {}, int human = -1, int computer = -1, bool two = true)
{
    return {mode, first, second, own, human, computer, two};
}

}  // namespace

int main()
{
    const auto game = Game();
    MusicPacksSongs packs{{1, Pack("ONE", {0, 9})}, {2, Pack("TWO", {0, 2, 9})}};
    packs[kArranged] = ArrangedSongs(game);
    packs[kOtherSongs] = OtherSongs(game);
    const SongList library = Library(packs);
    constexpr int kRyu = 2, kKen = 11, kQ = 17, kNecro = 5;

    // Who's mine
    {
        struct Case {
            MatchFacts facts;
            std::optional<int> mine;
        };
        const Case cases[] = {
            {Facts(kOnlineMode, kRyu, kKen, 0), 0},
            {Facts(kOnlineMode, kRyu, kKen, 1), 1},
            {Facts(kOnlineMode, kRyu, kKen), {}},                      // watching: no side of my own
            {Facts(kOnlineMode, kRyu, kKen, 2), {}},                   // nonsense
            {Facts(kOnlineMode, kRyu, kKen, {}, 1, 0, false), {}},     // arcade's numbers mean nothing online
            {Facts(kArcadeMode, kRyu, kKen, {}, 0, 1, false), 0},
            {Facts(kArcadeMode, kRyu, kKen, {}, 1, 0, false), 1},
            {Facts(kArcadeMode, kRyu, kKen, {}, 1, 0, true), {}},      // somebody joined
            {Facts(kArcadeMode, kRyu, kKen, {}, 1, 1, false), {}},     // both the same side: not to be trusted
            {Facts(kArcadeMode, kRyu, kKen, {}, 7, 0, false), {}},
            {Facts(kArcadeMode, kRyu, kKen, 1, 0, 1, false), 0},       // a side online left over from before doesn't count offline
            {Facts(kVersusMode, kRyu, kKen, 1, 1, 0, false), {}},
            {Facts(kTrainingMode, kRyu, kKen, 1, 1, 0), {}},
            {Facts(kParryTrainingMode, kRyu, kKen, 1, 1, 0), {}},
            {Facts(kReplayMode, kRyu, kKen, 1, 1, 0), {}},
            {Facts(9, kRyu, kKen, 1, 1, 0), {}},
        };
        for (const Case& c : cases) CHECK(MineOf(c.facts) == c.mine || (std::printf("mine: case %d\n", int(&c - cases)), false));
        using Keys = std::vector<std::string>;
        CHECK(MusicOf(Facts(kOnlineMode, kRyu, kKen, 1), 3, "3").fighters == Keys({"ken", "ryu"}) && MusicOf(Facts(kOnlineMode, kRyu, kKen), 3, "3").fighters == Keys({"ryu", "ken"}));
        CHECK(MusicOf(Facts(kArcadeMode, kQ, kRyu, {}, 1, 0, false), 13, "13").fighters == Keys({"ryu", "q"}) && MusicOf(Facts(kVersusMode, kRyu, kRyu), 0, "0").fighters == Keys({"ryu"}));
        CHECK(MusicOf(Facts(kTrainingMode, 200, 255), 0, "0").fighters.empty() && MusicOf(Facts(kTrainingMode, kRyu, kKen), 0, "0").training && MusicOf(Facts(kParryTrainingMode, kRyu, kKen), 0, "0").training);
        const MatchMusic old = MusicOf(Facts(kReplayMode, kRyu, kKen), 7, "3s-red-moon", 7);
        CHECK(!old.training && old.place == 7 && old.key == "3s-red-moon" && old.like == 7 && !MusicOf(Facts(kArcadeMode, kRyu, kKen), 0, "0").training);
    }

    // What a match plays by: mode x mine x themes x place x training's songs. "": its normal song
    {
        const MusicChoice none, chosen = MusicChoiceFrom("8=1:0,2:0 3s-red-moon=2:2 training=2:9,1:9 win-screen=1:0");
        const MusicChoice lists = MusicChoiceFrom("8=1:0,2:0");
        const char* const themes = "music-options list.1=MIX/4:4,2:9:1,4:13 theme.ryu=4:4,2:9:1 theme-order.ryu=in-order theme.ken=list:1 theme.q=3:1 theme-off.13=1 theme-off.3=1";
        const char* const in_lists = "music-options list.1=MIX/4:4,2:9:1,4:13 use.training=1 use.5=1 use.win-screen=1 theme.necro=2:0";
        struct Case {
            const char* name;
            const MusicChoice* choice;
            const char* options;
            MatchFacts facts;
            int place;
            const char* key;
            int like;
            const char* turns;
        };
        const Case cases[] = {
            // Nothing is chosen: every mode has the normal song
            {"arcade, nothing", &none, "music-options", Facts(kArcadeMode, kRyu, kKen, {}, 0, 1, false), 0, "0", -1, ""},
            {"online, nothing", &none, "music-options", Facts(kOnlineMode, kRyu, kKen, 1), 5, "5", -1, ""},
            {"training, nothing", &none, "music-options", Facts(kTrainingMode, kRyu, kKen), 5, "5", -1, ""},
            {"replay, nothing", &none, "music-options", Facts(kReplayMode, kRyu, kKen), 5, "5", -1, ""},
            // Themes: mine first
            {"online, I'm player 2", &chosen, themes, Facts(kOnlineMode, kRyu, kKen, 1), 0, "0", -1, "list 1 shuffle"},
            {"online, I'm player 1", &chosen, themes, Facts(kOnlineMode, kRyu, kKen, 0), 0, "0", -1, "theme ryu"},
            {"online, watching", &chosen, themes, Facts(kOnlineMode, kKen, kRyu), 0, "0", -1, "list 1 shuffle"},
            {"online, only theirs has one", &chosen, themes, Facts(kOnlineMode, kNecro, kRyu, 0), 0, "0", -1, "theme ryu"},
            {"online, neither has one", &chosen, themes, Facts(kOnlineMode, kNecro, 8, 0), 8, "8", -1, "8"},
            {"arcade, the human is player 2", &chosen, themes, Facts(kArcadeMode, kKen, kRyu, {}, 1, 0, false), 0, "0", -1, "theme ryu"},
            {"arcade, the human is player 1", &chosen, themes, Facts(kArcadeMode, kKen, kRyu, {}, 0, 1, false), 0, "0", -1, "list 1 shuffle"},
            {"arcade, somebody joined", &chosen, themes, Facts(kArcadeMode, kKen, kRyu, {}, 1, 0, true), 0, "0", -1, "list 1 shuffle"},
            {"two on one PC", &chosen, themes, Facts(kVersusMode, kKen, kRyu), 0, "0", -1, "list 1 shuffle"},
            {"replay", &chosen, themes, Facts(kReplayMode, kRyu, kKen), 0, "0", -1, "theme ryu"},
            {"a theme before the place's songs", &chosen, themes, Facts(kVersusMode, kRyu, kNecro), 8, "8", -1, "theme ryu"},
            // A place that keeps its own music
            {"themes off there", &chosen, themes, Facts(kVersusMode, kRyu, kKen), 3, "3", -1, ""},
            {"arcade against Q", &chosen, themes, Facts(kArcadeMode, kRyu, kQ, {}, 0, 1, false), 13, "13", -1, ""},
            {"Q elsewhere: his songs aren't there, the other's are", &chosen, themes, Facts(kVersusMode, kQ, kRyu), 0, "0", -1, "theme ryu"},
            // Old stages and the red moon
            {"red moon, theme", &chosen, themes, Facts(kVersusMode, kRyu, kKen), 7, "3s-red-moon", 7, "theme ryu"},
            {"red moon, its own", &chosen, themes, Facts(kVersusMode, kNecro, 8), 7, "3s-red-moon", 7, "3s-red-moon"},
            {"old stage, nothing: its fighter's song", &chosen, themes, Facts(kVersusMode, kNecro, 8), 14, "ng-hot-spring", -1, ""},
            {"old stage, theme", &chosen, themes, Facts(kVersusMode, kNecro, kKen), 14, "ng-hot-spring", -1, "list 1 shuffle"},
            // Training: its songs before everything, parry training the same; without them as any match
            {"training, its songs", &chosen, themes, Facts(kTrainingMode, kRyu, kKen), 0, "0", -1, "training"},
            {"parry training, its songs", &chosen, themes, Facts(kParryTrainingMode, kRyu, kKen), 3, "3", -1, "training"},
            {"training on an old stage", &chosen, themes, Facts(kTrainingMode, kRyu, kKen), 7, "3s-red-moon", 7, "training"},
            {"versus has nothing of training's", &chosen, themes, Facts(kVersusMode, kNecro, 8), 0, "0", -1, ""},
            {"training, none chosen: the theme", &lists, themes, Facts(kTrainingMode, kRyu, kKen), 0, "0", -1, "theme ryu"},
            {"training, none chosen: the place's", &lists, themes, Facts(kTrainingMode, kNecro, 8), 8, "8", -1, "8"},
            {"training, a playlist: goes on where the stages with it are", &lists, in_lists, Facts(kTrainingMode, kNecro, kKen), 0, "0", -1, "list 1 shuffle"},
            {"versus, a theme before a playlist", &lists, in_lists, Facts(kVersusMode, kNecro, kKen), 5, "5", -1, "theme necro"},
        };
        for (const Case& c : cases) {
            const auto options = MusicOptionsFrom(c.options);
            const MatchMusic match = MusicOf(c.facts, c.place, c.key, c.like);
            const Plan plan = MatchPlan(packs, library, *c.choice, *options, match);
            CHECK((plan.songs.empty() ? std::string() : plan.turns) == c.turns || (std::printf("plan: %s: %s, %zu songs\n", c.name, plan.turns.c_str(), plan.songs.size()), false));
        }
        // PLAY: MINE or THEIRS when both fighters have a theme. Ryu's is "theme ryu", Ken's a playlist; Necro has none, and Q's can't be heard.
        {
            const std::string mine = themes, theirs = mine + " both=theirs";
            CHECK(!MusicOptionsFrom(mine)->theirs && MusicOptionsFrom(theirs)->theirs && MusicOptionsFrom(ToText(*MusicOptionsFrom(theirs)))->theirs);
            CHECK(ToText(*MusicOptionsFrom(mine)).find("both") == std::string::npos && !MusicOptionsFrom(mine + " both=mine both=nonsense")->theirs);
            constexpr const char *kRyus = "theme ryu", *kKens = "list 1 shuffle";
            struct Both {
                const char* name;
                MatchFacts facts;
                int place;
                const char *mine, *theirs;  // what plays with each
            };
            const Both both[] = {
                {"online, I'm Ryu as player 1", Facts(kOnlineMode, kRyu, kKen, 0), 0, kRyus, kKens},
                {"online, I'm Ken as player 2", Facts(kOnlineMode, kRyu, kKen, 1), 0, kKens, kRyus},
                {"online, I'm Ryu as player 2", Facts(kOnlineMode, kKen, kRyu, 1), 0, kRyus, kKens},
                {"online, watching: player 1's, or player 2's", Facts(kOnlineMode, kKen, kRyu), 0, kKens, kRyus},
                {"arcade, the human is player 1", Facts(kArcadeMode, kKen, kRyu, {}, 0, 1, false), 0, kKens, kRyus},
                {"arcade, the human is player 2", Facts(kArcadeMode, kKen, kRyu, {}, 1, 0, false), 0, kRyus, kKens},
                {"arcade, somebody joined: as two on one PC", Facts(kArcadeMode, kKen, kRyu, {}, 1, 0, true), 0, kKens, kRyus},
                {"two on one PC: player 1's, or player 2's", Facts(kVersusMode, kKen, kRyu), 0, kKens, kRyus},
                {"two on one PC, the other way round", Facts(kVersusMode, kRyu, kKen), 0, kRyus, kKens},
                {"replay: player 1's, or player 2's", Facts(kReplayMode, kRyu, kKen), 0, kRyus, kKens},
                {"training: player 1's, or player 2's", Facts(kTrainingMode, kRyu, kKen), 0, kRyus, kKens},
                // Only one of them has a theme: that one's, whatever the option says
                {"only mine has one", Facts(kOnlineMode, kRyu, kNecro, 0), 0, kRyus, kRyus},
                {"only theirs has one", Facts(kOnlineMode, kNecro, kRyu, 0), 0, kRyus, kRyus},
                {"theirs can't be heard: mine", Facts(kVersusMode, kQ, kRyu), 0, kRyus, kRyus},
                {"mine can't be heard: theirs", Facts(kVersusMode, kKen, kQ), 0, kKens, kKens},
                {"both play the same fighter", Facts(kOnlineMode, kRyu, kRyu, 1), 0, kRyus, kRyus},
                // No theme counts: the place's, with either
                {"neither has one", Facts(kOnlineMode, kNecro, 8, 0), 8, "8", "8"},
                {"themes off on the stage", Facts(kVersusMode, kRyu, kKen), 3, "", ""},
                {"arcade against Q", Facts(kArcadeMode, kRyu, kQ, {}, 0, 1, false), 13, "", ""},
            };
            const MusicChoice training_too = chosen, no_training = lists;
            for (const Both& c : both)
                for (const bool other : {false, true}) {
                    const auto options = MusicOptionsFrom(other ? theirs : mine);
                    const Plan plan = MatchPlan(packs, library, no_training, *options, MusicOf(c.facts, c.place, std::to_string(c.place)));
                    const char* const wanted = other ? c.theirs : c.mine;
                    CHECK((plan.songs.empty() ? std::string() : plan.turns) == wanted || (std::printf("both: %s, %s: %s\n", c.name, other ? "theirs" : "mine", plan.turns.c_str()), false));
                }
            // What the match was told at its start stays as it is: the option is looked at when a song is picked, so it counts from the next one
            CHECK(MusicOf(Facts(kOnlineMode, kRyu, kKen, 1), 0, "0").fighters == std::vector<std::string>({"ken", "ryu"}));
            // Training's own songs come before either
            CHECK(MatchPlan(packs, library, training_too, *MusicOptionsFrom(theirs), MusicOf(Facts(kTrainingMode, kRyu, kKen), 0, "0")).turns == "training");
        }
        // RANDOM for training is any song
        MusicOptions any = *MusicOptionsFrom("music-options order.training=random");
        CHECK(MatchPlan(packs, library, none, any, MusicOf(Facts(kTrainingMode, kRyu, kKen), 0, "0")).songs == library);
        CHECK(MatchPlan(packs, library, none, any, MusicOf(Facts(kVersusMode, kRyu, kKen), 0, "0")).songs.empty());

        // The page after a match: its own turns, also with a playlist
        const auto with_lists = *MusicOptionsFrom(in_lists);
        CHECK(WinPlan(packs, library, chosen, *MusicOptionsFrom(themes)).turns == kWinMusic && WinPlan(packs, library, chosen, *MusicOptionsFrom(themes)).songs == SongList({{1, 0, 0}}));
        CHECK(WinPlan(packs, library, lists, with_lists).turns == kWinMusic && WinPlan(packs, library, lists, with_lists).songs.size() == 3 && WinPlan(packs, library, none, {}).songs.empty());

        // A theme, the page's song and training's songs each move on once a match; the stages' playlist only in a match that plays by it
        const auto options = *MusicOptionsFrom("music-options list.1=MIX/4:4,2:9:1,4:13 use.5=1 use.win-screen=1 order.win-screen=in-order theme.ryu=4:4,2:9:1 theme-order.ryu=in-order "
                                               "order.training=in-order");
        Turns turns(7);
        const auto match = [&](int mode, int first, int place) { return MusicOf(Facts(mode, first, kNecro), place, std::to_string(place)); };
        const auto plan = [&](const MatchMusic& m) { return MatchPlan(packs, library, chosen, options, m); };
        for (const Plan& known : {plan(match(kVersusMode, kRyu, 0)), plan(match(kVersusMode, kNecro, 5)), plan(match(kTrainingMode, kRyu, 0)), WinPlan(packs, library, chosen, options)}) turns.Sync(known);
        std::vector<SongRef> theme, win, training, stage;
        const auto begin = [&](const MatchMusic& m, std::vector<SongRef>& heard) {
            NextMatch(turns, plan(m));
            heard.push_back(*turns.Now(plan(m).turns));
            win.push_back(*turns.Now(kWinMusic));
        };
        begin(match(kVersusMode, kRyu, 0), theme), begin(match(kVersusMode, kRyu, 8), theme), begin(match(kOnlineMode, kRyu, 5), theme);
        CHECK(theme == std::vector<SongRef>({{4, 4, 0}, {2, 9, 1}, {4, 4, 0}}));
        CHECK(win[0] == SongRef({4, 4, 0}) && win[1] == SongRef({2, 9, 1}) && win[2] == SongRef({4, 13, 0}));
        const SongRef before = *turns.Now("list 1 shuffle");
        begin(match(kTrainingMode, kRyu, 5), training), begin(match(kParryTrainingMode, kRyu, 0), training), begin(match(kTrainingMode, kNecro, 3), training);
        CHECK(training == std::vector<SongRef>({{2, 9, 0}, {1, 9, 0}, {2, 9, 0}}) && *turns.Now("list 1 shuffle") == before && *turns.Now("theme ryu") == SongRef({4, 4, 0}));
        CHECK(win[3] == SongRef({4, 4, 0}));
        begin(match(kVersusMode, kNecro, 5), stage), begin(match(kVersusMode, kNecro, 5), stage);
        CHECK(stage[0] == before && stage[1] != stage[0] && win.size() == 8 && win[7] == SongRef({2, 9, 1}));
        // The normal song: nothing of the match's moves, the page's does
        CHECK(!plan(match(kVersusMode, kNecro, 1)).songs.empty() == false && NextMatch(turns, plan(match(kVersusMode, kNecro, 1))) && *turns.Now(kWinMusic) == SongRef({4, 13, 0}));
    }

    // The page's song in the game's list
    {
        const auto win = [](const std::vector<Song>& songs) { return *std::ranges::find(songs, kWinSong, &Song::id); };
        const Song own = win(game);
        // One in pieces goes round; its number and place stay
        const auto pieces = WithWinSong(game, packs, SongsOf(packs, {1, 0, 0}));
        CHECK(win(pieces).name == "ONE0_A" && win(pieces).kind == 1 && win(pieces).first == 1 && win(pieces).last == 4 && win(pieces).volume == 80 && win(pieces).id == 54 && win(pieces).place == -1);
        // One file that goes round by nature does; one that's heard once by nature is heard once, though a stage would have it go round
        const auto menu = WithWinSong(game, packs, SongsOf(packs, {1, 18, 0}));
        CHECK(win(menu).name == "ONEMENU" && win(menu).kind == 2 && SongsOf(packs, {kOtherSongs, 57, 0})[0].kind == 2);
        const auto once = WithWinSong(game, packs, SongsOf(packs, {kOtherSongs, 57, 0}));
        CHECK(win(once).name == "58_Conti" && win(once).kind == 0 && win(once).first == 0 && win(once).last == 0 && win(once).volume == 64);
        // Its own song chosen for it, and nothing chosen: as the game has it
        CHECK(WithWinSong(game, packs, SongsOf(packs, {kOtherSongs, 54, 0})) == game && WithWinSong(game, packs, {}) == game && win(game) == own);
        // Only that one changes
        for (size_t i = 0; i < game.size(); ++i) CHECK(game[i].id == kWinSong || pieces[i] == game[i]);
        // "WINNER" chosen for a stage is still the real one while the page has another song
        const auto both = WithWinSong(ChosenSongs(game, packs, MusicChoiceFrom("3=6:54")), packs, SongsOf(packs, {1, 0, 0}));
        const auto stage = std::ranges::find(both, 3, &Song::place);
        CHECK(stage->name == "55_Win" && stage->volume == 76 && stage[1].name == "55_Win" && win(both).name == "ONE0_A");
        // And back to the game's own when nothing is chosen any more
        CHECK(WithWinSong(ChosenSongs(game, packs, {}), packs, {}) == game);
        // A list without that song is left alone
        std::vector<Song> few(game.begin(), game.begin() + 10);
        CHECK(WithWinSong(few, packs, SongsOf(packs, {1, 0, 0})) == few);
    }

    // It goes on (only a song that goes round, with the number that is asked for), and who stops the page's song
    {
        CHECK(GoesOn(5, 5, true) && !GoesOn(5, 5, false) && !GoesOn(5, 6, true) && !GoesOn(5, 0x37, true));
        CHECK(!StopsAfterWin(kArcadeMode, true) && !StopsAfterWin(kVersusMode, true) && StopsAfterWin(kOnlineMode, true) && StopsAfterWin(kReplayMode, true));
        for (int mode = 0; mode < 8; ++mode) CHECK(!StopsAfterWin(mode, false));
    }

    std::printf(g_failed ? "%d failed\n" : "music_match_test: ok\n", g_failed);
    return g_failed != 0;
}
