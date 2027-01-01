// Super Arts that need a full gauge, and the gauge's numbers, on made-up memory. The steps between are what the game's own code does
// (0x82341B98 and 0x82342010); the real code was run with these around it for every fighter, Super Art and S.A. Stocks setting.
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <vector>

#include "check.h"
#include "rules/custom_combo.h"
#include "rules/full_gauge.h"
#include "rules/gauge_numbers.h"
#include "rules/resurrection.h"

using namespace sf3tsoereborn::rules;

int main()
{
    std::vector<uint8_t> memory(0x83500000);  // zeros take no real memory until touched
    uint8_t* const base = memory.data();
    const auto half = [&](uint32_t at, uint32_t v) { base[at] = uint8_t(v >> 8), base[at + 1] = uint8_t(v); };
    const auto word = [&](uint32_t at, uint32_t v) { half(at, v >> 16), half(at + 2, v); };
    const auto get = [&](uint32_t at) { return int(base[at] << 8 | base[at + 1]); };
    const auto get4 = [&](uint32_t at) { return uint32_t(get(at)) << 16 | uint32_t(get(at + 2)); };
    constexpr uint32_t kGauge = 0x2000, kAkuma = 14;
    constexpr uint32_t kMost = kGauge + 0x20, kStocks = kGauge + 0x22, kFilled = kGauge + 0x18, kFull = kGauge + 0x09, kAll = kGauge + 0x27;

    // Resurrection: only the computer's Gill, and not in training. Each fighter by his own record, whatever the other one is.
    for (int mode = 0; mode <= 5; ++mode)
        for (const int people : {0, 1, 2, 3}) {
            base[kModeAt] = uint8_t(mode);
            for (const uint32_t player : {0u, 1u}) base[kFighters + player * kFighterSize + kByPerson] = uint8_t(people >> player & 1);
            for (const uint32_t player : {0u, 1u})
                CHECK(MayRevive(base, kFighters + player * kFighterSize) == (!(people >> player & 1) && mode != 3 && mode != 4));
        }
    static_assert(ComputerMayRevive(0, false) && !ComputerMayRevive(0, true) && !ComputerMayRevive(1, true) && !ComputerMayRevive(2, true));
    static_assert(ComputerMayRevive(5, false) && !ComputerMayRevive(5, true) && !ComputerMayRevive(3, false) && !ComputerMayRevive(4, false));
    base[kModeAt] = 0, base[kFighters + kByPerson] = 0, base[kFighters + kFighterSize + kByPerson] = 0;

    for (const uint32_t player : {0u, 1u}) {
        const uint32_t f = kFighters + player * kFighterSize;
        half(f + 0x08, player), word(f + 0x3CC, kGauge);
        base[0x83430FBC + player] = kAkuma;
        half(0x82105080 + 16 * 4 * kAkuma + 0x0A, 2), half(0x82105580 + 16 * 4 * kAkuma + 0x0A, 3);
        const auto set = [&](int stocks, int most) { half(kStocks, uint32_t(stocks)), half(kMost, uint32_t(most)), half(kFilled, 37), base[kFull] = 0, base[kAll] = 0; };

        set(5, 5);
        CHECK(FullSuperStocks(base, f) == 2);
        base[0x8342FF60 + player] = 1;  // all Super Arts available
        CHECK(FullSuperStocks(base, f) == 3);
        base[0x8342FF60 + player] = 0;
        set(1, 1);
        CHECK(FullSuperStocks(base, f) == 1);  // fewer than normal: whatever there is

        for (int most = 1; most <= 5; ++most) {
            for (int stocks = 0; stocks <= most; ++stocks) {
                const int need = std::min(2, most);
                set(stocks, most);
                {
                    const FullSuperStep step(base, f);
                    CHECK((get(kStocks) == get(kMost)) == (stocks >= need));  // the game's own question
                }
                CHECK(get(kStocks) == stocks && get(kMost) == most && get(kFilled) == 37);
                if (stocks < need) continue;
                {
                    const FullSuperStep step(base, f);
                    half(kStocks, 0), word(kFilled, 0);  // spent
                }
                CHECK(get(kStocks) == stocks - need && get(kMost) == most && get(kFilled) == (most > 2 ? 37 : 0));
                // Oro's strong ones
                set(stocks, most);
                base[kAll] = 1, base[kFull] = 1;
                {
                    const SuperStep step(base, f);
                    CHECK(base[kFull] == (stocks < most && most > 2 ? 0 : 1));
                    half(kStocks, 0);
                }
                CHECK(get(kStocks) == stocks - need && base[kFull] == 1);
                // and an ordinary one
                set(stocks, most);
                {
                    const SuperStep step(base, f);
                    half(kStocks, uint32_t(stocks - 1));
                }
                CHECK(get(kStocks) == stocks - 1);
            }
        }
        set(4, 5);
        half(f + 0x468, 100);  // a custom combo, which a Super Art can end: the same
        {
            const int need = FullSuperStocks(base, f);
            const FullSuperStep step(base, f);
            CHECK(get(kStocks) == need && get(kMost) == need);
        }
        half(f + 0x468, 0);
    }

    // The numbers: 77 is the picture of a stored 0, 81 and 84 those of a most of 0 without and with something stored.
    constexpr uint32_t kPictures = 0x82E488F8, kZero = kPictures + 77 * 140, kRoom = 0x3004;
    const auto put = [&](uint32_t at, float v) { word(at, std::bit_cast<uint32_t>(v)); };
    word(kZero + 0x44, 616), word(kZero + 0x48, 272);
    constexpr uint32_t kParts[2][2] = {{0x82ED2200, 0x82ED2218}, {0x82ED2260, 0x82ED2278}};
    for (const bool loaded : {false, true}) {
        if (loaded) put(kZero + 0x6C, 616 / 1232.f), put(kZero + 0x70, 272 / 1280.f);
        for (int most = 1; most <= 9; ++most) {
            for (int stored = 0; stored <= most; ++stored) {
                const int game[] = {77 + stored, (stored ? 84 : 81) + most};
                for (uint32_t player = 0; player < 2; ++player) {
                    half(0x82F07CB6 + 0x34 * player, uint32_t(stored)), half(0x82F07CB8 + 0x34 * player, uint32_t(most));
                    for (int i = 0; i < 2; ++i) word(kParts[player][i] + 0x0C, uint32_t(game[i])), word(kParts[player][i] + 0x14, 1);
                }
                FixGaugeNumbers(base, kRoom);
                for (uint32_t player = 0; player < 2; ++player) {
                    for (int i = 0; i < 2; ++i) {
                        const uint32_t shown = get4(kParts[player][i] + 0x0C);
                        const bool ours = loaded && (i ? most > 3 : stored > 4);
                        CHECK((shown != uint32_t(game[i])) == ours);
                        if (!ours) continue;
                        const uint32_t at = kPictures + shown * 140;
                        CHECK(at >= kRoom && at + 140 <= kRoom + kNumberRoom);
                        CHECK(std::abs(std::bit_cast<float>(get4(at + 0x6C)) * 1232 - float(get4(at + 0x44))) < 0.01f);
                    }
                }
            }
        }
    }
    if (!g_failed) std::puts("all checks passed");
    return g_failed != 0;
}
