#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <random>
#include <set>

#include "check.h"
#include "menu/red_moon.h"
#include "menu/stage_choice.h"
#if __has_include("menu/old_stages_list.h")
#include "menu/old_stages_list.h"
#endif

using namespace sf3tsoereborn::menu;

namespace {

// The game's own step (0x8223D008 and 0x8223CF60), as it came out when its code was run: from RANDOM to 0 or 19, and leaving out 17
uint8_t GamesStep(uint8_t now, bool right)
{
    if (now == kRandomStage) return right ? 0 : 19;
    if (right) return now == 19 ? kRandomStage : now == 16 ? 18 : uint8_t(now + 1);
    return now == 0 ? kRandomStage : now == 18 ? 16 : uint8_t(now - 1);
}
uint8_t Step(uint8_t now, bool right, uint64_t there)
{
    return StepAfter(now, right, GamesStep(StepBefore(now, right, there).before, right), there);
}
uint8_t Kept(std::string_view id) { return KeepOldStage(NumberOf(id).value()); }

void Numbers()
{
    // They go between PCs of the same version and later ones: these may never change.
    CHECK(NumberOf("ng-new-york-alley") == 0 && NumberOf("ng-burning-ruins") == 17 && NumberOf("2i-new-york-roof") == 18 && NumberOf("san-francisco") == 19 &&
          NumberOf("2i-fuji-retreat") == 32 && NumberOf(kRedMoon) == 33 && !NumberOf("") && !NumberOf("mars"));
#if __has_include("menu/old_stages_list.h")
    // The list of what can be made has the same ones, and the page has letters for all of their names.
    for (const OldStage& stage : OldStages()) {
        CHECK(NumberOf(stage.id) == stage.number && stage.number != 33 && GamesStageFor(stage.number) == kPlaceOfOldStages);
        for (const std::string_view line : stage.lines) CHECK(CanWrite(line));
    }
#endif
    CHECK(StageBits({}) == 0 && StageBits({{"san-francisco", {}}, {"mars", {}}, {"2i-fuji-retreat", {}}}) == 0x100080000);
    CHECK(!IsOldStage(kRandomStage) && !IsOldStage(kPlaceOfOldStages) && IsOldStage(KeepOldStage(0)) && IsOldStage(KeepOldStage(62)) && KeepOldStage(62) < 0x80 && !IsOldStage(0xFF));
}

void AroundThePage()
{
    const uint64_t there = StageBits({{"ng-hot-spring", {}}, {"san-francisco", {}}, {"2i-sao-paulo", {}}});
    std::vector<uint8_t> right{kRandomStage}, left{kRandomStage};
    for (int i = 0; i < 23; ++i) right.push_back(Step(right.back(), true, there)), left.push_back(Step(left.back(), false, there));
    const std::vector<uint8_t> wanted{20, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 19, Kept("san-francisco"), Kept("2i-sao-paulo"), Kept("ng-hot-spring"), 20};
    CHECK(right == wanted);
    std::ranges::reverse(left);
    CHECK(left == wanted);

    // Without any it's the game's page, and one that's gone from the list leads to RANDOM.
    for (const bool way : {false, true}) {
        for (uint8_t now = 0; now <= 20; ++now)
            if (now != 17) CHECK(Step(now, way, 0) == GamesStep(now, way) && StepBefore(now, way, 0).before == now);
        CHECK(Step(Kept("2i-london"), way, there) == kRandomStage);
        CHECK(StepBefore(Kept("2i-london"), way, 0).before == kRandomStage);
    }
}

// Everybody has it, right after the game's own, also without a single old stage.
void TheRedMoon()
{
    const auto alone = WithRedMoon({});
    CHECK(alone.size() == 1 && alone[0].id == kRedMoon && GamesStageFor(*NumberOf(kRedMoon)) == 14 && GamesStageFor(0) == 13);
    for (const std::string& line : alone[0].plate) CHECK(CanWrite(line) && line.size() <= 26);
    const uint64_t there = StageBits(alone);
    CHECK(there == uint64_t{1} << 33);
    CHECK(Step(19, true, there) == Kept(kRedMoon) && Step(Kept(kRedMoon), true, there) == kRandomStage && Step(kRandomStage, false, there) == Kept(kRedMoon) &&
          Step(Kept(kRedMoon), false, there) == 19);
    const uint64_t more = StageBits(WithRedMoon({{"ng-hot-spring", {}}, {"san-francisco", {}}}));
    CHECK(Step(19, true, more) == Kept(kRedMoon) && Step(Kept(kRedMoon), true, more) == Kept("san-francisco"));
}

void Red()
{
    const auto made = [](size_t row, size_t place, unsigned red, unsigned green, unsigned blue) {
        std::vector<uint8_t> colours(kAkumasColours);
        const unsigned colour = 0x8000 | red << 10 | green << 5 | blue;
        const size_t at = 2 * (64 * row + place);
        colours[at] = uint8_t(colour), colours[at + 1] = uint8_t(colour >> 8);
        MakeRed(colours);
        const unsigned now = colours[at] | unsigned(colours[at + 1]) << 8;
        CHECK(now & 0x8000);
        return std::array<unsigned, 3>{now >> 10 & 31, now >> 5 & 31, now & 31};
    };
    for (const auto& [row, place] : {std::pair<size_t, size_t>{0, 20}, {0, 40}, {0, 55}, {5, 30}, {13, 30}}) {
        const auto light = made(row, place, 8, 20, 12), dark = made(row, place, 4, 10, 6);
        CHECK(light[0] > light[1] && light[0] > light[2] && light[0] > dark[0]);  // green becomes red, and what was lighter stays lighter
    }
    CHECK(made(0, 20, 0, 0, 0)[0] > 0 && made(5, 30, 0, 0, 0)[0] == 0);              // only the moon's sky isn't black
    CHECK(made(12, 30, 25, 14, 2) == (std::array<unsigned, 3>{25, 14, 2}));          // the lantern
    CHECK(made(0, 60, 20, 8, 8)[0] > 20 && made(5, 0, 1, 2, 3) == (std::array<unsigned, 3>{1, 2, 3}));  // a bib; and what isn't there
    std::vector<uint8_t> other(kAkumasColours + 2, 0x55);
    MakeRed(other);
    CHECK(std::ranges::all_of(other, [](uint8_t byte) { return byte == 0x55; }));
}

// Two PCs with other stages, each with its own list of what both have. One learns some buttons late, winds back to the frame and plays on.
void Online()
{
    std::mt19937 random(7);
    const uint64_t first = 0x1F0F0F0F1, second = 0x0FF00FF0F, there = first & second;
    for (int round = 0; round < 200; ++round) {
        uint8_t here = kRandomStage, saved = kRandomStage, friends = kRandomStage;
        std::vector<int> late;
        for (int frame = 0; frame < 300; ++frame) {
            const int pressed = int(random() % 3);  // 0 nothing, 1 left, 2 right
            if (pressed) here = Step(here, pressed == 2, first & second);
            // The friend goes by a guess, "nothing", until the real buttons are there
            late.push_back(pressed);
            if (random() % 5 == 0) {
                friends = saved;
                for (const int one : late)
                    if (one) friends = Step(friends, one == 2, second & first);
                saved = friends;
                late.clear();
                CHECK(friends == here);
            }
            CHECK(!IsOldStage(here) || (there >> OldStageOf(here) & 1));  // never one that somebody doesn't have
        }
    }
}

// RANDOM: the game's 19 and ours are one list, each as likely as any other, and never one that isn't on the page.
void Random()
{
    const uint64_t there = StageBits(WithRedMoon({{"ng-hot-spring", {}}, {"san-francisco", {}}, {"2i-sao-paulo", {}}}));
    // Every number in turn: each of the 23 comes exactly as often, and 17, which is no stage, never
    std::map<uint8_t, int> times;
    for (uint32_t number = 0; number < 23 * 100; ++number) ++times[DrawStage(number, there)];
    CHECK(times.size() == 23 && !times.contains(kNoStage) && !times.contains(kRandomStage));
    for (const auto& [stage, often] : times) CHECK(often == 100 && (stage < kGamesStages || (IsOldStage(stage) && (there >> OldStageOf(stage) & 1))));
    for (const std::string_view id : {kRedMoon, std::string_view("ng-hot-spring"), std::string_view("san-francisco"), std::string_view("2i-sao-paulo")}) CHECK(times.contains(Kept(id)));
    // In the page's order: the game's, then ours
    CHECK(DrawStage(0, there) == 0 && DrawStage(16, there) == 16 && DrawStage(17, there) == 18 && DrawStage(18, there) == 19 && DrawStage(19, there) == Kept(kRedMoon) &&
          DrawStage(22, there) == Kept("ng-hot-spring") && DrawStage(23, there) == 0);
    // Any numbers, as the games draw them online (up to 0x7FFFFFFF): about as often
    std::mt19937 random(11);
    times.clear();
    for (int i = 0; i < 23 * 2000; ++i) ++times[DrawStage(uint32_t(random()) >> 1, there)];
    CHECK(times.size() == 23);
    for (const auto& [stage, often] : times) CHECK(often > 1750 && often < 2250);
    // With nothing of ours it's the game's 19, each as often: the game itself has 18 twice
    times.clear();
    for (uint32_t number = 0; number < 19 * 7; ++number) ++times[DrawStage(number, 0)];
    CHECK(times.size() == 19 && std::ranges::all_of(times, [](const auto& one) { return one.second == 7 && one.first < kGamesStages && one.first != kNoStage; }));

    // Not the same stage twice in a row, and the others stay as likely as each other
    for (const uint8_t last : {uint8_t(0), uint8_t(18), Kept(kRedMoon), Kept("ng-hot-spring")}) {
        times.clear();
        for (uint32_t number = 0; number < 22 * 50; ++number) ++times[DrawStage(number, there, last)];
        CHECK(times.size() == 22 && !times.contains(last) && std::ranges::all_of(times, [](const auto& one) { return one.second == 50; }));
    }
    uint8_t before = kRandomStage;
    for (int i = 0; i < 5000; ++i) {
        const uint8_t now = DrawStage(uint32_t(random()), there, before == kRandomStage ? std::nullopt : std::optional(before));
        CHECK(now != before);
        before = now;
    }
    // What came last isn't on the page any more, or was never a stage: it's any of them
    times.clear();
    for (uint32_t number = 0; number < 23; ++number) ++times[DrawStage(number, there, Kept("2i-london"))];
    CHECK(times.size() == 23 && DrawStage(5, there, kNoStage) == 5 && DrawStage(5, there, kRandomStage) == 5);

    // Two PCs with other stages: both say what they have as they connect, and both draw from what both have, with the number that both games made.
    const uint64_t first = 0x3F0F0F0F1, second = 0x2FF00FF0F, both = first & second;
    std::set<uint8_t> seen;
    for (int i = 0; i < 20000; ++i) {
        const uint32_t number = uint32_t(random()) >> 1;
        const uint8_t here = DrawStage(number, first & second), friends = DrawStage(number, second & first);
        CHECK(here == friends && here != kNoStage && (here < kGamesStages || (IsOldStage(here) && (both >> OldStageOf(here) & 1))));
        seen.insert(here);
    }
    CHECK(int(seen.size()) == 19 + std::popcount(both));  // and all of those do come
}

void Plates()
{
    CHECK(PlatePieces({}).empty() && PlatePieces({"", "...", ""}).empty());
    CHECK(CanWrite("SAO PAULO STREET 0 1 2 5 8 -") && !CanWrite("NO. 7") && !CanWrite("small"));
    const auto edges = [](const std::vector<PlatePiece>& pieces) {
        float left = 1e6f, right = -1e6f;
        for (const PlatePiece& piece : pieces) {
            CHECK(piece.x >= 0 && piece.y >= 0 && piece.x + piece.wide <= 1200 && piece.y + piece.high <= 1800 && piece.wide > 0 && piece.high > 0 && piece.size > 0);
            left = std::min(left, piece.left), right = std::max(right, piece.left + float(piece.wide) * piece.size);
        }
        return std::pair(left, right);
    };
    // The game's MEXICO, ORMECA RUINS, URIEN STAGE: each letter within a few dots of where the game has it
    const auto mexico = PlatePieces({"MEXICO", "ORMECA RUINS", "URIEN STAGE"});
    CHECK(mexico.size() == 6 + 11 + 10);
    constexpr int kOrmeca[] = {119, 148, 177, 211, 235, 256, 307, 336, 365, 383, 411};
    for (size_t i = 0; i < 11 && mexico.size() == 27; ++i) {
        const PlatePiece& letter = mexico[6 + i];
        CHECK(letter.top == 62 && letter.size == 1 && letter.left == std::round(letter.left) && std::abs(letter.left + 4 - float(kOrmeca[i])) <= 8);
    }
    // A T is put together from three, and a V made from the small one
    CHECK(PlatePieces({"T", "", ""}).size() == 4 && PlatePieces({"V", "", ""}).front().size > 1.5f && PlatePieces({"", "TV", ""}).size() == 2);
    // The middle is always about the same, and the longest names stay inside the box
    for (const char* name : {"USA", "UNKNOWN PLACE", "MEDITERRANEAN SEA", "A VERY LONG NAME OF A COUNTRY THAT NOBODY KNOWS"}) {
        const auto [left, right] = edges(PlatePieces({name, name, name}));
        CHECK(std::abs((left + right) / 2 - 276) < 6 && right - left <= kPlateWidest + 10);
    }
    for (const char* name : {"MEDITERRANEAN SEA", "VILLAGE BELOW FUJI"})
        for (const PlatePiece& piece : PlatePieces({name, "", ""})) CHECK(piece.size == 1 || piece.size > 1.5f);
}

}  // namespace

int main()
{
    Numbers();
    AroundThePage();
    TheRedMoon();
    Red();
    Online();
    Random();
    Plates();
    if (!g_failed) std::printf("ok\n");
    return g_failed ? 1 : 0;
}
