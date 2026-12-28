#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "colours/colour_editor.h"
#include "moves/move_editor.h"
#include "moves/new_moves.h"
#include "moves/plates.h"

using namespace sf3tsoereborn::moves;
using P = sf3tsoereborn::colours::Presses;

static int failed = 0;
#define CHECK(x) ((x) ? void() : (void)(++failed, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

static const Move& Named(int fighter, std::string_view name)
{
    return *std::ranges::find_if(MovesOf(fighter), [&](const Move& move) { return name == move.name; });
}

static void List()
{
    CHECK(MovesOf(0).empty() && MovesOf(-1).empty() && MovesOf(20).empty());
    for (int fighter = 1; fighter < kFighterCount; ++fighter) {
        const auto moves = MovesOf(fighter);
        CHECK(moves.size() >= 7 && moves.size() <= 13);
        uint64_t places = 0;
        int supers = 0;
        for (const Move& move : moves) {
            CHECK((move.places == 0) == (move.choice != 0) && !(places & move.places) && !move.shots.empty());
            places |= move.places, supers += move.kind == Move::kSuper && !move.choice;
            std::istringstream words(move.motion);
            for (std::string word; words >> word;)
                CHECK(std::ranges::contains(std::initializer_list<std::string>{"d", "df", "f", "db", "b", "u", "P", "K", "PP", "PPP", "JUMP", "CHARGE", "360", "720"}, word));
        }
        CHECK(supers >= 3 && !(places & ((uint64_t(1) << 20) - 1)) && places < uint64_t(1) << 56);
        CHECK(std::ranges::is_sorted(moves, {}, [](const Move& move) { return move.kind == Move::kSuper ? 1 : move.kind == Move::kEffect ? 2 : 0; }));
    }
}

static void Changing()
{
    Custom ryu;
    const int all = CountOf(kRyu, ryu);
    CHECK(all == 8 && ChangesOf(kRyu, ryu).off == 0);
    Toggle(kRyu, ryu, Named(kRyu, "HADOUKEN"));
    CHECK(ryu.off == uint64_t(1) << 29 && CountOf(kRyu, ryu) == all - 1);
    Toggle(kRyu, ryu, Named(kRyu, "AIR SHINKUU"));
    CHECK(ryu.added == kAirSuper && CountOf(kRyu, ryu) == all && ChangesOf(kRyu, ryu).added == 1);
    Toggle(kRyu, ryu, Named(kRyu, "HADOUKEN"));
    CHECK(ryu.off == 0);

    Custom sean;
    const Move &smash = Named(kSean, "DRAGON SMASH"), &uppercut = Named(kSean, "SHORYUKEN");
    Toggle(kSean, sean, uppercut);
    CHECK(Has(sean, uppercut) && !Has(sean, smash));
    Toggle(kSean, sean, smash);
    CHECK(!Has(sean, uppercut) && Has(sean, smash));

    CHECK(Clean("  air  ryu!! 2 forever") == "AIR  RYU 2" && Clean("***").empty() && Clean("A         B") == "A");
    CHECK(NameOf(ryu, 2) == "CUSTOM 3");
}

static void Keeping()
{
    Customs all = ReadyMade();
    CHECK(all[kRyu][0].added == kEveryMove && all[kKen][0].added == 3 && all[kSean][0].off == uint64_t(1) << 29 && !all[1][0].used);
    all[19][4] = {true, uint64_t(1) << 28, 0, "NO FLASH"};
    all[14][1] = {true, 0, 0, ""};
    CHECK(FromText(ToText(all)) == all);
    CHECK(FromText("nonsense\n2 9 0 0 X\n0 1 0 0 GILL\n2 1 ffffffffffffffff ff bad;name\n")[kRyu][0].name == "BADNAME");
    const Customs odd = FromText("2 1 ffffffffffffffff ff X\n");
    CHECK(odd[kRyu][0].added == kEveryMove && CountOf(kRyu, odd[kRyu][0]) == 3);

    Customs nameless = all;
    for (auto& fighter : nameless)
        for (Custom& each : fighter) each.name.clear();
    CHECK(Unpack(Pack(all)) == nameless && Pack(all).size() == 9 * 5);
    for (auto& fighter : all)
        for (Custom& each : fighter) each.used = true;
    CHECK(Pack(all).size() <= 1300);
    CHECK(Unpack("short") == Customs{} && Unpack(std::string(9, '\xFF')) == Customs{} && Unpack(std::string(9, '\0')) == Customs{});

    const auto file = std::filesystem::temp_directory_path() / "move_edit_test" / "custom-moves.txt";
    std::filesystem::remove_all(file.parent_path());
    CHECK(LoadCustoms(file) == ReadyMade() && SaveCustoms(file, nameless) && LoadCustoms(file) == nameless);
    CHECK(SaveCustoms(file, {}) && LoadCustoms(file) == Customs{});  // emptied stays empty
    std::filesystem::remove_all(file.parent_path());
}

