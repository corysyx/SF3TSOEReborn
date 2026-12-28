#include "moves/plates.h"

#include <algorithm>
#include <iterator>
#include <span>

namespace sf3tsoereborn::moves {
namespace {

constexpr uint16_t kOursBit = 0x4000;

// Where the letters are in the game's pictures of the names: sheet, left, width, top. Each has its shadow three dots around it.
struct Letter { char letter; int sheet, x, wide, y; };
constexpr Letter kLetters[] = {
    {'-', 1, 648, 9, 500},
    {'A', 0, 735, 23, 500},
    {'B', 0, 567, 18, 500},
    {'C', 0, 793, 19, 500},
    {'D', 0, 710, 18, 500},
    {'E', 0, 673, 14, 500},
    {'F', 1, 187, 14, 375},
    {'G', 1, 73, 22, 375},
    {'H', 1, 102, 17, 375},
    {'I', 1, 1217, 3, 0},
    {'J', 1, 216, 10, 375},
    {'K', 1, 1358, 19, 0},
    {'L', 1, 1090, 15, 0},
    {'M', 1, 651, 22, 0},
    {'N', 0, 766, 18, 500},
    {'O', 1, 158, 22, 375},
    {'P', 0, 112, 17, 125},
    {'R', 0, 594, 17, 500},
    {'S', 1, 1272, 17, 0},
    {'T', 1, 1164, 17, 0},
    {'U', 1, 233, 19, 375},
    {'V', 0, 645, 19, 500},
    {'W', 0, 754, 29, 625},
    {'Y', 0, 84, 20, 125},
    {'Z', 0, 1342, 16, 750},
};
constexpr int kAround = 3, kLetterHigh = 42, kBetween = 5, kSpace = 12;

// The game's lettering has no numbers, no Q and only a very wide X. These are put together from parts of its letters. `wide`: from one to
// the next, as for a letter. Of each part: the place in the sheet, where it goes from the left and the top of a letter, and its size.
struct Part { int sheet, x, y, wide, high; float left, top, size_wide, size_high; };
struct Made { char letter; int wide; std::span<const Part> parts; };
constexpr Part kPart0[]{{1, 155, 375, 28, 42, 0, 0, 1, 1}, {0, 602, 523, 12, 16, 14, 24, 1, 1}};
constexpr Part kPart1[]{{1, 1070, 750, 42, 42, 0, 1, 0.62, 0.94}};
constexpr Part kPart2[]{{1, 155, 375, 28, 42, 0, 0, 0.86, 1}};
constexpr Part kPart3[]{{1, 1214, 0, 9, 42, 0, 0, 1, 1}};
constexpr Part kPart4[]{{0, 1339, 767, 22, 25, 0, 17, 1, 1}, {1, 155, 375, 28, 18, 0, 0, 0.79, 1}};
constexpr Part kPart5[]{{0, 573, 500, 15, 42, 2, 0, 1, 1}};
constexpr Part kPart6[]{{1, 109, 375, 13, 42, 10, 0, 1, 1}, {1, 99, 375, 12, 25, 0, 0, 1, 1}};
constexpr Part kPart7[]{{1, 1269, 17, 23, 25, 0, 17, 1, 1}, {0, 670, 500, 20, 20, 1, 0, 1, 1}};
constexpr Part kPart8[]{{1, 155, 375, 28, 15, 0, 0, 0.86, 1}, {1, 155, 390, 13, 27, 0, 15, 0.86, 1}, {1, 155, 377, 28, 38, 0, 16, 0.86, 0.6}};
constexpr Part kPart9[]{{0, 1339, 750, 22, 31, 0, 0, 1, 1}};
constexpr Part kPart10[]{{1, 155, 377, 28, 38, 1, 1, 0.8, 0.5}, {1, 155, 377, 28, 38, 0, 17, 0.86, 0.57}};
constexpr Part kPart11[]{{1, 155, 402, 28, 15, 0, 27, 0.86, 1}, {1, 170, 375, 13, 27, 12.9, 0, 0.86, 1}, {1, 155, 377, 28, 38, 0, 2, 0.86, 0.6}};
constexpr Made kMade[] = {{'Q', 22, kPart0}, {'X', 20, kPart1}, {'0', 18, kPart2}, {'1', 3, kPart3}, {'2', 16, kPart4}, {'3', 14, kPart5}, {'4', 17, kPart6}, {'5', 16, kPart7}, {'6', 18, kPart8}, {'7', 16, kPart9}, {'8', 18, kPart10}, {'9', 18, kPart11}};

const Made* MadeOf(char c)
{
    const auto found = std::ranges::find(kMade, c, &Made::letter);
    return found == std::end(kMade) ? nullptr : &*found;
}
int WideOf(char c)
{
    if (const Made* const made = MadeOf(c)) return made->wide;
    const auto found = std::ranges::find(kLetters, c, &Letter::letter);
    return found == std::end(kLetters) ? 0 : found->wide;
}
float Wide(std::string_view text)
{
    float wide = 0;
    for (const char c : text) wide += WideOf(c) ? float(WideOf(c) + kBetween) : float(kSpace);
    return text.empty() ? 0 : wide - kBetween;
}

}  // namespace

std::vector<Plate> PlatesOf(const std::array<Custom, kSlots>& customs)
{
    if (std::ranges::none_of(customs, &Custom::used)) return {};
    std::vector<Plate> plates{{0, "ORIGINAL"}};
    for (int slot = 0; slot < kSlots; ++slot)
        if (customs[size_t(slot)].used) plates.push_back({slot + 1, NameOf(customs[size_t(slot)], slot)});
    return plates;
}

bool IsOurs(uint16_t kept) { return kept < 0x8000 && (kept & kOursBit); }
uint16_t Keep(const Choosing& now) { return uint16_t(kOursBit | now.row | now.art << 2 | now.plate << 4); }
Choosing Kept(uint16_t kept) { return {kept >> 2 & 3, kept & 3, kept >> 4 & 7}; }

bool HasChoice(uint8_t kept) { return kept < 0x80 && (kept & 0x40); }
uint8_t KeepChoice(int art, int custom) { return uint8_t(0x40 | art | custom << 2); }
int ArtOf(uint8_t kept) { return HasChoice(kept) ? kept & 3 : kept; }
int ChoiceOf(uint8_t kept) { return kept >> 2 & 7; }

int PlateAt(const Choosing& now, int row, int plates)
{
    if (plates < 1) return 0;
    const int steps = (row - now.row + 3) % 3;
    return (now.plate + (steps == 1 ? 1 : steps == 2 ? plates - 1 : 0)) % plates;
}

void Moved(Choosing& now, int row, int plates)
{
    now.plate = PlateAt(now, row, plates);
    now.row = row;
}

std::vector<Piece> Words(std::string_view name)
{
    constexpr float kTop = -21, kWidest = 330;
    std::vector<Piece> out;
    const float wide = Wide(name), size = std::min(1.0f, kWidest / std::max(wide, 1.0f));
    float left = -wide * size / 2;
    for (const char c : name) {
        const int own = WideOf(c);
        if (const Made* const made = MadeOf(c)) {
            for (const Part& part : made->parts)
                out.push_back({part.sheet, part.x, part.y, part.wide, part.high, left + (part.left - kAround) * size, (kTop + part.top) * size, part.size_wide * size, part.size_high * size});
        } else if (own) {
            const auto found = std::ranges::find(kLetters, c, &Letter::letter);
            out.push_back({found->sheet, found->x - kAround, found->y, own + 2 * kAround, kLetterHigh, left - kAround * size, kTop * size, size, size});
        }
        left += float(own ? own + kBetween : kSpace) * size;
    }
    return out;
}

}  // namespace sf3tsoereborn::moves
