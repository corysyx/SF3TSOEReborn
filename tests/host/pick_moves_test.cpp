#include "moves/pick_moves.h"

#include <cstdio>

int main()
{
    using namespace sf3tsoereborn::moves;
    int failed = 0;
    const auto check = [&](bool ok, int line) { if (!ok) std::printf("line %d\n", line), ++failed; };
#define CHECK(x) check(x, __LINE__)
    const auto file = std::filesystem::temp_directory_path() / "pick_moves_test.txt";
    std::filesystem::remove(file);
    constexpr uint16_t kBack = PickMoves::kButton;
    {
        PickMoves pick(file);
        CHECK(pick.Wants(2) && !pick.Offer(0, 1) && !pick.Press(0, kBack, 1) && !pick.Press(0, 0, 1));  // not on that screen
        pick.Sees(0, 2, 1);
        CHECK(pick.Offer(0, 1.1) && pick.Offer(0, 1.1)->on && !pick.Offer(1, 1.1) && !pick.Offer(0, 2));
        CHECK(pick.Press(0, kBack, 1.1) && pick.Press(0, kBack, 1.1) && !pick.Offer(0, 1.1)->on);  // once for each press
        CHECK(!pick.Press(0, 0, 1.1) && !pick.Press(0, 0x1000, 1.1));
        pick.Picked(0, 2);
        CHECK(!pick.For(0, 2) && pick.For(0, 11) && pick.For(1, 2) && !pick.Offer(0, 1.1));
        // One controller for both: it's for the one who's still picking.
        pick.Sees(1, 11, 3);
        CHECK(pick.Press(0, kBack, 3) && !pick.Offer(1, 3)->on && pick.Wants(12) && !pick.Wants(11));
        CHECK(!pick.Press(0, 0, 3));
        pick.Picked(1, 11);
        CHECK(!pick.For(1, 11));
        // Two of them: each for his own
        pick.Sees(0, 11, 5), pick.Sees(1, 12, 5);
        CHECK(pick.Press(1, kBack, 5) && !pick.Wants(12) && !pick.Wants(11));
        CHECK(pick.Press(0, kBack, 5) && pick.Wants(11));
        pick.Sees(0, 14, 6);  // nothing to choose, but the button stays ours
        CHECK(!pick.Offer(0, 6) && !pick.Press(0, 0, 6) && pick.Press(0, kBack, 6));
    }
    PickMoves again(file);
    CHECK(!again.Wants(2) && again.Wants(11) && !again.Wants(12) && again.Wants(14));
    std::filesystem::remove(file);
    return failed;
}