static void Menu()
{
    using Screen = MoveEditor::Screen;
    using Wish = MoveEditor::Wish;
    MoveEditor menu({}, kRyu);
    const auto press = [&](std::initializer_list<uint32_t> buttons) { Wish wish = Wish::kNothing; for (const uint32_t button : buttons) wish = menu.Press(button); return wish; };
    press({P::kUp, P::kUp});
    CHECK(menu.Fighter() == 19);
    press({P::kDown, P::kDown, P::kA, P::kDown, P::kA});
    CHECK(menu.Fighter() == kRyu && menu.Slot() == 1 && menu.On() == Screen::kMoves && menu.Rows().size() == 8 && menu.New().size() == 4);
    CHECK(press({P::kB}) == Wish::kNothing && menu.On() == Screen::kSlots && !menu.At(1).used);  // nothing done, nothing made
    press({P::kA, P::kA});  // his Hadouken off
    CHECK(!Has(menu.Now(), Named(kRyu, "HADOUKEN")) && menu.Rows().size() == 8);
    press({P::kUp});
    CHECK(menu.OnAdd() && !menu.Shown());
    press({P::kA});
    CHECK(menu.On() == Screen::kAdd && menu.Shown() == &Named(kRyu, "AIR HADOUKEN"));
    press({P::kA});
    CHECK(menu.On() == Screen::kMoves && menu.Shown() == &Named(kRyu, "AIR HADOUKEN") && menu.Rows().size() == 9 && menu.New().size() == 3);
    CHECK(press({P::kB}) == Wish::kNothing && menu.On() == Screen::kName);
    press({P::kA, P::kRight, P::kA, P::kY, P::kA, P::kX, P::kA});
    CHECK(menu.Typed() == "AB B");
    press({P::kLeft, P::kUp, P::kLeft, P::kLeft});
    CHECK(menu.Letter() >= 30);
    CHECK(press({P::kStart}) == Wish::kSave && menu.On() == Screen::kSlots && menu.At(1).used && menu.At(1).name == "AB B");
    menu.Saved(true);
    CHECK(menu.Notice() == "SAVED");
    // Copy, paste, rename, empty
    CHECK(press({P::kBack, P::kDown, P::kStart}) == Wish::kSave && menu.At(2).off == menu.At(1).off && menu.Title() == "CUSTOM 3");
    CHECK(press({P::kStart}) == Wish::kNothing);
    press({P::kY, P::kDown, P::kDown, P::kDown, P::kRight, P::kRight});
    for (int i = 0; i < 12; ++i) press({P::kA});
    CHECK(menu.Typed().size() == kLongestName);
    CHECK(press({P::kB}) == Wish::kNothing && menu.On() == Screen::kSlots && menu.At(2).name.empty());
    CHECK(press({P::kX}) == Wish::kNothing && menu.AsksToEmpty() && press({P::kB}) == Wish::kNothing && menu.At(2).used && menu.On() == Screen::kSlots);
    CHECK(press({P::kX, P::kX}) == Wish::kSave && !menu.At(2).used);
    CHECK(press({P::kUp, P::kA, P::kBack, P::kB}) == Wish::kSave && menu.At(1).off == 0 && menu.At(1).added == 0 && menu.At(1).used);
    CHECK(press({P::kB, P::kB}) == Wish::kClose);

    // Every letter can be reached and nothing falls out of the grid
    MoveEditor names({}, 1);
    for (const uint32_t button : {P::kA, P::kA, P::kA, P::kB}) names.Press(button);
    uint32_t next = 1;
    std::vector<bool> seen(MoveEditor::kSpace + 1);
    for (int i = 0; i < 3000; ++i) {
        next = next * 1103515245 + 12345;
        names.Press(1u << (next >> 16 & 3));
        CHECK(names.Letter() >= 0 && names.Letter() <= MoveEditor::kSpace);
        seen[size_t(names.Letter())] = true;
    }
    CHECK(std::ranges::all_of(seen, [](bool each) { return each; }));
}

int main()
{
    List(), Changing(), Keeping(), Menu();
    std::puts(failed ? "FAILED" : "ok");
    return failed != 0;
}
