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
        CHECK(moves.size() >= 6 && moves.size() <= 26);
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
        // The ones taken from somebody else are last, so that what players saved before there were any still means the same.
        const auto taken = std::ranges::find_if(moves, [&](const Move& move) { return move.choice && TakenFor(fighter, move.choice); });
        CHECK(std::ranges::is_sorted(moves.begin(), taken, {}, &Move::kind) && std::all_of(taken, moves.end(), [&](const Move& move) { return TakenFor(fighter, move.choice) != nullptr; }));
        CHECK(Movable(fighter).size() <= 9);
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
    CHECK(odd[kRyu][0].added == (kEveryMove | kDiveFlip | kTornado) && CountOf(kRyu, odd[kRyu][0]) == 5);

    Customs nameless = all;
    for (auto& fighter : nameless)
        for (Custom& each : fighter) each.name.clear();
    CHECK(Unpack(Pack(all)) == nameless && Pack(all).size() == 11 * 5 + 7 * 4);
    for (auto& fighter : all)
        for (Custom& each : fighter) each.used = true;
    CHECK(Pack(all).size() <= 1300);  // of what fits a greeting
    CHECK(Unpack("short") == Customs{} && Unpack(std::string(11, '\xFF')) == Customs{});

    const auto file = std::filesystem::temp_directory_path() / "move_edit_test" / "custom-moves.txt";
    std::filesystem::remove_all(file.parent_path());
    CHECK(LoadCustoms(file) == ReadyMade() && SaveCustoms(file, nameless) && LoadCustoms(file) == nameless);
    CHECK(SaveCustoms(file, {}) && LoadCustoms(file) == Customs{});  // emptied stays empty
    std::filesystem::remove_all(file.parent_path());
}

