// The hooks of the STAGE SELECT page (menu/stage_plate_hook.cpp) with a small stand-in for the game: what RANDOM draws on one PC and on two.

#include <algorithm>
#include <bit>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

#include <rex/hook.h>

#include "check.h"
#include "menu/red_moon.h"
#include "menu/stage_choice.h"
#include "online/play_online.h"
#include "rules/rules_hook.h"

extern "C" {
void sub_822DF760(PPCContext&, uint8_t*);
void sub_822DF960(PPCContext&, uint8_t*);
void sub_823700D8(PPCContext&, uint8_t*);
}

namespace {

using namespace sf3tsoereborn::menu;

constexpr uint32_t kStart = 0x82E00000, kRoom = 0x83440000 - kStart;
constexpr uint32_t kStage = 0x8343650A, kMode = 0x83435412, kDrawn = 0x83358A68, kStep = 0x83435DA0, kSharp = 0x82EFC698, kObject = 0x83000000;
constexpr uint8_t kArcade = 0, kVersus = 1, kOnline = 2;

std::vector<uint8_t> g_memory(kRoom);
uint8_t* const g_base = g_memory.data() - kStart;
uint32_t Word(uint32_t at) { return uint32_t(g_base[at]) << 24 | uint32_t(g_base[at + 1]) << 16 | uint32_t(g_base[at + 2]) << 8 | g_base[at + 3]; }
void Put(uint32_t at, uint32_t value) { for (int i = 0; i < 4; ++i) g_base[at + uint32_t(i)] = uint8_t(value >> (24 - 8 * i)); }

// The stand-in game
bool g_game_online = false, g_extras = true;
std::optional<sf3tsoereborn::online::TwoStages> g_shared;
std::mt19937 g_games_own(3);
std::vector<uint8_t> g_names;  // what the byte was each time the game drew the name
int g_games_draws = 0;

// As 0x8222D380: 20 numbers, and 17 becomes 18. Online from the number that both have, which then is the draw; on one PC from another generator.
uint8_t GamesDraw()
{
    ++g_games_draws;
    uint32_t raw = uint32_t(g_games_own()) >> 1;
    if (g_game_online) {
        raw = uint32_t(std::mt19937(Word(kDrawn))()) >> 1;
        Put(kDrawn, raw);
    }
    const uint8_t stage = uint8_t(raw % 20);
    return stage == 17 ? 18 : stage;
}

std::string Picked() { return PickedOldStage().value_or(""); }
uint8_t Decide()
{
    PPCContext ctx{};
    sub_822DF960(ctx, g_base);
    g_base[kStep] = 3;  // as 0x822DE4B0 does next
    return uint8_t(ctx.r3.u32);
}
std::vector<StageChoice> Choices(std::initializer_list<const char*> ids)
{
    std::vector<StageChoice> choices;
    for (const char* id : ids) choices.push_back({id, {"A", "B", "C"}});
    return choices;
}
uint8_t Kept(std::string_view id) { return KeepOldStage(NumberOf(id).value()); }
uint8_t NameShown()
{
    g_base[kObject + 4] = 1;
    PPCContext ctx{};
    ctx.r3.u64 = kObject;
    g_names.clear();
    sub_823700D8(ctx, g_base);
    CHECK(g_names.size() == 1);
    return g_names.empty() ? 0xFF : g_names[0];
}

// One PC: every stage of the page comes, about as often, none twice in a row, and the match is on what was drawn.
void OnOnePc()
{
    SetStageChoices(Choices({"san-francisco", "ng-hot-spring", "2i-sao-paulo"}));
    g_game_online = false, g_base[kMode] = kVersus, g_base[kStage] = kRandomStage;
    Put(kDrawn, 99);
    std::map<std::string, int> times;
    std::string before;
    for (int i = 0; i < 23 * 400; ++i) {
        const uint8_t stage = Decide();
        const std::string id = Picked(), name = id.empty() ? std::to_string(stage) : id;
        CHECK(g_base[kStage] == kRandomStage && Word(kDrawn) == 99);  // the page stays on RANDOM
        CHECK(stage < 20 && stage != 17 && (id.empty() || stage == (id == kRedMoon ? 14 : 13)));
        CHECK(name != before);
        before = name;
        ++times[name];
    }
    CHECK(times.size() == 23 && times.contains("3s-red-moon") && times.contains("san-francisco") && times.contains("ng-hot-spring") && times.contains("2i-sao-paulo") &&
          times.contains("13") && times.contains("14"));
    for (const auto& [name, often] : times) CHECK(often > 320 && often < 480);

    // Picked by hand, as before; and RANDOM doesn't give that one next
    for (int i = 0; i < 200; ++i) {
        g_base[kStage] = i % 2 ? Kept("ng-hot-spring") : 7;
        CHECK(Decide() == (i % 2 ? 13 : 7) && Picked() == (i % 2 ? "ng-hot-spring" : ""));
        g_base[kStage] = kRandomStage;
        const uint8_t stage = Decide();
        CHECK(i % 2 ? Picked() != "ng-hot-spring" : stage != 7 || !Picked().empty());
    }

    // Arcade and the like: the game's own, whatever the page had
    g_base[kMode] = kArcade, g_base[kStage] = kRandomStage;
    CHECK(Decide() == 5 && Picked().empty());
    g_base[kMode] = kVersus;
}

// Two PCs with other stages. Each knows its own and what the other said; the game's memory is the same on both, and wound back it gives the same again.
void OnTwoPcs()
{
    const auto mine = Choices({"san-francisco", "ng-hot-spring", "2i-sao-paulo", "2i-london"}), theirs = Choices({"ng-hot-spring", "2i-london", "ng-waterfall"});
    const uint64_t my_bits = StageBits(WithRedMoon(mine)), their_bits = StageBits(WithRedMoon(theirs));
    g_game_online = true, g_extras = true, g_base[kMode] = kOnline, g_base[kStage] = kRandomStage;
    std::set<std::string> seen;
    std::mt19937 random(5);
    for (int i = 0; i < 4000; ++i) {
        const uint32_t seed = uint32_t(random());  // the host's, sent to the other
        const auto one = [&](bool first) {
            SetStageChoices(first ? mine : theirs);
            g_shared = first ? sf3tsoereborn::online::TwoStages{my_bits, their_bits} : sf3tsoereborn::online::TwoStages{their_bits, my_bits};
            Put(kDrawn, seed);
            const uint8_t stage = Decide();
            return std::tuple(stage, Picked(), Word(kDrawn));
        };
        const auto here = one(true), again = one(true), there = one(false);
        CHECK(here == there && here == again && std::get<2>(here) != seed);
        const std::string& id = std::get<1>(here);
        CHECK(id.empty() || id == kRedMoon || id == "ng-hot-spring" || id == "2i-london");  // never one that somebody doesn't have
        CHECK(std::get<0>(here) < 20 && std::get<0>(here) != 17 && (id.empty() || std::get<0>(here) == (id == kRedMoon ? 14 : 13)));
        seen.insert(id.empty() ? std::to_string(std::get<0>(here)) : id);
    }
    CHECK(seen.size() == 22);  // the game's 19, the red moon and the two that both have

    // A ranked match, or a friend whose version has no such page: what the game drew, and nothing of ours
    for (const bool ranked : {true, false}) {
        g_extras = !ranked;
        if (!ranked) g_shared.reset();
        for (int i = 0; i < 300; ++i) {
            Put(kDrawn, uint32_t(i));
            const uint8_t ours = Decide();
            const uint32_t drawn = Word(kDrawn);
            CHECK(Picked().empty() && ours == (drawn % 20 == 17 ? 18 : drawn % 20));
        }
    }
    // The game drew from its other generator although it's a match online: no number that both have, so it's the game's stage
    g_extras = true, g_shared = sf3tsoereborn::online::TwoStages{my_bits, their_bits}, g_game_online = false;
    Put(kDrawn, 1234);
    const int draws = g_games_draws;
    const uint8_t stage = Decide();
    CHECK(Picked().empty() && stage < 20 && Word(kDrawn) == 1234 && g_games_draws == draws + 1);
    g_game_online = true;
}

// While the stage loads, the page has the name of what was drawn; before and afterwards RANDOM is RANDOM.
void TheName()
{
    SetStageChoices(Choices({"san-francisco"}));
    g_game_online = false, g_base[kMode] = kVersus, g_base[kStage] = kRandomStage, g_base[kStep] = 2;
    bool old = false, games = false;
    for (int i = 0; i < 200; ++i) {
        PPCContext ctx{};
        sub_822DF760(ctx, g_base);  // still picking
        CHECK(NameShown() == kRandomStage);
        const uint8_t stage = Decide();
        const uint32_t before = Word(kSharp);
        const uint8_t shown = NameShown();
        CHECK(g_base[kStage] == kRandomStage);
        if (Picked().empty()) {
            CHECK(shown == stage && Word(kSharp) == before + 1);
            games = true;
        } else {
            const PlateLines plate = Picked() == kRedMoon ? WithRedMoon({})[0].plate : PlateLines{"A", "B", "C"};
            CHECK(shown == kPlaceOfOldStages && Word(kSharp) == before + PlatePieces(plate).size());  // letter by letter
            old = true;
        }
        g_base[kStep] = 4;  // loaded: the page is over
        CHECK(NameShown() == kRandomStage);
        g_base[kStep] = 3;
        Put(kSharp, 0);
    }
    CHECK(old && games);
}

}  // namespace

extern "C" void __imp__sub_822DF760(PPCContext&, uint8_t*) {}
extern "C" void __imp__sub_822DF960(PPCContext& ctx, uint8_t* base)
{
    const uint8_t mode = base[kMode], kept = base[kStage];
    ctx.r3.u64 = mode != kVersus && mode != kOnline ? 5 : kept == kRandomStage ? GamesDraw() : kept;
}
extern "C" void __imp__sub_823700D8(PPCContext&, uint8_t* base)
{
    g_names.push_back(base[kStage]);
    const uint32_t count = Word(kSharp);
    Put(kSharp + 4 + 4 * count, 0), Put(kSharp, count + 1);
}

namespace sf3tsoereborn::online {
std::optional<TwoStages> SharedStages() { return g_shared; }
}  // namespace sf3tsoereborn::online
namespace sf3tsoereborn::rules {
bool ExtrasOnline() { return g_extras; }
}  // namespace sf3tsoereborn::rules

int main()
{
    OnOnePc();
    OnTwoPcs();
    TheName();
    if (!g_failed) std::printf("ok\n");
    return g_failed ? 1 : 0;
}
