#include "check.h"
#include "lobby/switch_menu.h"

using namespace sf3tsoereborn;
using namespace sf3tsoereborn::lobby;
using namespace std::chrono_literals;
using Result = SwitchMenu::Result;

namespace {

void Buttons()
{
    Presses presses;
    const auto start = Presses::Time{} + 1h;
    CHECK(presses.Read({}, start) == 0);
    CHECK(presses.Read({.buttons = 2}, start) == Presses::kDown);
    CHECK(presses.Read({.buttons = 2}, start + 100ms) == 0);  // still held
    CHECK(presses.Read({.buttons = 2}, start + 401ms) == Presses::kDown);
    CHECK(presses.Read({.buttons = 2}, start + 450ms) == 0);
    CHECK(presses.Read({.buttons = 2}, start + 500ms) == Presses::kDown);
    CHECK(presses.Read({}, start + 510ms) == 0);
    CHECK(presses.Read({.stick_y = 32767}, start + 1s) == Presses::kUp);
    CHECK(presses.Read({.stick_y = -32768}, start + 2s) == Presses::kDown);
    CHECK(presses.Read({.right_trigger = 255}, start + 3s) == Presses::kPageRight);
    CHECK(presses.Read({.right_trigger = 255}, start + 9s) == 0);  // only directions repeat
    CHECK(presses.Read({.buttons = 0x2000}, start + 10s) == Presses::kBack);
    CHECK(presses.Read({.buttons = 0x1000}, start + 11s) == 0);  // A does nothing here
    CHECK(Presses::Free({}) && Presses::Free({.stick_x = 3000}));
    CHECK(!Presses::Free({.buttons = 0x2000}) && !Presses::Free({.left_trigger = 200}) && !Presses::Free({.stick_x = -32768}));
}

void Menu()
{
    SwitchMenu menu(rules::DefaultRules());
    CHECK(SwitchMenu::Pages() == 7 && SwitchMenu::RowsOn(0) == 10 && SwitchMenu::RowsOn(4) == 8 && SwitchMenu::RowsOn(5) == 10 && SwitchMenu::RowsOn(6) == 2);
    CHECK(menu.Press(Presses::kRight) == Result::kChanged && menu.Changed() && rules::ToText(menu.Rules()) == "0=0");
    CHECK(menu.Press(Presses::kLeft) == Result::kChanged && !menu.Changed());
    CHECK(menu.Press(Presses::kUp) == Result::kMoved && menu.Row() == 9);
    CHECK(menu.Press(Presses::kPageLeft) == Result::kMoved && menu.Page() == 6 && menu.Row() == 1);
    CHECK(menu.Press(Presses::kPageRight) == Result::kMoved && menu.Page() == 0);
    CHECK(menu.Press(0) == Result::kNothing && menu.Press(Presses::kBack) == Result::kDone);

    // Every switch goes through all its values and back, and is always one the game allows.
    for (size_t i = 0; i < rules::Switches().size(); ++i) {
        const auto& s = rules::Switches()[i];
        SwitchMenu one(rules::DefaultRules());
        const size_t page = i < 48 ? i / 10 : 5 + (i - 48) / 10, row = (i < 48 ? i : i - 48) % 10;  // ours have pages of their own
        for (size_t k = 0; k < page; ++k) one.Press(Presses::kPageRight);
        for (size_t k = 0; k < row; ++k) one.Press(Presses::kDown);
        CHECK(one.Selected() == i);
        for (int step = 1; step <= s.max + 1; ++step) {
            one.Press(Presses::kRight);
            CHECK(one.Rules()[s.byte] == (s.def + step) % (s.max + 1) && rules::IsValid(one.Rules()));
        }
        one.Press(Presses::kLeft);
        CHECK(one.Changed() && rules::IsValid(one.Rules()));
        one.Press(Presses::kReset);
        CHECK(one.Changed() && one.AsksReset());  // asks first
        one.Press(Presses::kReset);
        CHECK(!one.Changed() && !one.AsksReset());
    }
    rules::RuleBytes start = rules::DefaultRules();
    start[0] = 0;
    SwitchMenu again(start);
    CHECK(!again.Changed());
    again.Press(Presses::kReset);
    CHECK(!again.Changed() && again.Press(0) == Result::kNothing && again.AsksReset());
    again.Press(Presses::kPageRight);  // anything else means no
    again.Press(Presses::kReset);
    CHECK(!again.Changed());
    again.Press(Presses::kReset);
    CHECK(again.Changed() && again.Rules() == rules::DefaultRules());
}

}  // namespace

int main()
{
    Buttons();
    Menu();
    if (!g_failed) std::printf("ok\n");
    return g_failed ? 1 : 0;
}
