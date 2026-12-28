#include <algorithm>
// The lists need the game's own, which can't be in here: SetNewMoves only has to notice that they're missing and leave all as it is.
// Whether the moves are right is tested with the game's own code, see docs/new-moves.md.
#include "moves/new_moves.h"

#include <cstdio>
#include <array>
#include <vector>

#include "colours/projectiles.h"

int main()
{
    using namespace sf3tsoereborn;
    int failed = 0;
    const auto check = [&](bool ok, int line) { if (!ok) std::printf("line %d\n", line), ++failed; };
#define CHECK(x) check(x, __LINE__)
    std::vector<uint8_t> memory(0x1540000, 0);  // from 0x82000000 on
    uint8_t* const base = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(memory.data()) - 0x82000000u);
    CHECK(!moves::SetNewMoves(base, std::array{moves::kSean, moves::kRyu}) && memory == std::vector<uint8_t>(memory.size(), 0));
    CHECK(moves::NewCommand(moves::kSean) == 34 && moves::NewCommand(moves::kSean, 1) == 33 && !moves::NewCommand(moves::kRyu, 1) && moves::NewCommand(moves::kRyu) == 47 && moves::NewCommand(moves::kKen) == 47 && !moves::NewCommand(moves::kAkuma));
    // Colours in other shades: the lightest stays the lightest, and all of them are from the other set.
    const std::map<int, colours::Colour> pink{{1, {31, 31, 31}}, {2, {25, 0, 20}}, {3, {10, 0, 10}}}, blue{{1, {31, 31, 31}}, {2, {12, 20, 28}}, {3, {5, 6, 18}}};
    const auto out = colours::InShadesOf(pink, blue);
    CHECK(out.at(1) == blue.at(1) && out.at(3) == blue.at(3) && out.size() == 3);
    CHECK(colours::AllNewThrown().size() == 3);
    // Ken's air Hadokens keep Akuma's shape, EX as well, and only take the colours of fire; Ryu's Super Art from the air is lightning.
    for (const auto& each : colours::AllLivened()) CHECK(each.fighter != 11 || each.last < 114 || each.first > 117);
    const auto live = colours::AllLivened();
    CHECK(std::ranges::any_of(live, [](const auto& each) { return each.fighter == 2 && each.first == 118 && each.last == 121 && each.down; }));
    return failed;
}
