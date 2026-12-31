// Button release input on made-up buttons. That the game's own code does what's meant with it was checked by running that code.
#include <cstdio>
#include <vector>

#include "check.h"
#include "moves/button_release.h"

using namespace sf3tsoereborn::moves;

int main()
{
    std::vector<uint8_t> memory(0x83500000);  // zeros take no real memory until touched
    uint8_t* const base = memory.data();
    const auto half = [&](uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; };
    const auto put = [&](uint32_t at, uint32_t v) { base[at] = uint8_t(v >> 8), base[at + 1] = uint8_t(v); };
    const auto word = [&](uint32_t at, uint32_t v) { put(at, v >> 16), put(at + 2, v); };

    // Buttons held in frame after frame, taken in as the game does it (0x8233DB98), two at once with their extra bit.
    const auto two = [](uint32_t b) { return (b & (b - 1)) != 0; };
    for (const int player : {0, 1}) {
        const uint32_t input = 0x83437420 + 0x406 * uint32_t(player);
        uint32_t raw_before = 0, now_before = 0;
        const auto frame = [&](uint32_t raw) {
            const uint32_t down = raw & ~raw_before, up = raw_before & ~raw;
            uint32_t now = raw;
            if (two(down & 0x70) || two(up & 0x70)) now |= 0x80;
            if (two(down & 0x700) || two(up & 0x700)) now |= 0x800;
            const uint32_t pressed = now & ~now_before, released = now_before & ~now;
            put(input + 2, now), put(input + 4, now_before), put(input + 6, pressed), put(input + 8, released & 0x770), put(input + 10, pressed | released);
            raw_before = raw, now_before = now;
            const uint32_t games = half(input + 10);
            OnlyPresses(base, player);
            CHECK(half(input + 6) == pressed && half(input + 8) == (released & 0x770));
            return std::pair{games, half(input + 10)};
        };
        const auto check = [&](uint32_t raw, uint32_t games, uint32_t ours) {
            const auto [is, becomes] = frame(raw);
            if (is != games || becomes != ours) std::printf("%x: %x %x\n", raw, is, becomes);
            CHECK(is == games && becomes == ours);
        };
        check(0x10, 0x10, 0x10);
        check(0x12, 0x02, 0x02);    // the stick stays as it is
        check(0x02, 0x10, 0);       // let go
        check(0x30, 0xB2, 0xB2);    // two at once, for an EX move
        check(0x30, 0x80, 0x80);    // and still so in the next frame, as in the game
        check(0x30, 0, 0);
        check(0, 0xB0, 0);          // both let go: nothing, also in the frame after
        check(0, 0x80, 0);
        check(0x600, 0xE00, 0xE00);
        check(0x010, 0x610, 0x010);  // both up already, and a punch down
        check(0x120, 0x930, 0x120);  // one up and two others down
        check(0, 0x120, 0);
        put(input + 8, 0x40);
        {
            const NoReleases none(base, player);
            CHECK(half(input + 8) == 0);
        }
        CHECK(half(input + 8) == 0x40);
    }

    // What goes to the other PC: the whole word but for our bit
    constexpr uint32_t kWord = 0x2000;
    for (const uint32_t held : {0u, 0x0FFFFFFFu, 0x00012345u})
        for (const bool off : {false, true}) {
            word(kWord, held);
            MarkInput(base, kWord, off);
            CHECK((half(kWord) << 16 | half(kWord + 2)) == (off ? held | kReleaseOff : held));
            MarkInput(base, kWord, off);  // twice is as good as once
            CHECK(TakeMark(base, kWord) == off && (half(kWord) << 16 | half(kWord + 2)) == held && !TakeMark(base, kWord));
        }

    // Who plays which side
    CHECK(UserOf(base, 0) == 0 && UserOf(base, 1) == 1 && OwnUser(base) == 0);
    constexpr uint32_t kList = 0x3000, kFirst = 0x4000, kSecond = 0x5000, kGame = 0x6000;
    word(0x83358608, kList), word(kList + 0x18, kFirst), word(kList + 0x1C, kSecond);
    word(kFirst + 4, 0), word(kFirst + 0x28, 1), word(kSecond + 4, 1), word(kSecond + 0x28, 0);  // the second controller took the left side
    CHECK(UserOf(base, 0) == 1 && UserOf(base, 1) == 0);
    word(kSecond + 4, 3);  // a place that's free
    CHECK(UserOf(base, 1) == 1);
    word(kFirst + 0x28, 0xFE);
    CHECK(UserOf(base, 0) == 0);
    word(0x82F043DC, kGame), word(kGame + 0x44, 1);
    CHECK(OwnUser(base) == 1);

    // A recording
    base[0x83431072] = 1;
    constexpr uint32_t kUnused = 0x83440320 + 72 + 69, kPutDown = 0x83438980 + 0x328 + 69;
    {
        const MarkRecording mark(base, false, true);
        base[kPutDown] = base[kUnused];
    }
    CHECK(base[kUnused] == 0 && !OffInRecording(base, 0) && OffInRecording(base, 1));
    base[0x83436009] = 3;
    CHECK(!PlaysRecording(base, 0) && PlaysRecording(base, 1));

    if (!g_failed) std::printf("button_release_test: ok\n");
    return g_failed != 0;
}
