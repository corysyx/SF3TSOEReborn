// The colour menu after picking a fighter, without the game; Gill's turned colours; the packs' looks in the text file.
#include <cstdio>
#include <vector>

#include "colours/fighters.h"
#include "colours/pick_look.h"
#include "moves/plates.h"

using namespace sf3tsoereborn::colours;

static int failed = 0;
#define CHECK(x) ((x) ? void() : (void)(++failed, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

int main()
{
    // Kept in two bytes that the plates of the Super Arts use afterwards: neither may take the other's for its own, nor the game's.
    for (int art = 0; art < 3; ++art) {
        CHECK(!IsPickingLook(uint16_t(art)));
        for (int pack = 0; pack < kLookRows; ++pack)
            for (int column = 0; column < kLooksEach; ++column) {
                const PickingLook now{art, column, pack};
                const uint16_t kept = KeepPicking(now);
                CHECK(IsPickingLook(kept) && KeptPicking(kept) == now && !sf3tsoereborn::moves::IsOurs(kept) && (kept & 3) == art);
            }
        for (int plate = 0; plate < 6; ++plate) CHECK(!IsPickingLook(sf3tsoereborn::moves::Keep({art, 0, plate})));
    }

    const auto go = [](PickingLook now, std::vector<uint32_t> buttons, const LooksThere& there) {
        for (const uint32_t each : buttons) MovePick(now, each, there);
        return now.Look();
    };
    const LooksThere all{7, 6}, none{7, 0}, second{7, 4}, gill{2, 0};
    CHECK(go({}, {kPickRight, kPickDown}, all) == 8 && go({}, {kPickUp}, all) == 21 && go({}, {kPickUp, kPickUp}, all) == 14 && go({}, {kPickLeft}, all) == 6);
    CHECK(go({0, 3, 0}, {kPickDown}, none) == 24 && go({0, 3, 0}, {kPickDown, kPickDown}, none) == 3);  // without packs there are the custom ones
    CHECK(go({}, {kPickDown}, second) == 14 && go({}, {kPickDown, kPickDown, kPickDown}, second) == 0);
    CHECK(go({}, {kPickRight}, gill) == 1 && go({}, {kPickRight, kPickRight}, gill) == 0);
    CHECK(go({}, {kPickDown, kPickLeft}, gill) == 27 && go({}, {kPickDown, kPickLeft, kPickDown}, gill) == 1);  // seven custom ones, two of his own
    CHECK(OutfitOf(kGill, 27) == 0 && OutfitOf(kGill, 26) == 1 && OutfitOf(3, 26) == 5 && LookName(3, 23) == "CUSTOM 3" && IsCustom(21) && !IsCustom(20));
    CHECK(FreeLook({0, 6, 1}, 13, all).Look() == 7 && FreeLook({0, 6, 1}, 6, all).Look() == 13 && FreeLook({0, 0, 0}, 0, gill).Look() == 1);

    // The fire goes where the ice was, and back. In his file the turned rows are changed, in anybody else's nothing but the outfits.
    for (int i = 0; i < kColours; ++i) CHECK(OnTurnedGill(OnTurnedGill(i)) == i);
    const Changes changes{{1, {{3, {1, 2, 3}}, {20, {4, 5, 6}}, {40, {7, 8, 9}}}}};
    const Changes both = WithTurnedGill(changes);
    CHECK(both.size() == 2 && both.at(1) == changes.at(1) && both.at(29) == (std::map<int, Colour>{{19, {1, 2, 3}}, {4, {4, 5, 6}}, {40, {7, 8, 9}}}));
    std::vector<uint8_t> file(kGillFile);
    Apply(both, file);
    const auto at = [&](int row, int colour) { const size_t i = 2 * size_t(row * kColours + colour); return FromGame(uint16_t(file[i] | file[i + 1] << 8)); };
    CHECK(at(1, 3) == (Colour{1, 2, 3}) && at(29, 19) == (Colour{1, 2, 3}) && at(29, 3) == Colour{} && at(29, 4) == (Colour{4, 5, 6}));

    const Changes packs{{0, {{1, {1, 1, 1}}}}, {20, {{1, {2, 2, 2}}}}, {RowOfLook(9), {{5, {3, 4, 5}}}}, {RowOfLook(20), {{5, {6, 7, 8}}}}};
    CHECK(FromText(ToText(packs)) == packs && FromText("outfit 120\n1 = 1 1 1\n") && !FromText("outfit 121\n1 = 1 1 1\n") && !FromText("effect 100\n1 = 1 1 1\n"));
    std::vector<uint8_t> other(3584);
    Apply({{RowOfLook(9), {{5, {3, 4, 5}}}}}, other);
    CHECK(other == std::vector<uint8_t>(3584));
    CHECK(LookName(3, 9) == "PACK 1   HEAVY PUNCH" && LookName(3, 0) == "LIGHT PUNCH" && LookName(kGill, 1) == "KICKS");
    if (!failed) std::puts("ok");
    return failed != 0;
}