static void Motions()
{
    // The one it was made for: his tackle with the input of his roll, which is off.
    Custom sean;
    const Move &tackle = Named(kSean, "SEAN TACKLE"), &roll = Named(kSean, "ROLL"), &smash = Named(kSean, "DRAGON SMASH"), &tornado = Named(kSean, "TORNADO");
    const Move &uppercut = Named(kSean, "SHORYUKEN"), &hadoken = Named(kSean, "HADOUKEN");
    constexpr Input kBackPunch{kQuarterBack, false};
    Toggle(kSean, sean, roll);
    CHECK(PlanOf(kSean, sean).off == uint64_t(1) << 31 && PlanOf(kSean, sean).changes.empty());
    CHECK(!UserOf(kSean, sean, tackle, kBackPunch) && UserOf(kSean, {}, tackle, kBackPunch) == &roll);
    SetInput(kSean, sean, tackle, kBackPunch);
    CHECK(MotionOf(kSean, sean, tackle) == "d db b P" && ChangesOf(kSean, sean).motions == 1);
    CHECK(PlanOf(kSean, sean).off == uint64_t(1) << 31 && PlanOf(kSean, sean).changes == std::vector<Plan::Change>{{28, 28, 0, 0, kBackPunch}});
    Toggle(kSean, sean, roll);  // back again: the tackle is in its way
    CHECK(Has(sean, roll) && !Has(sean, tackle));
    Toggle(kSean, sean, tackle);
    CHECK(!Has(sean, roll) && Has(sean, tackle));
    SetInput(kSean, sean, tackle, {});
    CHECK(sean.inputs == 0);
    Custom both;
    SetInput(kSean, both, tackle, kBackPunch);
    CHECK(!Has(both, roll) && MotionOf(kSean, both, roll) == roll.motion);
    // Moves that he hasn't got have none to change, and a Super Art hasn't a special move's.
    Custom none;
    for (const Move* const move : {&Named(kSean, "HADOU-BURST"), &hadoken}) SetInput(kSean, none, *move, kBackPunch);
    CHECK(none == Custom{} && !CanMove(kAkuma, Named(kAkuma, "TELEPORT")));
    SetInput(kRyu, none, Named(kRyu, "AIR TATSUMAKI"), {kChargeUp, true});  // not in the air
    CHECK(none == Custom{});

    // The other two that it was made for: Remy's.
    Custom remy;
    SetInput(19, remy, Named(19, "RISING RAGE FLASH"), {kDragon, true});
    SetInput(19, remy, Named(19, "LIGHT OF VIRTUE HIGH"), {kQuarterForward, false});
    CHECK(MotionOf(19, remy, Named(19, "RISING RAGE FLASH")) == "f d df K" && MotionOf(19, remy, Named(19, "LIGHT OF VIRTUE HIGH")) == "d df f P" && remy.off == 0);
    CHECK(PlanOf(19, remy).changes == std::vector<Plan::Change>({{28, 28, 0, 0, {kDragon, true}}, {29, 29, 0, 0, {kQuarterForward, false}}}));

    // A Shoryuken motion has a Hadoken's in it when the stick rolls on, so it's looked for first.
    Custom ryu;
    SetInput(kRyu, ryu, Named(kRyu, "HADOUKEN"), {kQuarterForward, true}), SetInput(kRyu, ryu, Named(kRyu, "SHORYUKEN"), {kQuarterForward, false});
    SetInput(kRyu, ryu, Named(kRyu, "HADOUKEN"), {kDragon, false});
    const auto order = PlanOf(kRyu, ryu).changes;
    CHECK(order.size() == 2 && order[0] == (Plan::Change{28, 29, 0, 0, {kQuarterForward, false}}) && order[1] == (Plan::Change{29, 28, 0, 0, {kDragon, false}}));

    // Twelve's N.D.L. is two commands; with another input it's one.
    Custom twelve;
    SetInput(18, twelve, Named(18, "N.D.L."), {kDragon, true});
    CHECK(PlanOf(18, twelve).off == uint64_t(1) << 30 && PlanOf(18, twelve).changes == std::vector<Plan::Change>{{29, 29, 0, 0, {kDragon, true}}});

    // With another input the Dragon Smash can stay beside the Shoryuken.
    Custom two;
    SetInput(kSean, two, smash, {kQuarterBack, true});
    CHECK(!Has(two, tornado));
    Toggle(kSean, two, uppercut);
    CHECK(Has(two, smash) && Has(two, uppercut));
    Toggle(kSean, two, uppercut);
    CHECK(!Has(two, uppercut));
    // From before there was a list: the tackle and the roll traded, the Smash and the Tornado too.
    const Customs traded = FromText("12 1 80000000 0 =3254:0 OLD\n");
    CHECK(MotionOf(kSean, traded[kSean][0], tackle) != "" && traded[kSean][0].used);
    const Customs simple = FromText("12 1 80000000 0 =10005:0 OLD\n");
    CHECK(MotionOf(kSean, simple[kSean][0], tackle) == roll.motion && !Has(simple[kSean][0], roll));

    // However it's pressed about: no two moves have the same input, each is read at a place of its own, and it's the same after a trip to
    // the file or the friend.
    uint32_t next = 7;
    const auto random = [&](size_t below) { next = next * 1103515245 + 12345; return size_t(next >> 16) % below; };
    for (int fighter = 0; fighter < kFighterCount; ++fighter) {
        Custom custom;
        custom.used = true;
        const auto moves = MovesOf(fighter);
        for (int i = 0; i < 600; ++i) {
            const Move &one = moves[random(moves.size())], &two = moves[random(moves.size())];
            switch (random(3)) {
            case 0: Toggle(fighter, custom, one); break;
            case 1: SetInput(fighter, custom, one, {int(random(kOwnMotion + 2)) - 1, random(2) != 0}); break;
            default: if (Has(custom, one)) NextVersion(fighter, custom, one);
            }
            std::vector<std::string> on;
            for (const Move& move : moves) {
                if (!CanMove(fighter, move) && !(move.kind == Move::kSuper && (move.choice || fighter == 0))) continue;
                if (Has(custom, move)) on.push_back(MotionOf(fighter, custom, move));
                CHECK(!ShotsOf(fighter, custom, move).empty());
            }
            const Plan plan = PlanOf(fighter, custom);
            uint64_t slots = 0;
            for (const Plan::Change& change : plan.changes) {
                const uint64_t bit = uint64_t(1) << change.slot;
                CHECK(!(slots & bit) && !(plan.off & bit)), slots |= bit;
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
    {
        // Akuma's EX moves: Ryu's or Ken's, or none.
        Custom akuma;
        const Move &ryus = Named(kAkuma, "RYU'S EX MOVES"), &kens = Named(kAkuma, "KEN'S EX MOVES");
        CHECK(PlanOf(kAkuma, akuma).changes.empty());
        Toggle(kAkuma, akuma, ryus);
        CHECK(Has(akuma, ryus) && PlanOf(kAkuma, akuma).changes.size() == 4 && PlanOf(kAkuma, akuma).changes[0].ex == kRyu);
        Toggle(kAkuma, akuma, kens);
        CHECK(!Has(akuma, ryus) && Has(akuma, kens) && PlanOf(kAkuma, akuma).changes[0].ex == kKen && PlanOf(kAkuma, akuma).changes[0].donor == 0);
        Toggle(kAkuma, akuma, kens);
        CHECK(akuma == Custom{});
    }
    Custom ryu;
    const Move &dragon = Named(kRyu, "SHORYUKEN"), &elbow = Named(kRyu, "JOUDAN SIDE KICK"), &air = Named(kRyu, "AIR TATSUMAKI");
    CHECK(OwnerOf(kRyu, ryu, dragon) == kRyu && !DonorOf(kRyu, ryu, dragon) && !OwnerOf(kRyu, ryu, elbow) && !OwnerOf(1, {}, MovesOf(1)[0]));
    NextVersion(kRyu, ryu, dragon);
    CHECK(DonorOf(kRyu, ryu, dragon) == kKen && PlanOf(kRyu, ryu).changes == std::vector<Plan::Change>{{28, 28, kKen, 0, {}}} && ChangesOf(kRyu, ryu).versions == 1);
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
    Toggle(kAkuma, akuma, Named(kAkuma, "RYU'S EX MOVES"));
    CHECK(AboutVersion(kAkuma, akuma, Named(kAkuma, "GOU SHORYUKEN")) == "UP TO 1 - 2 - 3 HITS,  EX 4" && ExOf(kAkuma, akuma, Named(kAkuma, "GOU SHORYUKEN")) == kKen);
    CHECK(AboutVersion(kAkuma, akuma, Named(kAkuma, "TATSUMAKI")) == "UP TO 1 - 4 - 7 HITS,  EX 5");
    Custom sean;
    const Move& uppercut = Named(kSean, "SHORYUKEN");
    Toggle(kSean, sean, uppercut);
    CHECK(OwnerOf(kSean, sean, uppercut) == kKen && !DonorOf(kSean, sean, uppercut));
    NextVersion(kSean, sean, uppercut), NextVersion(kSean, sean, uppercut);
    CHECK(DonorOf(kSean, sean, uppercut) == kRyu && PlanOf(kSean, sean).changes == std::vector<Plan::Change>{{33, 33, kRyu, 0, {}}});
    CHECK(PictureOf(kSean, kRyu, 486) == 330 && PictureOf(kKen, kAkuma, 487) == 812 && PictureOf(kAkuma, kKen, 882) == 914 && PictureOf(kRyu, kKen, 693) == 693);
    // An older file, and one with nonsense
    const Customs old = FromText("12 1 20000000 2 OLD ONE\n2 1 0 0 =21:8 MINE\n2 2 0 0 =ffffffff:ff BAD\n2 3 0 0 =3:0\n");
    CHECK(old[kSean][0].name == "OLD ONE" && Has(old[kSean][0], uppercut) && old[kRyu][0].name == "MINE" && old[kRyu][0].versions == 8 && old[kRyu][1].inputs == 0);
}

static void Others()
{
    // Moves that somebody has none of
    Custom ken;
    const Move &smash = Named(kKen, "DRAGON SMASH"), &dive = Named(kKen, "DIVE FLIP"), &kick = Named(kKen, "RYUUBIKYAKU"), &tornado = Named(kKen, "TORNADO");
    Toggle(kKen, ken, smash);
    CHECK(Has(ken, smash) && !Has(ken, Named(kKen, "SHORYUKEN")) && PlanOf(kKen, ken).changes == std::vector<Plan::Change>({{29, 34, 0, 0, {}}, {34, 29, 0, 0, {}}}));  // looked for before his Hadouken, whose motion is in it
    SetInput(kKen, ken, smash, {kBackDragon, false});
    Toggle(kKen, ken, Named(kKen, "SHORYUKEN"));
    CHECK(Has(ken, smash) && Has(ken, Named(kKen, "SHORYUKEN")));
    Toggle(kKen, ken, tornado);
    CHECK(!Has(ken, Named(kKen, "TATSUMAKI")));
    // The Dive Flip's motion has the Ryuubikyaku's in it when the stick rolls on.
    Toggle(kKen, ken, dive), Toggle(kKen, ken, kick);
    const auto plan = PlanOf(kKen, ken);
    const auto at = [&](int place) { return *std::ranges::find(plan.changes, place, &Plan::Change::place); };
    CHECK(at(31).slot < at(33).slot);
    CHECK(TakenAt(kKen, 34)->donor == kSean && !TakenAt(kKen, 28) && !TakenFor(kAkuma, kDiveFlip));
    CHECK(LookOf(kKen, kSean, 485).redrawn && LookOf(kKen, kSean, 485).own == 262 && !LookOf(kRyu, kSean, 705).redrawn && LookOf(kRyu, kSean, 705).own == 705);
    CHECK(PictureOf(kAkuma, kSean, 705) == 801 && PictureOf(kSean, kRyu, 803) == 706 && PictureOf(kKen, kRyu, 803) == 803);
    for (const int fighter : {kRyu, kKen, kSean, kAkuma})
        for (const Move& move : MovesOf(fighter))
            if (move.choice && TakenFor(fighter, move.choice))
                for (const Shot& shot : ShotsOf(fighter, {}, move)) CHECK(shot.picture < 1000 || shot.picture >= kRedrawnShot);
}

// Super Arts of the other three, and Sean's new one
static void Supers()
{
    constexpr Input kForwardPunch{kDoubleForward, false}, kBackPunch{kDoubleBack, false}, kBackKick{kDoubleBack, true};
    Custom sean;
    const Move &smash = Named(kSean, "SHIN DRAGON SMASH"), &shin = Named(kSean, "SHIN SHORYUKEN"), &burst = Named(kSean, "HADOU-BURST");
    CHECK(IsShared(smash) && !IsShared(burst) && !CanMove(kSean, smash) && CanChange(kSean, smash) && CanChange(kSean, burst) && !IsShared(Named(kRyu, "SUPER TATSUMAKI")));
    Toggle(kSean, sean, smash);
    CHECK(Has(sean, smash) && InputOf(kSean, sean, smash) == kBackKick && HasOwnInput(kSean, sean, smash) && sean.super_inputs == 0);
    Toggle(kSean, sean, shin);  // each its own input, without asking
    CHECK(Has(sean, smash) && Has(sean, shin) && InputOf(kSean, sean, shin) == kBackPunch && MotionOf(kSean, sean, shin) == "d db b d db b P");
    CHECK(PlanOf(kSean, sean).supers.size() == 2 && PlanOf(kSean, sean).changes.empty());
    // His own ones stay in the list: with the same input the added one comes out, and only on the ground.
    SetInput(kSean, sean, smash, kForwardPunch);
    CHECK(Has(sean, burst) && MotionOf(kSean, sean, smash) == "d df f d df f P" && sean.off == 0);
    // Two added ones never have the same: swapped, or the other one goes.
    CHECK(UserOf(kSean, sean, shin, kForwardPunch) == &smash);
    SetInput(kSean, sean, shin, kForwardPunch);
    CHECK(!Has(sean, smash) && Has(sean, shin) && InputOf(kSean, sean, shin) == kForwardPunch && !(sean.super_inputs >> 18));
    // Not another motion.
    const Custom before = sean;
    SetInput(kSean, sean, shin, {kQuarterForward, false});
    CHECK(sean == before);

    // Ryu's Super Tatsumaki has one of the four too.
    Custom ryu;
    Toggle(kRyu, ryu, Named(kRyu, "SUPER TATSUMAKI")), Toggle(kRyu, ryu, Named(kRyu, "SHORYU-REPPA"));
    CHECK(Has(ryu, Named(kRyu, "SUPER TATSUMAKI")) && InputOf(kRyu, ryu, Named(kRyu, "SHORYU-REPPA")) == kBackPunch);

    // No more than four inputs, so no more than four at a time; nobody loses one by adding until then.
    for (const int fighter : {kRyu, kKen, kSean, kAkuma}) {
        Custom custom;
        custom.used = true;
        size_t added = 0;
        for (const Move& move : MovesOf(fighter)) {
            if (!IsShared(move)) continue;
            Toggle(fighter, custom, move);
            const Plan plan = PlanOf(fighter, custom);
            CHECK(Has(custom, move) && plan.supers.size() == std::min(++added, size_t(4)));
            uint64_t places = 0;
            std::vector<std::pair<int, bool>> inputs;
            for (const Plan::Super& super : plan.supers) {
                const Taken* const taken = TakenAt(fighter, super.place);
                CHECK(taken && taken->donor != fighter && taken->own >= 20 && taken->own < 23 && !(places >> super.place & 1));
                places |= uint64_t(1) << super.place, inputs.push_back({super.input.motion, super.input.kick});
            }
            for (const Move& own : MovesOf(fighter)) CHECK(!(places & own.places));
            std::ranges::sort(inputs);
            CHECK(std::ranges::adjacent_find(inputs) == inputs.end());
            Customs all;
            all[size_t(fighter)][2] = custom, all[size_t(fighter)][4] = custom, all[19][4].used = true;
            CHECK(Unpack(Pack(all)) == all && PlanOf(fighter, FromText(ToText(all))[size_t(fighter)][2]) == plan);
        }
        CHECK(added == (fighter == kKen ? 8 : fighter == kSean ? 9 : 7));
    }
    // The poses that only Ryu has, and Sean's own for the new one
    // The throw after the Dive Flip: over the other one, and down with him
    for (const int fighter : {kRyu, kKen, kSean})
        for (int picture = 989; picture <= 1001; ++picture) CHECK(LookOf(fighter, kAkuma, picture).redrawn);
    CHECK(LookOf(kKen, kAkuma, 988).own == 582 && !LookOf(kKen, kAkuma, 988).redrawn && !LookOf(kKen, kAkuma, 1002).redrawn && !LookOf(kAkuma, kAkuma, 998).redrawn);
    CHECK(PictureOf(kKen, kAkuma, 989) == 77 && PictureOf(kRyu, kAkuma, 995) == 83 && PictureOf(kSean, kAkuma, 998) == 647 && PictureOf(kKen, kAkuma, 1004) == 652 && PictureOf(kKen, kAkuma, 1007) == 330);
    CHECK(PictureOf(kKen, kRyu, 845) == 515 && PictureOf(kSean, kRyu, 847) == 692 && PictureOf(kAkuma, kRyu, 815) == 690 && PictureOf(kKen, kSean, 444) == 811);
    CHECK(ShotsOf(kSean, {}, smash)[0].picture == 960);
    // Cut off in the middle, or with nonsense
    CHECK(Unpack(std::string(1, char(kRyu * kSlots)) + std::string(12, '\x7F')) == Customs{});
    CHECK(!IsShared(*std::ranges::find(MovesOf(kRyu), uint32_t(kAirSuper), &Move::choice)));
}

// His own Super Arts, and what's done with the other kind of button
static void OwnSupers()
{
    constexpr Input kForwardKick{kDoubleForward, true}, kBackPunch{kDoubleBack, false}, kBackKick{kDoubleBack, true};
    const Move &burst = Named(kSean, "HADOU-BURST"), &cannon = Named(kSean, "SHORYU-CANNON"), &shin = Named(kSean, "SHIN SHORYUKEN");
    // The three may share an input, as only one of them is picked.
    Custom sean;
    sean.used = true;
    CHECK(!UserOf(kSean, sean, burst, OwnInput(cannon)));
    SetInput(kSean, sean, burst, kForwardKick), SetInput(kSean, sean, cannon, kForwardKick);
    CHECK(MotionOf(kSean, sean, burst) == "d df f d df f K" && MotionOf(kSean, sean, cannon) == "d df f d df f K" && Has(sean, burst) && Has(sean, cannon) && ChangesOf(kSean, sean).motions == 2);
    const Plan plan = PlanOf(kSean, sean);
    CHECK(plan.own_supers == std::vector<Plan::Super>({{20, kForwardKick}, {21, kForwardKick}}) && plan.supers.empty() && plan.changes.empty() && plan.turned == uint64_t(1) << 21);
    // With an added one both stay on, but only that one comes out: it says so.
    Custom more = sean;
    Toggle(kSean, more, shin);  // finds one that nobody has
    CHECK(!ClashOf(kSean, sean, more, shin) && MotionOf(kSean, more, shin) == "d db b d db b K");
    Custom same = more;
    SetInput(kSean, same, shin, kForwardKick);
    const Clash clash = ClashOf(kSean, more, same, shin);
    CHECK(clash && !clash.off && clash.wins == &shin && clash.hidden == std::vector<const Move*>({&burst, &cannon}) && Has(same, burst) && UserOf(kSean, more, shin, kForwardKick) == &burst);
    same = more;
    SetInput(kSean, same, burst, kBackKick);
    CHECK(ClashOf(kSean, more, same, burst).wins == &shin && ClashOf(kSean, more, same, burst).hidden == std::vector<const Move*>{&burst});
    // Ryu's own Super Tatsumaki comes after his picked one.
    Custom ryu;
    const Move &spin = Named(kRyu, "SUPER TATSUMAKI"), &denjin = Named(kRyu, "DENJIN HADOUKEN");
    Toggle(kRyu, ryu, spin);
    Custom other = ryu;
    SetInput(kRyu, other, denjin, kBackKick);
    CHECK(ClashOf(kRyu, ryu, other, denjin).wins == &denjin && ClashOf(kRyu, ryu, other, denjin).hidden == std::vector<const Move*>{&spin});
    // Gill always has both of his.
    Custom gill;
    const Move &meteor = Named(0, "METEOR STRIKE"), &wing = Named(0, "SERAPHIC WING");
    CHECK(UserOf(0, gill, meteor, kForwardKick) == &wing);
    SetInput(0, gill, meteor, kForwardKick);
    CHECK(Has(gill, meteor) && !Has(gill, wing));

    // A motion that others can't have stays, with the other button. Several buttons can't be changed.
    Custom one;
    SetInput(6, one, Named(6, "GIGAS BREAKER"), {kOwnMotion, true});
    CHECK(MotionOf(6, one, Named(6, "GIGAS BREAKER")) == "720 K" && PlanOf(6, one).own_supers == std::vector<Plan::Super>{{20, {kOwnMotion, true}}});
    one = {};
    SetInput(0, one, Named(0, "MOONSAULT KNEE DROP"), {kOwnMotion, false});
    CHECK(MotionOf(0, one, Named(0, "MOONSAULT KNEE DROP")) == "f d b P" && PlanOf(0, one).changes == std::vector<Plan::Change>{{29, 29, 0, 0, {kOwnMotion, false}}});
    SetInput(0, one, Named(0, "MOONSAULT KNEE DROP"), {kOwnMotion, true});
    CHECK(one == Custom{});
    SetInput(7, one, Named(7, "KASUMI-SUZAKU"), kForwardKick), SetInput(7, one, Named(7, "KASUMI-SUZAKU"), kBackKick);  // in the air: only the button
    CHECK(MotionOf(7, one, Named(7, "KASUMI-SUZAKU")) == "JUMP d df f d df f K");
    for (const char* const name : {"TELEPORT", "RAGING DEMON", "GROUND SMASH"}) CHECK(!CanChange(kAkuma, Named(kAkuma, name)) && MotionsOf(kAkuma, Named(kAkuma, name)).empty());
    CHECK(MotionsOf(15, Named(15, "LIGHTNING LEGS")).size() == size_t(kMotions));
    // In both of its places: on the ground and in the air
    Custom akuma;
    SetInput(kAkuma, akuma, Named(kAkuma, "MESSATSU-GOUHADOU"), kForwardKick);
    CHECK(PlanOf(kAkuma, akuma).own_supers.size() == 2);

    // The ones that go by a button while they run. A Denjin of somebody else's goes by punches too, also when a kick is its first input.
    Custom tackle;
    SetInput(kSean, tackle, Named(kSean, "SEAN TACKLE"), {kHalfForward, true});
    CHECK(PlanOf(kSean, tackle).turned == uint64_t(1) << 28);
    SetInput(kSean, tackle, Named(kSean, "SEAN TACKLE"), {kQuarterBack, false});
    CHECK(!PlanOf(kSean, tackle).turned);
    Custom lent;
    Toggle(kSean, lent, Named(kSean, "DENJIN HADOUKEN"));
    CHECK(InputOf(kSean, lent, Named(kSean, "DENJIN HADOUKEN")).kick && PlanOf(kSean, lent).turned == uint64_t(1) << 24);

    // Kept, sent, and read from what was saved before there were any
    Customs all;
    all[kSean][0] = more, all[6][1] = {.used = true}, all[kAkuma][2] = akuma, all[kAkuma][2].used = true;
    SetInput(6, all[6][1], Named(6, "GIGAS BREAKER"), {kOwnMotion, true}), SetInput(6, all[6][1], Named(6, "HAMMER FRENZY"), kBackPunch);
    CHECK(all[6][1].own_supers && Unpack(Pack(all)) == all && FromText(ToText(all)) == all);
    const Customs old = FromText("12 1 20000000 2 ~0:0 OLD\n12 2 0 100 ~0:0:1 OLDER\n");
    CHECK(old[kSean][0].used && old[kSean][0].name == "OLD" && Has(old[kSean][0], Named(kSean, "SHORYUKEN")) && old[kSean][1].own_supers == 0 && old[kSean][1].name == "OLDER" && Has(old[kSean][1], shin));
    CHECK(FromText("7 1 0 0 ~0:0:0:ff ODD\n")[7][0].own_supers == (3 << 2 | 3 << 4));  // not twice back in the air
}

// Akuma's two in the air: the second one is told from the first wherever the game put them.
static void Fireballs()
{
    constexpr uint32_t kThings = 0x8338B680, kSize = 0x700, kRecords = 0x820CCCF0;
    std::vector<uint8_t> memory(0x83500000);  // zeros take no real memory until touched
    const auto half = [&](uint32_t at, uint32_t value) { memory[at] = uint8_t(value >> 8), memory[at + 1] = uint8_t(value); };
    const auto word = [&](uint32_t at, uint32_t value) { half(at, value >> 16), half(at + 2, value & 0xFFFF); };
    const auto put = [&](int place, uint32_t record, bool started, uint32_t left) {
        const uint32_t at = kThings + kSize * uint32_t(place);
        memory[at] = 1, half(at + 8, 13), half(at + 0x24, started), word(at + 0x330, kRecords + 0x1C * record), word(at + 0x390, 0x82F073C0), half(at + 0x398, uint32_t(kAkuma)), word(at + 0x98, left);
        return at;
    };
    for (const auto& [first, second] : {std::pair{10, 11}, {11, 10}, {127, 0}, {0, 127}}) {
        std::fill_n(memory.begin() + kThings, 128 * kSize, uint8_t(0));
        put(64, 115, true, 40);  // an older one
        const uint32_t one = put(first, 115, false, 60), two = put(second, 115, false, 60);
        CHECK(!IsSecondFireball(memory.data(), one));
        half(one + 0x24, 1);  // the game starts them in the order that they were made
        CHECK(IsSecondFireball(memory.data(), two));
    }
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
    CHECK(menu.Fighter() == kRyu && menu.Slot() == 1 && menu.On() == Screen::kMoves && menu.Rows().size() == 9 && menu.New().size() == 12);
    CHECK(press({P::kB}) == Wish::kNothing && menu.On() == Screen::kSlots && !menu.At(1).used);  // nothing done, nothing made
    press({P::kA, P::kA});  // his Hadouken off
    CHECK(!Has(menu.Now(), Named(kRyu, "HADOUKEN")) && menu.Rows().size() == 9);
    press({P::kUp});
    CHECK(menu.OnAdd() && !menu.Shown());
    press({P::kA});
    CHECK(menu.On() == Screen::kAdd && menu.Shown() == &Named(kRyu, "AIR HADOUKEN"));
    press({P::kA});
    CHECK(menu.On() == Screen::kMoves && menu.Shown() == &Named(kRyu, "AIR HADOUKEN") && menu.Rows().size() == 10 && menu.New().size() == 11);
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

    // Another input: the tackle gets the roll's, which first asks what to do with the roll.
    MoveEditor input({}, kSean);
    const Move &tackle = Named(kSean, "SEAN TACKLE"), &roll = Named(kSean, "ROLL");
    const auto push = [&](std::initializer_list<uint32_t> buttons) { for (const uint32_t button : buttons) input.Press(button); };
    push({P::kA, P::kA, P::kX});
    CHECK(input.On() == Screen::kInput && input.Changing() == &tackle && input.Shown() == &tackle && input.InputRow() == 4 && !input.Kick());
    push({P::kUp, P::kUp, P::kUp, P::kA});
    CHECK(input.Asks() && input.Asks()->clash.off == &roll && !input.Asks()->yes && input.Asks()->motion == roll.motion && input.On() == Screen::kInput);
    push({P::kA});  // no
    CHECK(!input.Asks() && input.On() == Screen::kInput && input.Now() == Custom{});
    push({P::kA, P::kDown, P::kB});
    CHECK(!input.Asks() && input.Now() == Custom{});
    push({P::kA, P::kDown, P::kA});
    CHECK(input.On() == Screen::kMoves && !Has(input.Now(), roll) && MotionOf(kSean, input.Now(), tackle) == roll.motion && input.Shown() == &tackle);
    push({P::kX});
    CHECK(input.InputRow() == 1);
    // The same with a kick is in nobody's way.
    push({P::kDown, P::kDown, P::kDown, P::kRight, P::kA});
    CHECK(input.On() == Screen::kMoves && !input.Asks() && MotionOf(kSean, input.Now(), tackle) == "b db d df f K");
    push({P::kX, P::kY});
    CHECK(input.On() == Screen::kMoves && input.Now().inputs == 0);
    // Adding a move, and putting one back, with an input that's used
    const Move &uppercut = Named(kSean, "SHORYUKEN"), &smash = Named(kSean, "DRAGON SMASH"), &burst = Named(kSean, "HADOU-BURST");
    const auto go = [&](const Move& to) { for (int i = 0; i < 60 && input.Shown() != &to; ++i) push({P::kDown}); };
    const Custom before = input.Now();
    while (!input.OnAdd()) push({P::kDown});
    push({P::kA}), go(uppercut), push({P::kA});
    CHECK(input.Asks() && input.Asks()->clash.off == &smash && input.On() == Screen::kAdd && input.Now() == before);
    push({P::kUp, P::kA});
    CHECK(input.On() == Screen::kMoves && input.Shown() == &uppercut && !Has(input.Now(), smash));
    go(smash), push({P::kA});
    CHECK(input.Asks() && input.Asks()->clash.off == &uppercut && !Has(input.Now(), smash));
    push({P::kDown, P::kA});
    CHECK(Has(input.Now(), smash) && !Has(input.Now(), uppercut) && input.On() == Screen::kMoves);
    // His own Super Art
    go(burst), push({P::kX});
    CHECK(input.On() == Screen::kInput && input.Motions().size() == 2);
    push({P::kRight, P::kA});
    CHECK(!input.Asks() && MotionOf(kSean, input.Now(), burst) == "d df f d df f K");
    push({P::kBack});
    CHECK(input.Now() == Custom{});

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

// Whose move it is, from what the game keeps for a fighter
void WhoseMove()
{
    using namespace sf3tsoereborn::moves;
    std::vector<uint8_t> fighter(0x474);
    const auto put = [&](uint32_t at, uint32_t value) { fighter[at] = uint8_t(value >> 8), fighter[at + 1] = uint8_t(value); };
    const auto is = [&](int number, uint32_t state, uint32_t move, uint32_t line) { put(0x39C, uint32_t(number)), put(0x26, state), put(0x28, move), put(0x3C8, line >> 16), put(0x3CA, line); };
    constexpr uint32_t kAirNumber = 25, kSeansExKick = 0x82DF428E, kDiveFlipLine = 0x82DF44AA, kOwnThrow = 0x82DF3820;
    is(kKen, 4, kAirNumber, kSeansExKick);
    CHECK(DonorNow(fighter.data(), 0) == kSean && !InAirHadoken(fighter.data(), 0));  // he hung in the air as this was taken for an air Hadoken
    is(kKen, 4, kAirNumber, 0x8350F800);
    CHECK(!DonorNow(fighter.data(), 0) && InAirHadoken(fighter.data(), 0));
    for (const int number : {kRyu, kKen, kSean}) {
        is(number, 2, 1, kDiveFlipLine);
        CHECK(DonorNow(fighter.data(), 0) == kAkuma);  // the throw after the Dive Flip
        is(number, 2, 1, kOwnThrow);
        CHECK(!DonorNow(fighter.data(), 0));
        is(number, 0, 1, kDiveFlipLine);
        CHECK(!DonorNow(fighter.data(), 0));
    }
    // Sean's Shin Dragon Smash is Ryu's until it becomes his own Dragon Smash (move 24), whichever animation he's in. Out of a landing or an
    // attack of his own he's still in one of his own animations as it starts: it was taken for the end then, and he hung in the air.
    constexpr uint32_t kSmashLine = 0x82DF3AAE, kShinShoryuken = 20, kOwnDragonSmash = 24, kAnimation = 0x200;
    for (const uint32_t animation : {0x82D9699Cu, 0x82DC5DE0u, 0x82DE8C90u, 0x82CE7974u}) {  // a landing and an attack of his own, Ryu's, a kick
        put(kAnimation, animation >> 16), put(kAnimation + 2, animation);
        is(kSean, 4, kShinShoryuken, kSmashLine);
        CHECK(DonorNow(fighter.data(), 0) == kRyu);
        is(kSean, 4, kOwnDragonSmash, kSmashLine);
        CHECK(!DonorNow(fighter.data(), 0));
    }
    // A Super Art cancelled into somebody else's right after its first hit: the move is Ken's, the animation still Ryu's. To go on in it
    // the game needs Ryu's tables, for Ryu himself his own; with Ken's it read outside of them.
    constexpr uint32_t kKensSuper = 0x82DF4180, kRyusHits = 0x82DE8F28, kStanding = 0x82CE7974;
    put(kAnimation, kRyusHits >> 16), put(kAnimation + 2, kRyusHits & 0xFFFF);
    is(kSean, 4, kShinShoryuken, kKensSuper);
    CHECK(DonorNow(fighter.data(), 0) == kKen && GoesOnAs(fighter.data(), 0) == kRyu);
    is(kRyu, 4, kShinShoryuken, kKensSuper);
    CHECK(DonorNow(fighter.data(), 0) == kKen && GoesOnAs(fighter.data(), 0) == 0);
    put(kAnimation, kStanding >> 16), put(kAnimation + 2, kStanding & 0xFFFF);  // not one of the four's attacks: the move's owner, as before
    CHECK(GoesOnAs(fighter.data(), 0) == kKen);
}

int main()
{
    WhoseMove();
    Owners();
    List(), Changing(), Motions(), Versions(), Others(), Supers(), OwnSupers(), Fireballs(), Keeping(), Menu();
    std::puts(failed ? "FAILED" : "ok");
    return failed != 0;
}
