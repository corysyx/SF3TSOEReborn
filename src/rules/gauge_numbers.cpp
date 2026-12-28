#include "rules/gauge_numbers.h"

#include <bit>
#include <cmath>
#include <cstring>

namespace sf3tsoereborn::rules {
namespace {

// A picture: its file's name, which texture that is, where it is in the file, then what's drawn: the corners as parts of the
// texture, and a colour it's multiplied by.
constexpr uint32_t kPictures = 0x82E488F8, kPictureSize = 0x8C;
constexpr uint32_t kLeft = 0x44, kTop = 0x48, kWide = 0x4C, kHigh = 0x50, kCorners = 0x6C, kTint = 0x7C;

// What's on screen: 24 bytes for each part, with the number of its picture. For each player the stocks stored, then the most.
constexpr uint32_t kPicture = 0x0C, kShown = 0x14;
constexpr uint32_t kStored[] = {0x82ED2200, 0x82ED2260}, kMost[] = {0x82ED2218, 0x82ED2278};
constexpr uint32_t kGauges = 0x82F07CA8, kGaugeSize = 0x34, kStoredNumber = 0x0E, kMostNumber = 0x10;  // what they should say
constexpr int kFirstStored = 0x4D, kFirstMostEmpty = 0x51, kFirstMost = 0x54;  // the pictures of 0
constexpr int kLastStored = 4, kLastMost = 3;

struct Digit {
    int left, wide;
};
// The digits 0 to 9 of the timer: golden ones, and the same in near white further down.
constexpr Digit kDigits[] = {{616, 50}, {678, 49}, {737, 50}, {798, 46}, {854, 56}, {918, 47}, {978, 49}, {1038, 49}, {1097, 50}, {1157, 49}};
struct Look {
    int top, high;           // in the file
    int drawn_wide, drawn_high;
    uint32_t tint;
};
constexpr Look kStoredLook{400, 84, 25, 40, 0xFFFFD496};
constexpr Look kMostEmptyLook{780, 82, 22, 26, 0xFF2A4CE0};  // blue while nothing is stored, red after
constexpr Look kMostLook{780, 82, 22, 26, 0xFFE4360C};

uint32_t Word(const uint8_t* base, uint32_t at)
{
    return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
}
void PutWord(uint8_t* base, uint32_t at, uint32_t value)
{
    for (int i = 0; i < 4; ++i) base[at + i] = uint8_t(value >> (24 - 8 * i));
}
int Half(const uint8_t* base, uint32_t at) { return int16_t(base[at] << 8 | base[at + 1]); }

// `part` shows `number` in this look, from the picture made at `at`. Nothing changes while the file isn't loaded.
void Show(uint8_t* base, uint32_t part, uint32_t at, int number, const Look& look)
{
    const uint32_t from = kPictures + kFirstStored * kPictureSize;
    const float left = std::bit_cast<float>(Word(base, from + kCorners)), top = std::bit_cast<float>(Word(base, from + kCorners + 4));
    if (!std::isfinite(left) || !std::isfinite(top) || left <= 0 || top <= 0) return;
    // The file may be a bigger one with sharper art, so its size is worked out from a picture the game has worked out itself.
    const float across = left / float(Word(base, from + kLeft)), down = top / float(Word(base, from + kTop));
    const Digit& digit = kDigits[number];
    const float corners[] = {float(digit.left) * across, float(look.top) * down, float(digit.left + digit.wide) * across,
                             float(look.top + look.high) * down};
    std::memcpy(base + at, base + from, kPictureSize);
    for (uint32_t i = 0; i < 4; ++i) PutWord(base, at + kCorners + 4 * i, std::bit_cast<uint32_t>(corners[i]));
    PutWord(base, at + kLeft, uint32_t(digit.left));
    PutWord(base, at + kTop, uint32_t(look.top));
    PutWord(base, at + kWide, uint32_t(look.drawn_wide));
    PutWord(base, at + kHigh, uint32_t(look.drawn_high));
    PutWord(base, at + kTint, look.tint);
    PutWord(base, part + kPicture, uint32_t(int32_t(at - kPictures) / int32_t(kPictureSize)));
}

}  // namespace

void FixGaugeNumbers(uint8_t* base, uint32_t room)
{
    // The game finds a picture by its number, so ours have to be a whole number of pictures away from its own list.
    const int32_t past = int32_t(room - kPictures) % int32_t(kPictureSize);
    uint32_t at = room + uint32_t(past > 0 ? int32_t(kPictureSize) - past : -past);
    for (uint32_t player = 0; player < 2; ++player) {
        const uint32_t gauge = kGauges + kGaugeSize * player;
        const int stored = Half(base, gauge + kStoredNumber), most = Half(base, gauge + kMostNumber);
        // Only where the game put exactly this number; there's nothing to fix while it shows MAX or a custom combo's time.
        const bool any = stored > 0;
        if (stored > kLastStored && stored <= 9 && Word(base, kStored[player] + kShown) &&
            int32_t(Word(base, kStored[player] + kPicture)) == kFirstStored + stored)
            Show(base, kStored[player], at, stored, kStoredLook);
        at += kPictureSize;
        if (most > kLastMost && most <= 9 && Word(base, kMost[player] + kShown) &&
            int32_t(Word(base, kMost[player] + kPicture)) == (any ? kFirstMost : kFirstMostEmpty) + most)
            Show(base, kMost[player], at, most, any ? kMostLook : kMostEmptyLook);
        at += kPictureSize;
    }
}

}  // namespace sf3tsoereborn::rules
