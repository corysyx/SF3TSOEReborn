// Custom Combo on a made-up fighter. That the game's own gauge and cancels go along with it was checked by running its code.
#include <algorithm>
#include <cstdio>
#include <vector>

#include "check.h"
#include "rules/custom_combo.h"

using namespace sf3tsoereborn::rules;

int main()
{
    std::vector<uint8_t> memory(0x83500000);  // zeros take no real memory until touched
    uint8_t* const base = memory.data();
    const auto half = [&](uint32_t at, uint32_t v) { base[at] = uint8_t(v >> 8), base[at + 1] = uint8_t(v); };
    const auto word = [&](uint32_t at, uint32_t v) { half(at, v >> 16), half(at + 2, v); };
    const auto flags = [&](uint32_t f) { return uint32_t(base[f + 0x398]) << 24 | uint32_t(base[f + 0x399]) << 16 | uint32_t(base[f + 0x39A]) << 8 | base[f + 0x39B]; };
    constexpr uint32_t kInput = 0x1000, kGauge = 0x2000, kOff = 0x01300006 | 0x9;

    CHECK(ComboFrames(0) == 0 && ComboFrames(1) == 240 && ComboFrames(3) == 600 && ComboFrames(4) == 0);
    for (const uint32_t player : {0u, 1u}) {
        const uint32_t f = kFighters + player * kFighterSize;
        const auto ready = [&](int stocks) { base[kGauge + 0x0A] = base[kGauge + 0x10] = 1, half(kGauge + 0x22, uint32_t(stocks)), half(kGauge + 0x16, 120), half(kGauge + 0x18, 33); };
        half(f + 0x08, player), half(f + 0x24, 4), word(f + 0x390, kInput), word(f + 0x3CC, kGauge), word(f + 0x0C, kFighters + (1 - player) * kFighterSize);
        word(f + 0x398, kOff), word(0x833C3F58 + 4 * player, kOff);
        ready(1);
        base[kInput + 0x11] = 0;
        CHECK(PressCombo(base, f, 240) == Press::kNothing);
        base[kInput + 0x11] = 1;
        CHECK(PressCombo(base, f, 0) == Press::kNothing && PressCombo(base, f, 240) == Press::kStarted && base[kGauge + 0x23] == 0 && flags(f) == 0x9);
        CHECK(base[kGauge + 0x19] == 120 && base[kGauge + 0x13] == 1 && base[kGauge + 0x0A] == 0xFF);
        CHECK(PressCombo(base, f, 240) == Press::kSwallowed && ComboLeft(base, f) == 240);  // the same press
        const uint32_t frozen = kFighters + (1 - player) * kFighterSize + 0x3F8;
        base[frozen] = 1;
        for (int i = 0; i < 50; ++i) StepCombo(base, f, 240);
        CHECK(ComboLeft(base, f) == 240 && PressCombo(base, f, 240) == Press::kSwallowed);
        base[frozen] = 0;
        for (int i = 0; i < 20; ++i) StepCombo(base, f, 240);
        CHECK(PressCombo(base, f, 240) == Press::kNothing && ComboLeft(base, f) == 220 && base[kGauge + 0x19] == 110);
        for (int i = 0; i < 220; ++i) StepCombo(base, f, 240);
        CHECK(!ComboLeft(base, f) && flags(f) == kOff && base[kGauge + 0x19] == 33 && !base[kGauge + 0x13] && !base[kGauge + 0x0A]);
        ready(0);
        CHECK(PressCombo(base, f, 240) == Press::kNothing);
        // The winner presses both after the round is decided: no combo, and nothing of him or his gauge changes.
        const uint32_t loser = kFighters + (1 - player) * kFighterSize;
        for (const bool by_time : {false, true}) {
            ready(2);
            if (by_time) base[0x833C3E50] = 1;
            else half(loser + 0x9E, 0xFFFF);
            for (const uint32_t state : {0u, 4u}) {
                half(f + 0x26, state);
                const std::vector<uint8_t> record(base + f, base + f + kFighterSize), gauge(base + kGauge, base + kGauge + 0x2C);
                CHECK(PressCombo(base, f, 240) == Press::kNothing);
                CHECK(std::equal(record.begin(), record.end(), base + f) && std::equal(gauge.begin(), gauge.end(), base + kGauge));
            }
            half(f + 0x26, 0), half(loser + 0x9E, 0), base[0x833C3E50] = 0;
        }
        ready(2);
        half(f + 0x68, 40), half(f + 0x26, 4);
        CHECK(PressCombo(base, f, 240) == Press::kNothing);  // attacking in the air
        half(f + 0x26, 0);
        CHECK(PressCombo(base, f, 240) == Press::kStarted);  // jumping
        half(f + 0x68, 0);
        ResetCombo(base, f);
        ready(2);
        CHECK(PressCombo(base, f, 240) == Press::kStarted);
        half(f + 0x26, 1), half(f + 0x28, 4);
        StepCombo(base, f, 240);
        CHECK(ComboLeft(base, f) == 239);  // guarding
        half(f + 0x28, 9);
        StepCombo(base, f, 240);
        CHECK(!ComboLeft(base, f) && flags(f) == kOff);  // hit
        half(f + 0x26, 0), half(f + 0x28, 0);

        // Out of an attack. +0x26: 4 attacks; +0x28 from 16 on is a special move; +0x2A: it has begun; +0x350: what it is.
        const uint32_t other = kFighters + (1 - player) * kFighterSize;
        half(f + 0x06, 1), half(other + 0x24, 4), half(other + 0x9E, 100);
        const auto attack = [&](uint32_t move, uint8_t what) {
            ResetCombo(base, f);
            ready(2);
            half(f + 0x26, 4), half(f + 0x28, move), half(f + 0x2A, 1), half(f + 0x44, 0), half(other + 0x26, 0);
            base[f + 0x350] = what;
            base[kInput + 0x11] = 0;
        };
        const auto press = [&](bool pressed) {
            base[kInput + 0x11] = pressed;
            return CancelCombo(base, f, 240);
        };
        const auto hits = [&] {
            half(other + 0x26, 1);
            Touched(base, f);
        };
        attack(0, 2);
        CHECK(!press(true) && !press(false) && base[kGauge + 0x23] == 2);  // it doesn't touch anybody
        hits();
        half(f + 0x44, 9);
        for (int i = 0; i < 9; ++i) CHECK(!press(false));  // pressed a bit before, and it waits while the hit stops the fight
        half(f + 0x44, 0);
        CHECK(press(false) && ComboLeft(base, f) == 240 && base[kGauge + 0x23] == 1);
        CHECK(base[f + 0x27] == 0 && base[f + 0x29] == 1 && base[f + 0x2B] == 0);  // he's about to stand
        CHECK(!press(true) && PressCombo(base, f, 240) == Press::kSwallowed);
        attack(0, 2), hits();
        half(other + 0x26, 0);  // as somebody who blocked is a frame later
        CHECK(press(true));
        attack(0, 2);
        half(other + 0x26, 0);
        Touched(base, f);  // parried
        CHECK(!press(true));
        attack(0, 2), press(true);
        for (int i = 0; i < 10; ++i) press(false);
        hits();
        CHECK(!press(false) && press(true));  // much too early, then once more
        attack(0, 2), hits(), half(f + 0x2A, 0);
        CHECK(!press(true));  // the next move, which hasn't begun
        attack(19, 0x20), hits();
        CHECK(!press(true));  // a Super Art
        attack(17, 8), hits(), half(f + 0x68, 30);
        CHECK(!press(true));  // in the air
        half(f + 0x68, 0);
        attack(0, 2), hits(), half(kGauge + 0x22, 0);
        CHECK(!press(true));  // no stock
        attack(0, 2), hits(), base[0x833C3E50] = 1;
        CHECK(!press(true));  // the round is over
        base[0x833C3E50] = 0;
        // One of the two buttons a frame early: the game asks in the first frames of the normal that it makes.
        attack(0, 2), base[kInput + 0x11] = 1;
        CHECK(PressCombo(base, f, 240) == Press::kSwallowed && !ComboLeft(base, f) && press(false) && ComboLeft(base, f));

        // A fireball: an object that he has out, of command 29
        constexpr uint32_t kObject = 0x8338B680 + 5 * 0x700, kFlags = kInput + 2 * (0xEB + 29);
        for (uint32_t i = 0; i < 8; ++i) half(f + 0x334 + 2 * i, 0xFFFF);
        half(f + 0x334, 5), half(kObject + 0x06, 4), half(kObject + 0x08, 13), word(kObject + 0x390, f), half(kObject + 0x34A, 29);
        half(kObject + 0x24, 1), half(kObject + 0x26, 0), word(kObject + 0x10, other);
        const auto thrown = [&](uint32_t move, uint8_t what) {
            attack(move, what);
            half(other + 0x26, 1);
            Touched(base, kObject);
        };
        thrown(0, 2);
        CHECK(!press(true));  // it hits while he misses with a normal
        thrown(16, 8);
        CHECK(press(true));
        half(f + 0x26, 4), half(f + 0x28, 16), half(f + 0x2A, 1), base[f + 0x221] = 0;
        StepCombo(base, f, 240);
        CHECK(base[f + 0x221] == 0);
        Touched(base, kObject);
        StepCombo(base, f, 240);
        CHECK(base[f + 0x221] == 0x60);  // from now on into special moves and Super Arts
        CHECK(StillOut(base, f, 29) && !StillOut(base, f, 30));
        half(kObject + 0x26, 2);
        CHECK(!StillOut(base, f, 29));  // it fades away
        half(kObject + 0x26, 0);
        const uint32_t done = 0x8338AB20 + 36 * player;
        half(kFlags, 0xC05), half(kFlags + 2, 0x1005), half(kInput + 2 * (0x0B + 30), 7), half(kInput + 2 * (0x0B + 31), 7);
        base[done + 9] = base[done + 10] = 1;
        StepCombo(base, f, 240);
        CHECK(!base[done + 9] && base[done + 10] && !base[kInput + 2 * (0x0B + 30) + 1] && base[kInput + 2 * (0x0B + 31) + 1] == 7);
        half(kFlags, 0), half(kFlags + 2, 0), half(f + 0x334, 0xFFFF);

        // His shadows throw what he threw, 10 and 20 frames later, from where he was.
        constexpr uint32_t kFree = 0x8338B660, kNew = 0x8338B680 + 9 * 0x700;
        const uint32_t frames = 0x8342FF80 + 0x300 * player;
        const auto note = [&](int x, int side) {  // as the game does after each frame
            std::copy_backward(base + frames, base + frames + 0x2F0, base + frames + 0x300);
            half(frames, uint32_t(x)), half(frames + 2, 7), half(frames + 14, 0x55), base[frames + 12] = uint8_t(side);
        };
        ResetCombo(base, f), ready(1), half(kFree, 100), half(f + 0x400, 1), half(f + 0x402, 0x10), half(f + 0x26, 0), half(other + 0x26, 0), half(kNew + 8, 0);
        Threw(base, f, 41);
        CHECK(base[frames + 14] == 0);  // no combo
        base[kInput + 0x11] = 1;
        CHECK(PressCombo(base, f, 240) == Press::kStarted);
        base[f + 0x44D] = 1, Threw(base, f, 41), base[f + 0x44D] = 0;
        CHECK(base[frames + 14] == 0);  // a Super Art's
        Threw(base, f, 41), Threw(base, f, 42);  // two in one frame count as one
        CHECK(ShotsOf(base, f).own == 1);
        note(300, 1);
        for (int i = 1; i <= 25; ++i) {
            note(300 + i, 0);
            CHECK(ShadowThrows(base, f, 0) == (i == 10 ? 42u : 0u) && ShadowThrows(base, f, 1) == (i == 20 ? 42u : 0u));
            if (i != 10) continue;
            half(kFree, 48);
            CHECK(!ShadowThrows(base, f, 0));  // hardly any room left
            half(kFree, 100), base[f + 0x3F8] = 1;
            CHECK(!ShadowThrows(base, f, 0));  // the other one's Super Art stops the fight
            base[f + 0x3F8] = 0, base[0x833C3E50] = 1;
            CHECK(!ShadowThrows(base, f, 0));  // the round is over
            base[0x833C3E50] = 0;
            half(f + 0x64, 999), base[f + 0x0A] = 0, half(f + 0x334, 3);
            {
                ShadowThrow at(base, f, 0);
                CHECK(base[f + 0x64] == 1 && base[f + 0x65] == 300 - 256 && base[f + 0x69] == 7 && base[f + 0x0A] == 1);
                half(f + 0x334, 9), half(f + 0x336, 3), base[kNew] = 1, half(kNew + 6, 4), half(kNew + 8, 13), word(kNew + 0x390, f);
                at.Made();
            }
            CHECK(base[f + 0x64] == 999 / 256 && base[f + 0x0A] == 0 && base[f + 0x335] == 3 && base[f + 0x336] == 0xFF && ShotsOf(base, f).shadows == 1);
        }
        half(kObject + 0x44, 0), base[kObject] = 1;
        StopShots(base, f, 50);
        CHECK(base[kNew + 0x45] == 50 && base[kObject + 0x45] == 0);  // the game stops his own
        half(kNew + 0x21C, 5), base[kNew + 0x2C8] = 12, base[kNew + 0x2CA] = 3, base[kNew + 0x2CC] = base[kNew + 0x2CD] = 10;
        WeakenHit(base, kNew);
        CHECK(base[kNew + 0x2C8] == 3 && !base[kNew + 0x2CA] && base[kNew + 0x2CC] == 10 && !base[kNew + 0x2CD]);
        half(f + 0x26, 4), half(f + 0x28, 16), half(other + 0x26, 1), word(kNew + 0x10, other), base[f + 0x46B] = 0;
        Touched(base, kNew);
        CHECK(!base[f + 0x46B]);  // only his own lets him go on
        for (int i = 0; i < 9; ++i) base[frames + 14] = 0, half(f + 0x334, 5), half(kObject + 0x21C, 5), Threw(base, f, 41);
        base[kObject + 0x2C8] = 12, WeakenHit(base, kObject);
        CHECK(base[kObject + 0x2C8] == 6 && base[kObject + 0x2CA] == 0);  // one of many
        base[kObject + 0x6F0] = 0, WeakenHit(base, kObject);
        CHECK(base[kObject + 0x2C8] == 6);
        std::fill(base + kNew, base + kNew + 0x700, uint8_t(0)), half(f + 0x334, 0xFFFF), half(kObject + 0x21C, 0), half(f + 0x400, 0), base[kInput + 0x11] = 0;
        ResetCombo(base, f);
        ready(2), half(f + 0x26, 0), half(f + 0x28, 0), base[kInput + 0x11] = 1;
        CHECK(PressCombo(base, f, 240) == Press::kStarted);
        half(f + 0x26, 1), half(f + 0x28, 9);
        CHECK(StepCombo(base, f, 240) == End::kHit);
        ready(2), half(f + 0x26, 0), half(f + 0x28, 0);
        CHECK(PressCombo(base, f, 1) == Press::kStarted && StepCombo(base, f, 1) == End::kTime && StepCombo(base, f, 1) == End::kNot);
        ready(2);
        CHECK(PressCombo(base, f, 240) == Press::kStarted);
        StepCombo(base, f, 240), base[kInput + 0x11] = 0;

        // A Super Art while the combo runs
        const uint32_t display = 0x82F07CA8 + 0x34 * player;
        base[display + 0x24] = 1, base[display + 0x25] = 2;
        const std::vector<uint8_t> record(base + f, base + f + kFighterSize), gauge(base + kGauge, base + kGauge + 0x2C);
        {
            SuperInCombo combo(base, f);
            CHECK(!ComboLeft(base, f) && base[kGauge + 0x0A] == 1 && base[kGauge + 0x10] == 1 && base[kGauge + 0x19] == 33 && flags(f) == kOff);
        }
        CHECK(std::equal(record.begin(), record.end(), base + f) && std::equal(gauge.begin(), gauge.end(), base + kGauge));  // none came out
        CHECK(base[display + 0x25] == 2);
        half(kGauge + 0x22, 0);
        {
            SuperInCombo combo(base, f);
            CHECK(ComboLeft(base, f) && base[kGauge + 0x0A] == 0xFF);  // without a stock there's none
        }
        half(kGauge + 0x22, 1);
        {
            SuperInCombo combo(base, f);
            base[kGauge + 0x0A] = 0xFF;  // as the game does when one comes out
            combo.CameOut();
        }
        CHECK(!ComboLeft(base, f) && base[kGauge + 0x23] == 1 && base[kGauge + 0x0A] == 0xFF && !base[kGauge + 0x13] && flags(f) == kOff);
        CHECK(base[f + 0x400] == 0 && base[f + 0x401] == 0 && base[display + 0x25] == 4);
        half(f + 0x26, 0), half(f + 0x28, 0), half(other + 0x26, 0);

        // The K.O.: the purple burst is for the winner's own combo, and not for a Super Art
        constexpr uint32_t kDown = 0x834305C0, kLastHit = 0x83431098, kBurst = 0x8338B680 + 7 * 0x700;
        half(kDown, 2), base[0x83435DB2] = uint8_t(player), half(f + 0x468, 50);
        CHECK(FinishedByCombo(base));
        for (const uint32_t super : {0x80u, 0x100u, 0x800u}) {
            half(kLastHit, super);
            CHECK(!FinishedByCombo(base));
        }
        half(kLastHit, 0x200), base[0x83435DB2] = uint8_t(1 - player);
        CHECK(!FinishedByCombo(base));  // the one in a combo lost
        base[0x83435DB2] = uint8_t(player), half(kDown + 2, 1);
        CHECK(!FinishedByCombo(base));  // both are down: the winner's number is an old one then
        half(kDown + 2, 0), half(kDown, 1);
        CHECK(!FinishedByCombo(base));  // nobody is
        half(kDown, 2), half(f + 0x468, 0);
        CHECK(!FinishedByCombo(base) && !MarkBurst(base));
        base[kBurst] = 1, half(kBurst + 8, 0x85), half(kBurst + 0x24, 2);
        CHECK(!MarkBurst(base) && !base[kBurst + 0x6F1]);  // one that plays already
        half(kBurst + 0x24, 0);
        CHECK(!base[kBurst + 0x6F1] && MarkBurst(base) && base[kBurst + 0x6F1] == 1);
        std::fill(base + kBurst, base + kBurst + 0x700, uint8_t(0)), half(kDown, 0), half(kLastHit, 0);
    }
    if (!g_failed) std::puts("all checks passed");
    return g_failed != 0;
}
