// Custom Combo on a made-up fighter. That the game's own gauge and cancels go along with it was checked by running its code.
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
    }
    if (!g_failed) std::puts("all checks passed");
    return g_failed != 0;
}
