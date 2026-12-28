// Combo Edit without the game: the moves and their text, the menu, and a combo played by a stand-in for a fighter.
#include <cstdio>
#include <set>
#include <vector>

#include "check.h"
#include "combos/combo_editor.h"
#include "combos/combo_player.h"

using namespace sf3tsoereborn::combos;

namespace {

// Two fighters in 64 KB. Ours takes a normal, or a special after its motion, the way the game does: from standing, or out of a
// move that has touched and can be cancelled. The other one is hit when it's close.
class Fight {
public:
    static constexpr uint32_t kOne = 0x1000, kTwo = 0x2000;
    bool reaches = true, guards = false, cancels = true;
    int hits = 0, moves = 0;
    std::vector<uint8_t> memory = std::vector<uint8_t>(0x4000);
    Fight(bool right = true)
    {
        Put(kOne + 0x0E, kTwo);
        memory[kOne + 0x0B] = right;
    }
    void Put(uint32_t at, int value) { memory[at] = uint8_t(value >> 8), memory[at + 1] = uint8_t(value); }
    void Frame(uint16_t held)
    {
        const uint16_t pressed = held & ~before_ & 0x770;
        before_ = held;
        if (held) seen.insert(held);
        if (stop_ > 0) --stop_;
        const bool cancel = left_ > 0 && memory[kOne + 0x2E3] && cancels;
        if (pressed && (left_ == 0 || cancel)) {
            left_ = 30, ++moves;
            Put(kOne + 0x28, moves);
            memory[kOne + 0x2E3] = 0;
        } else if (left_ > 0 && stop_ == 0) {
            --left_;
        }
        if (left_ == 24 && stop_ == 0 && !memory[kOne + 0x2E3] && reaches) {
            memory[kOne + 0x2E3] = 1, stop_ = 10, hurt_ = 24, ++hits;
        }
        if (stop_ == 0 && hurt_ > 0) --hurt_;
        Put(kOne + 0x26, left_ ? 4 : 0);
        memory[kOne + 0x221] = memory[kOne + 0x2E3] && cancels ? 0x78 : 0;
        Put(kTwo + 0x26, hurt_ ? 1 : 0);
        Put(kTwo + 0x28, guards ? 4 : 0);
        Put(kTwo + 0x44, hurt_ ? stop_ : 0);
    }
    std::set<uint16_t> seen;

private:
    int left_ = 0, stop_ = 0, hurt_ = 0;
    uint16_t before_ = 0;
};

Player Play(Fight& fight, const Combo& combo)
{
    Player player;
    player.Start(combo);
    for (int i = 0; i < 2000 && player.Playing(); ++i) fight.Frame(player.Frame(fight.memory.data(), Fight::kOne));
    CHECK(!player.Playing());
    return player;
}

Step Do(const char* code, int wait = 0) { return {ReadMove(code).value(), wait}; }

}  // namespace

int main()
{
    using R = Player::Result;
    // Every move of every fighter can be written and read again, and has a name.
    for (int fighter = 1; fighter < kFighters; ++fighter) {
        std::set<std::string> codes;
        for (const MoveRow& row : MovesOf(fighter))
            for (const Button button : row.buttons) {
                const Move move{row.motion, button, row.in_air};
                CHECK(ReadMove(Code(move)) == move && !NameOf(fighter, move).empty());
                codes.insert(Code(move));
            }
        CHECK(codes.size() > 45);
    }
    CHECK(NameOf(11, *ReadMove("236PP")) == "EX HADOKEN" && NameOf(11, *ReadMove("2MK")) == "LOW MEDIUM KICK");
    ComboSet set;
    set[0] = {Do("2MK"), Do("236HP", 3), Do("236236LK")};
    set[3] = {Do("j5HK"), Do("5HP")};
    CHECK(!HasMove(2, *ReadMove("j5HK")));
    set[3][0] = Do("j8HK");
    CHECK(FromText(ToText(set), 11) == set);
    std::string problem;
    CHECK(!FromText("combo 1\n2MK\n[4]6LP\n", 11, &problem) && problem == "line 3");
    CHECK(!FromText("2MK\n", 11) && !FromText("combo 9\n", 11) && !FromText("combo 1\n2MK +99\n", 11));

    // It links, on both sides of the screen, and holds the right way.
    for (const bool right : {true, false}) {
        Fight fight(right);
        const Player done = Play(fight, {Do("2MK"), Do("236HP")});
        CHECK(done.Outcome() == R::kLinks && fight.hits == 2 && fight.moves == 2);
        CHECK(fight.seen.contains(right ? 0x48 : 0x44) && !fight.seen.contains(right ? 0x44 : 0x48));
        CHECK(done.FramesOf(0) >= 0 && done.FramesOf(1) > done.FramesOf(0));
    }
    // A wait that's too long drops it at the second move. Out of reach, nothing hits. A guard blocks.
    Fight late, away, guard, stiff;
    CHECK(Play(late, {Do("5HP"), Do("236HP", 60)}).Outcome() == R::kDropped);
    away.reaches = false;
    CHECK(Play(away, {Do("5HP"), Do("236HP")}).Outcome() == R::kDropped && away.moves == 2);
    guard.guards = true;
    CHECK(Play(guard, {Do("5HP"), Do("236HP")}).Outcome() == R::kBlocked);
    stiff.cancels = false;
    CHECK(Play(stiff, {Do("5HP"), Do("5HP")}).WrongAt() == 1);
    // A charge is held through the move before it.
    Fight charge;
    const Player charged = Play(charge, {Do("2LK"), Do("[4]6HP")});
    CHECK(charge.moves == 2 && charge.seen.contains(6) && charge.seen.contains(0x48) && charge.hits == 2 && charged.Outcome() == R::kLinks && charged.FramesOf(0) > 46);

    // The menu: Ken's first combo.
    using P = Presses;
    Editor editor(10);
    editor.Loaded({}, nullptr, {});
    CHECK(editor.Press(P::kDown) == Editor::Wish::kLoad && editor.Fighter() == 11);
    editor.Loaded({}, nullptr, {});
    editor.Press(P::kA);
    CHECK(editor.On() == Editor::Screen::kSteps && editor.StepAt() == 0);
    editor.Press(P::kA);
    editor.Press(P::kDown);
    for (int i = 0; i < 4; ++i) editor.Press(P::kRight);
    CHECK(Code(editor.Picked()) == "2MK");
    editor.Press(P::kA);
    CHECK(editor.Current().size() == 1 && editor.StepAt() == 1 && editor.On() == Editor::Screen::kSteps);
    editor.Press(P::kA);
    for (int i = 0; i < 5; ++i) editor.Press(P::kDown);
    editor.Press(P::kA);
    CHECK(Code(editor.Current()[1].move) == "236LP");
    editor.Press(P::kLeft);
    editor.Press(P::kRT);
    CHECK(editor.Current()[1].wait == 1);
    editor.Press(P::kLB);
    CHECK(Code(editor.Current()[0].move) == "236LP" && editor.StepAt() == 0);
    editor.Press(P::kLB);
    CHECK(Code(editor.Current()[0].move) == "236LP");
    editor.Press(P::kY);
    CHECK(editor.Current().size() == 1);
    CHECK(editor.Press(P::kB) == Editor::Wish::kSave && editor.On() == Editor::Screen::kPick);
    editor.Press(P::kA);
    CHECK(editor.Press(P::kB) == Editor::Wish::kNothing && editor.Press(P::kB) == Editor::Wish::kClose);

    std::puts(g_failed ? "FAILED" : "ok");
    return g_failed != 0;
}
