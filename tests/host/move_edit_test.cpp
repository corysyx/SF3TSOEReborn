#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "colours/colour_editor.h"
#include "moves/move_editor.h"
#include "moves/new_moves.h"
#include "moves/plates.h"
#include "moves/versions.h"

using namespace sf3tsoereborn::moves;
using P = sf3tsoereborn::colours::Presses;

static int failed = 0;
#define CHECK(...) ((__VA_ARGS__) ? void() : (void)(++failed, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__)))

static const Move& Named(int fighter, std::string_view name)
{
    return *std::ranges::find_if(MovesOf(fighter), [&](const Move& move) { return name == move.name; });
}

static void List()
{
    CHECK(MovesOf(-1).empty() && MovesOf(20).empty());
    for (int fighter = 0; fighter < kFighterCount; ++fighter) {
        const auto moves = MovesOf(fighter);
        CHECK(moves.size() >= 6 && moves.size() <= 13);
        uint64_t places = 0;
        int supers = 0;
        for (const Move& move : moves) {
            CHECK((move.places == 0) == (move.choice != 0) && !(places & move.places) && !move.shots.empty());
            places |= move.places, supers += move.kind == Move::kSuper && !move.choice;
            std::istringstream words(move.motion);
            for (std::string word; words >> word;)
                CHECK(std::ranges::contains(std::initializer_list<std::string>{"d", "df", "f", "db", "b", "u", "P", "K", "PP", "PPP", "JUMP", "CHARGE", "360", "720"}, word));
        }
        CHECK(supers >= (fighter ? 3 : 2) && !(places & ((uint64_t(1) << 20) - 1)) && places < uint64_t(1) << 56);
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
    all[19][4] = {.used = true, .off = uint64_t(1) << 28, .name = "NO FLASH"};
    all[14][1] = {.used = true};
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
    CHECK(Pack(all).size() <= 1300);  // of what fits a greeting
    CHECK(Unpack("short") == Customs{} && Unpack(std::string(9, '\xFF')) == Customs{});

    const auto file = std::filesystem::temp_directory_path() / "move_edit_test" / "custom-moves.txt";
    std::filesystem::remove_all(file.parent_path());
    CHECK(LoadCustoms(file) == ReadyMade() && SaveCustoms(file, nameless) && LoadCustoms(file) == nameless);
    CHECK(SaveCustoms(file, {}) && LoadCustoms(file) == Customs{});  // emptied stays empty
    std::filesystem::remove_all(file.parent_path());
}

static void Motions()
{
    // The one it was made for: his tackle with the motion of his roll, which is off.
    Custom sean;
    const Move &tackle = Named(kSean, "SEAN TACKLE"), &roll = Named(kSean, "ROLL"), &smash = Named(kSean, "DRAGON SMASH"), &tornado = Named(kSean, "TORNADO");
    const Move &uppercut = Named(kSean, "SHORYUKEN"), &hadoken = Named(kSean, "HADOUKEN");
    Toggle(kSean, sean, roll);
    CHECK(PlanOf(kSean, sean).off == uint64_t(1) << 31 && PlanOf(kSean, sean).changes.empty());
    Trade(kSean, sean, tackle, roll);
    CHECK(&MotionOf(kSean, sean, tackle) == &roll && &MotionOf(kSean, sean, roll) == &tackle && ChangesOf(kSean, sean).motions == 1);
    const Plan plan = PlanOf(kSean, sean);
    CHECK(plan.off == uint64_t(1) << 28 && plan.changes == std::vector<Plan::Change>{{28, 31, 0}});
    Trade(kSean, sean, tackle, roll);
    CHECK(sean.motions == 0);
    // Super Arts and moves that he hasn't got have no motion to trade.
    CHECK(!CanTrade(kSean, sean, tackle, Named(kSean, "HADOU-BURST")) && !CanTrade(kSean, sean, tackle, hadoken) && !CanTrade(kSean, sean, tackle, tackle));
    CHECK(!CanTrade(kRyu, {}, Named(kRyu, "TATSUMAKI"), Named(kRyu, "AIR TATSUMAKI")) && !CanTrade(kAkuma, {}, Named(kAkuma, "TELEPORT"), Named(kAkuma, "TATSUMAKI")));
    // With another motion the Dragon Smash can stay beside the Shoryuken.
    Trade(kSean, sean, smash, tornado);
    Toggle(kSean, sean, uppercut);
    CHECK(Has(sean, smash) && Has(sean, uppercut) && !Has(sean, tornado));  // the tornado has the Smash's now
    Toggle(kSean, sean, uppercut);
    CHECK(!Has(sean, uppercut));
    // A new one that goes leaves its motion to who had it.
    Custom other;
    Toggle(kSean, other, hadoken);
    Trade(kSean, other, tackle, hadoken);
    CHECK(PlanOf(kSean, other).changes.size() == 2);
    Toggle(kSean, other, hadoken);
    CHECK(other == Custom{} && PlanOf(kSean, other) == Plan{});

    // However it's pressed about: every motion is somebody's, no two moves have the same, and it's the same after a trip to the file or the friend.
    uint32_t next = 7;
    const auto random = [&](size_t below) { next = next * 1103515245 + 12345; return size_t(next >> 16) % below; };
    for (int fighter = 0; fighter < kFighterCount; ++fighter) {
        Custom custom;
        custom.used = true;
        const auto moves = MovesOf(fighter);
        for (int i = 0; i < 4000; ++i) {
            const Move &one = moves[random(moves.size())], &two = moves[random(moves.size())];
            switch (random(3)) {
            case 0: Toggle(fighter, custom, one); break;
            case 1: if (Has(custom, one)) Trade(fighter, custom, one, two); break;
            default: if (Has(custom, one)) NextVersion(fighter, custom, one);
            }
            std::vector<std::string> on;
            uint64_t motions = 0;
            for (const Move& move : moves) {
                if (!CanMove(fighter, move)) continue;
                const uint64_t bit = uint64_t(1) << PlaceOf(fighter, MotionOf(fighter, custom, move));
                CHECK(!(motions & bit)), motions |= bit;
                if (Has(custom, move)) on.push_back(MotionOf(fighter, custom, move).motion);
                CHECK(!ShotsOf(fighter, custom, move).empty());
            }
            std::ranges::sort(on);
            CHECK(std::ranges::adjacent_find(on) == on.end());
            Customs all;
            all[size_t(fighter)][3] = custom;
            const Custom packed = Unpack(Pack(all))[size_t(fighter)][3], read = FromText(ToText(all))[size_t(fighter)][3];
            CHECK(PlanOf(fighter, packed) == PlanOf(fighter, custom) && packed == read && PlanOf(fighter, read) == PlanOf(fighter, custom));
        }
    }
}

static void Versions()
{
    Custom ryu;
    const Move &dragon = Named(kRyu, "SHORYUKEN"), &elbow = Named(kRyu, "JOUDAN SIDE KICK"), &air = Named(kRyu, "AIR TATSUMAKI");
    CHECK(OwnerOf(kRyu, ryu, dragon) == kRyu && !DonorOf(kRyu, ryu, dragon) && !OwnerOf(kRyu, ryu, elbow) && !OwnerOf(1, {}, MovesOf(1)[0]));
    NextVersion(kRyu, ryu, dragon);
    CHECK(DonorOf(kRyu, ryu, dragon) == kKen && PlanOf(kRyu, ryu).changes == std::vector<Plan::Change>{{28, 28, kKen}} && ChangesOf(kRyu, ryu).versions == 1);
    NextVersion(kRyu, ryu, air);
    CHECK(ShotsOf(kRyu, ryu, air)[0].picture == 864 && MovesOf(kKen)[3].shots[0].picture == 880);
    NextVersion(kRyu, ryu, dragon);
    CHECK(DonorOf(kRyu, ryu, dragon) == kAkuma);
    NextVersion(kRyu, ryu, dragon), NextVersion(kRyu, ryu, elbow);
    CHECK(!DonorOf(kRyu, ryu, dragon));
    CHECK(AboutVersion(kRyu, ryu, dragon) == "UP TO 1 - 1 - 2 HITS,  EX 2" && AboutVersion(kRyu, ryu, elbow).empty());
    Custom akuma;
    NextVersion(kAkuma, akuma, Named(kAkuma, "GOU SHORYUKEN")), NextVersion(kAkuma, akuma, Named(kAkuma, "GOU SHORYUKEN"));
    CHECK(AboutVersion(kAkuma, akuma, Named(kAkuma, "GOU SHORYUKEN")) == "UP TO 1 - 2 - 3 HITS,  NO EX");
    Custom sean;
    const Move& uppercut = Named(kSean, "SHORYUKEN");
    Toggle(kSean, sean, uppercut);
    CHECK(OwnerOf(kSean, sean, uppercut) == kKen && !DonorOf(kSean, sean, uppercut));
    NextVersion(kSean, sean, uppercut), NextVersion(kSean, sean, uppercut);
    CHECK(DonorOf(kSean, sean, uppercut) == kRyu && PlanOf(kSean, sean).changes == std::vector<Plan::Change>{{33, 33, kRyu}});
    CHECK(PictureOf(kSean, kRyu, 486) == 330 && PictureOf(kKen, kAkuma, 487) == 812 && PictureOf(kAkuma, kKen, 882) == 914 && PictureOf(kRyu, kKen, 693) == 693);
    // An older file, and one with nonsense
    const Customs old = FromText("12 1 20000000 2 OLD ONE\n2 1 0 0 =21:8 MINE\n2 2 0 0 =ffffffff:ff BAD\n2 3 0 0 =3:0\n");
    CHECK(old[kSean][0].name == "OLD ONE" && Has(old[kSean][0], uppercut) && old[kRyu][0].name == "MINE" && old[kRyu][0].versions == 8 && old[kRyu][1].motions == 0);
}

static void Menu()
{
    using Screen = MoveEditor::Screen;
    using Wish = MoveEditor::Wish;
    MoveEditor menu({}, kRyu);
    const auto press = [&](std::initializer_list<uint32_t> buttons) { Wish wish = Wish::kNothing; for (const uint32_t button : buttons) wish = menu.Press(button); return wish; };
    press({P::kUp, P::kUp});
    CHECK(menu.Fighter() == 0);
    press({P::kUp});
    CHECK(menu.Fighter() == 19);
    press({P::kDown, P::kDown, P::kDown, P::kA, P::kDown, P::kA});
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

    // Another motion, another version
    MoveEditor trade({}, kSean);
    for (const uint32_t button : {P::kA, P::kA, P::kX}) trade.Press(button);
    CHECK(trade.Trading() == &Named(kSean, "SEAN TACKLE") && trade.Shown() == &Named(kSean, "DRAGON SMASH"));
    for (const uint32_t button : {P::kUp, P::kA}) trade.Press(button);
    CHECK(!trade.Trading() && trade.Row() == 0 && &MotionOf(kSean, trade.Now(), Named(kSean, "SEAN TACKLE")) == &Named(kSean, "ROLL"));
    for (const uint32_t button : std::initializer_list<uint32_t>{P::kX, P::kUp | P::kDown, P::kB, P::kY}) trade.Press(button);
    CHECK(!trade.Trading() && trade.Row() == 0 && !trade.Notice().empty() && !trade.Now().versions);
    trade.Press(P::kBack);
    CHECK(trade.Now() == Custom{});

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

// Whose drawings a fighter is in, and whose hit it is, read from the game's memory
static void Owners()
{
    std::vector<uint8_t> memory(0x83500000);  // zeros take no real memory until touched
    uint8_t* const base = memory.data();
    const auto half = [&](uint32_t at, uint32_t v) { base[at] = uint8_t(v >> 8), base[at + 1] = uint8_t(v); };
    const auto word = [&](uint32_t at, uint32_t v) { half(at, v >> 16), half(at + 2, v); };
    constexpr uint32_t kFighter = 0x82F073C0, kThing = 0x83400000, kRecords = 0x820CCCF0, kRecordSize = 0x1C;
    const auto animation = [&](int fighter, uint32_t at) { return half(kFighter + 0x39C, uint32_t(fighter)), word(kFighter + 0x200, at), AnimationOwner(base, kFighter); };
    struct Range { uint32_t first, end; int owner; };
    for (const Range& r : {Range{0x82DE69E0, 0x82DE9130, kRyu}, Range{0x82DD14D0, 0x82DD3B80, kKen}, Range{0x82D79070, 0x82D7C5D0, kAkuma}, Range{0x82CC1580, 0x82CC3AD0, kAkuma}})
        for (const int fighter : {kRyu, kKen, kSean, kAkuma}) {
            const int expected = fighter == r.owner ? 0 : r.owner;
            CHECK(animation(fighter, r.first) == expected && animation(fighter, r.end - 8) == expected);
        }
    CHECK(animation(kRyu, 0x82DE9130) == kKen && animation(kKen, 0x82DE9130) == 0);  // Ryu's end is where Ken's start
    CHECK(animation(kSean, 0x82DD3B80) == 0 && animation(kSean, 0) == 0 && animation(1, 0x82DE9130) == 0);

    // What's thrown, by its record
    half(kThing + 6, 2), word(kThing + 0x390, kFighter), half(kFighter + 0x39C, kRyu);
    const auto thrown = [&](uint32_t record) { return word(kThing + 0x330, kRecords + kRecordSize * record), AttackOwner(base, kThing); };
    for (const uint32_t record : {0u, 7u, 8u, 39u, 44u, 113u, 122u, 127u, 132u, 243u}) CHECK(thrown(record) == 0);
    CHECK(thrown(40) == kKen && thrown(43) == kKen && thrown(114) == kAkuma && thrown(121) == kAkuma && thrown(128) == kAkuma && thrown(131) == kAkuma);
    word(kThing + 0x390, 0);
    CHECK(thrown(40) == 0);
    word(kThing + 0x390, kFighter), word(kThing + 0x330, 0);
    CHECK(AttackOwner(base, kThing) == 0);

    // His own move, with Ken's line
    half(kFighter + 6, 1), half(kFighter + 0x26, 4), half(kFighter + 0x28, 0x11), word(kFighter + 0x3C8, 0x82DF41BC);
    CHECK(AttackOwner(base, kFighter) == kKen);
    half(kFighter + 0x39C, kKen);
    CHECK(AttackOwner(base, kFighter) == 0);

    // The paths of somebody who isn't in the fight are brought in from the game's data; those that are there stay.
    constexpr uint32_t kPathList = 0x83372CC0, kData = 0x820F92B0;
    word(kData + 100 * uint32_t(kAkuma) + 96, 0x82D22064), word(kData + 100 * uint32_t(kKen) + 96, 0x82C6A910), word(kPathList + 4 * uint32_t(kKen), 0x82000004);
    BringFlightPaths(base, kAkuma), BringFlightPaths(base, kKen);
    CHECK(base[kPathList + 4 * kAkuma] == 0x82 && base[kPathList + 4 * kAkuma + 3] == 0x64 && base[kPathList + 4 * kKen + 3] == 0x04 && base[kPathList + 4 * kRyu] == 0);
}

int main()
{
    Owners();
    List(), Changing(), Motions(), Versions(), Keeping(), Menu();
    std::puts(failed ? "FAILED" : "ok");
    return failed != 0;
}
