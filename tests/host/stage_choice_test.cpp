#include <algorithm>
#include <cmath>
#include <random>
#include <set>

#include "check.h"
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
          NumberOf("2i-fuji-retreat") == 32 && !NumberOf("") && !NumberOf("mars"));
#if __has_include("menu/old_stages_list.h")
    // The list of what can be made has the same ones, and the page has letters for all of their names.
    for (const OldStage& stage : OldStages()) {
        CHECK(NumberOf(stage.id) == stage.number);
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
    CHECK(PlatePieces({"T", "", ""}).size() == 3 && PlatePieces({"V", "", ""}).front().size > 1.5f && PlatePieces({"", "TV", ""}).size() == 2);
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
    Online();
    Plates();
    if (!g_failed) std::printf("ok\n");
    return g_failed ? 1 : 0;
}
