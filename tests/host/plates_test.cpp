#include "moves/plates.h"

#include <cmath>
#include <cstdio>

int main()
{
    using namespace sf3tsoereborn::moves;
    int failed = 0;
    const auto check = [&](bool ok, int line) { if (!ok) std::printf("line %d\n", line), ++failed; };
#define CHECK(x) check(x, __LINE__)
    std::array<Custom, kSlots> customs;
    CHECK(PlatesOf(customs).empty());
    for (int count = 1; count <= kSlots; ++count) {
        customs[size_t(kSlots - count)].used = true;  // from the last on, so that places and numbers differ
        const auto plates = PlatesOf(customs);
        const int all = int(plates.size());
        CHECK(all == count + 1 && plates[0].custom == 0 && plates[0].name == "ORIGINAL" && plates[1].custom == kSlots - count + 1);
        for (int art = 0; art < 3; ++art) {
            Choosing now{art, art, 0};
            for (int step = 1; step <= 2 * all; ++step) {  // down all the way round, and the plate that comes was there before
                const int next = PlateAt(now, (now.row + 1) % 3, all);
                Moved(now, (now.row + 1) % 3, all);
                CHECK(now.plate == step % all && next == now.plate && PlateAt(now, now.row, all) == next);
                CHECK(IsOurs(Keep(now)));
                const Choosing again = Kept(Keep(now));
                CHECK(again.art == now.art && again.row == now.row && again.plate == now.plate);
            }
            Moved(now, (now.row + 2) % 3, all);  // up
            CHECK(now.plate == all - 1);
        }
    }
    customs[2].name = "AIR RYU";
    CHECK(PlatesOf(customs)[3].name == "AIR RYU" && PlatesOf(customs)[4].name == "CUSTOM 4");
    for (const char* const name : {"ORIGINAL", "CHOOSING", "CUSTOM 1", "CUSTOM 2", "CUSTOM 3", "CUSTOM 4", "CUSTOM 5", "NEW MOVES", "WWWWWWWWWW", "6789012345", "Q-X-Z-Q-X-", "ABCDEFGHIJ",
                                   "KLMNOPQRST", "UVWXYZ"}) {
        const auto words = Words(name);
        CHECK(!words.empty() && words.size() <= 30);
        for (const Piece& piece : words) {
            CHECK(std::abs(piece.left) < 180 && piece.left + float(piece.wide) * piece.size_wide < 180 && piece.top >= -56 && piece.top + float(piece.high) * piece.size_high < 56);
            CHECK(piece.x >= 0 && piece.y >= 0 && piece.x + piece.wide <= 1536 && piece.y + piece.high <= 1280);
        }
    }
    CHECK(!IsOurs(0) && !IsOurs(2) && !IsOurs(0xFFFF) && !HasChoice(0) && !HasChoice(2) && !HasChoice(0xFF) && ArtOf(1) == 1);
    for (int art = 0; art < 3; ++art)
        for (int custom = 0; custom <= kSlots; ++custom) CHECK(HasChoice(KeepChoice(art, custom)) && ArtOf(KeepChoice(art, custom)) == art && ChoiceOf(KeepChoice(art, custom)) == custom);
    LastPicks last;
    CHECK(last.Of(0, 2) == 0);
    last.Picked(0, 2, 1), last.Picked(1, 2, 3);
    CHECK(last.Of(0, 2) == 1 && last.Of(1, 2) == 3 && last.Of(0, 2) == 1 && last.Of(0, 11) == 0);
    last.Forget(0);
    CHECK(last.Of(0, 2) == 0 && last.Of(1, 2) == 3);
    return failed;
}
