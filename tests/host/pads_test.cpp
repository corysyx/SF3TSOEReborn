#include "menu/pads.h"

#include <cstdio>
#include <cstdlib>

#include "check.h"

using namespace sf3tsoereborn::menu;

int main()
{
    // As it comes nothing is changed at all, not even a bit that isn't known.
    const PadState any{0xFFFF, 13, 200, -32768, 32767, 5, -5};
    CHECK(Applied(any, {}) == any && ToText({}).empty() && PadSetupFrom("") == PadSetup{});

    PadSetup setup;
    Rebind(setup, kButtonX, kButtonA);  // Low Punch on A, so Low Kick goes on X
    CHECK(Applied({0x1000}, setup).buttons == 0x4000 && Applied({0x4000}, setup).buttons == 0x1000 && Applied({0x2400}, setup).buttons == 0x2400);
    Rebind(setup, kButtonX, kButtonA);
    CHECK(Applied({0x1000}, setup).buttons == 0x4000);
    Rebind(setup, kButtonX, kButtonX);
    CHECK(setup == PadSetup{});

    // Whoever presses Start first is Player 1, unless Player 1 was there before.
    FirstPress first;
    CHECK(!first.Swap(0, 0) && !first.Swap(0, 0x0008) && !first.Done());  // a direction isn't enough
    CHECK(first.Swap(0, 0x0010) && first.Done() && !first.Swap(0, 0x0010));
    FirstPress owner;
    CHECK(!owner.Swap(0x0001, 0x1000) && owner.Done() && !owner.Swap(0, 0x1000));

    // Triggers and buttons change places as well.
    Rebind(setup, kButtonRt, kButtonB);
    PadState out = Applied({0x2000}, setup);
    CHECK(!out.buttons && out.right_trigger == 255);
    out = Applied({0, 0, 200}, setup);
    CHECK(out.buttons == 0x2000 && !out.right_trigger);
    CHECK(!Applied({0, 0, 20}, setup).buttons);
    setup = {};
    Rebind(setup, kButtonLt, kButtonRt);
    CHECK(Applied({0, 7, 99}, setup).left_trigger == 99 && Applied({0, 7, 99}, setup).right_trigger == 7);
    setup = {};
    setup.trigger = {50, 0};
    CHECK(!Applied({0, 120, 0}, setup).left_trigger && Applied({0, 128, 0}, setup).left_trigger == 255 && Applied({0, 0, 9}, setup).right_trigger == 9);

    // Every way of changing two: each of the player's buttons still does exactly one thing.
    for (int wanted = 0; wanted < kPadButtons; ++wanted) {
        for (int button = 0; button < kPadButtons; ++button) {
            PadSetup one;
            Rebind(one, wanted, button);
            Rebind(one, kButtonY, kButtonLt);
            CHECK(PadSetupFrom(ToText(one)) == one);
            uint32_t all = 0;
            for (int i = 0; i < kPadButtons; ++i) {
                PadState pad;
                constexpr uint16_t bits[] = {0x1000, 0x2000, 0x4000, 0x8000, 0x100, 0x200, 0, 0, 0x20, 0x10, 0x40, 0x80, 1, 2, 4, 8};
                pad.buttons = bits[i], pad.left_trigger = i == kButtonLt ? 255 : 0, pad.right_trigger = i == kButtonRt ? 255 : 0;
                const uint32_t held = Held(Applied(pad, one));
                CHECK(held && !(held & (held - 1)) && !(all & held));
                all |= held;
            }
            CHECK(all == 0xFFFF);
        }
    }

    // Sticks
    setup = {};
    setup.sticks[0].deadzone = 20;
    out = Applied({0, 0, 0, 6000, 0, 6000, 0}, setup);
    CHECK(!out.left_x && out.right_x == 6000);
    CHECK(Applied({0, 0, 0, 32767, 0}, setup).left_x == 32767 && Applied({0, 0, 0, -32768, 0}, setup).left_x <= -32766);
    CHECK(Applied({0, 0, 0, 7000, 0}, setup).left_x > 0 && Applied({0, 0, 0, 7000, 0}, setup).left_x < 1000);
    setup = {};
    CHECK(!Recentre(setup, {0, 0, 0, 20000, 0}) && setup == PadSetup{});
    CHECK(Recentre(setup, {0, 0, 0, 3000, -2000, 10, 20}));
    out = Applied({0, 0, 0, 3000, -2000, 10, 20}, setup);
    CHECK(!out.left_x && !out.left_y && !out.right_x && !out.right_y && Applied({0, 0, 0, -32768, 32767}, setup).left_x == -32768);

    CHECK(!Calibration({0, 0, 0, 0, 25000}).Ready());
    Calibration worn({0, 0, 0, 1000, 0, 0, 0});
    CHECK(worn.Ready() && !worn.Seen(0));
    PadSetup before = setup;
    CHECK(!worn.Finish(setup) && setup == before);
    worn.See({0, 0, 0, 25000, 0}), worn.See({0, 0, 0, -23000, 0}), worn.See({0, 0, 0, 1000, 24000}), worn.See({0, 0, 0, 1000, -24000});
    CHECK(worn.Seen(0) && !worn.Seen(1));
    setup.sticks[0].deadzone = 5;
    CHECK(worn.Finish(setup) && setup.sticks[0].deadzone == 5 && setup.sticks[1] == before.sticks[1]);
    CHECK(Applied({0, 0, 0, 25000, 0}, setup).left_x >= 32766 && Applied({0, 0, 0, -23000, 0}, setup).left_x <= -32766);
    CHECK(PadSetupFrom(ToText(setup)) == setup);
    setup = {};
    setup.vibration = false;
    CHECK(PadSetupFrom(ToText(setup)) == setup && Applied(any, setup) == any);

    // Text that somebody changed
    const std::string good = ToText(setup);
    for (const std::string& bad : {std::string("x"), good + " 1", good + " ", good.substr(0, good.size() - 2), "1" + good.substr(1), "99" + good.substr(1), " " + good}) CHECK(!PadSetupFrom(bad));

    CHECK(Together({0x10, 3, 9, -20000, 5}, {0x01, 7, 2, 10000, -6}) == PadState{0x11, 7, 9, -20000, -6});
    if (!g_failed) std::puts("all checks passed");
    return g_failed != 0;
}
