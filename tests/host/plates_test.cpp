#include "moves/plates.h"

#include <cmath>
#include <cstdio>

int main()
{
    using namespace sf3tsoereborn::moves;
    int failed = 0;
    const auto check = [&](bool ok, int line) { if (!ok) std::printf("line %d\n", line), ++failed; };
#define CHECK(x) check(x, __LINE__)
    CHECK(PlatesOf(14).empty() && PlatesOf(0).empty());
    for (const int fighter : {2, 11, 12}) {
        const auto plates = PlatesOf(fighter);
        const int all = int(plates.size());
        CHECK(all >= 3 && plates.back().kind == Plate::kReady && plates[size_t(all) - 2].kind == Plate::kOriginal);
        for (int art = 0; art < 3; ++art) {
            Choosing now{art, art, 0, kEveryMove};
            for (int step = 1; step <= 2 * all; ++step) {  // down all the way round, and the plate that comes was there before
                const Plate* next = &PlateAt(now, (now.row + 1) % 3, plates);
                Moved(now, (now.row + 1) % 3, plates);
                CHECK(now.plate == step % all && next == &plates[size_t(now.plate)] && &PlateAt(now, now.row, plates) == next);
                CHECK(IsOurs(Keep(now)));
                const Choosing again = Kept(Keep(now));
                CHECK(again.art == now.art && again.row == now.row && again.plate == now.plate && again.chosen == now.chosen);
            }
            Moved(now, (now.row + 2) % 3, plates);  // up
            CHECK(now.plate == all - 1);
        }
        for (const Plate& plate : plates)
            for (uint32_t chosen = 0; chosen <= kEveryMove; ++chosen)
                for (const bool secret : {false, true}) {
                    const auto words = Words(plate, chosen, secret);
                    CHECK(!words.empty() && words.size() <= 26);
                    for (const Piece& piece : words) CHECK(std::abs(piece.left) < 214 && piece.left + float(piece.wide) * piece.size < 214 && piece.top >= -56 && piece.top + float(piece.high) * piece.size < 56);
                }
    }
    Choosing now;
    const auto plates = PlatesOf(2);
    CHECK(!Press(now, plates) && now.chosen == (kEveryMove & ~kFirstMove) && !Press(now, plates) && now.chosen == kEveryMove);
    now.plate = 1;
    CHECK(!Press(now, plates) && now.chosen == (kEveryMove & ~kSecondMove));
    now.plate = 3;
    CHECK(!Press(now, plates) && now.chosen == (kFirstMove | kAirSuper));
    now.plate = 5;
    CHECK(Press(now, plates) && now.chosen == (kFirstMove | kAirSuper));
    now.plate = 4;
    CHECK(Press(now, plates) && now.chosen == 0);
    CHECK(!IsOurs(0) && !IsOurs(2) && !IsOurs(0xFFFF) && !HasChoice(0) && !HasChoice(2) && !HasChoice(0xFF) && ArtOf(1) == 1);
    for (int art = 0; art < 3; ++art)
        for (uint32_t chosen = 0; chosen < 16; ++chosen) CHECK(HasChoice(KeepChoice(art, chosen)) && ArtOf(KeepChoice(art, chosen)) == art && ChoiceOf(KeepChoice(art, chosen)) == chosen);
    const auto file = std::filesystem::temp_directory_path() / "plates_test.txt";
    std::filesystem::remove(file);
    CHECK(SavedChoice(file, 2) == kEveryMove);
    SaveChoice(file, 2, 0), SaveChoice(file, 11, 1), SaveChoice(file, 2, 2);
    CHECK(SavedChoice(file, 2) == 2 && SavedChoice(file, 11) == 1 && SavedChoice(file, 12) == kEveryMove);
    std::filesystem::remove(file);
    return failed;
}
