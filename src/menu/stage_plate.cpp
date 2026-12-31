#include "menu/stage_plate.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <span>

namespace sf3tsoereborn::menu {
namespace {

// Where the white of each letter begins in the picture, the row that its line begins at, and how wide the white is. The black around it takes
// three dots more, and a soft edge one. `around`: how much of that to take, less where the next letter in the picture is close.
struct Letter { char letter; int x, y, wide, around = 4; };
constexpr Letter kBig[] = {
    {'A', 715, 480, 36}, {'B', 142, 1120, 33}, {'C', 948, 480, 25}, {'D', 997, 160, 33}, {'E', 826, 480, 25},
    {'F', 744, 320, 24}, {'G', 806, 960, 32}, {'H', 655, 960, 34}, {'I', 918, 480, 12}, {'J', 172, 640, 21},
    {'K', 887, 960, 34}, {'L', 368, 1120, 24}, {'M', 766, 480, 41}, {'N', 356, 640, 33}, {'O', 705, 960, 34},
    {'P', 260, 640, 31}, {'R', 867, 480, 33}, {'S', 847, 1600, 27}, {'U', 795, 1600, 33}, {'W', 336, 160, 56, 3},
    {'X', 841, 1280, 35}, {'Y', 306, 1280, 31}, {'Z', 293, 1120, 27},
};
constexpr Letter kSmall[] = {
    {'-', 823, 1540, 8}, {'A', 81, 1502, 21}, {'B', 825, 382, 19}, {'C', 782, 1700, 14}, {'D', 893, 1022, 19},
    {'E', 987, 580, 14}, {'F', 274, 862, 13}, {'G', 842, 1022, 18}, {'H', 144, 1700, 19}, {'I', 275, 1502, 6},
    {'J', 168, 862, 12}, {'K', 111, 702, 18}, {'L', 213, 222, 13}, {'M', 878, 382, 23}, {'N', 1039, 542, 19},
    {'O', 1008, 542, 19}, {'P', 535, 702, 19}, {'Q', 880, 1662, 19}, {'R', 370, 702, 19}, {'S', 4, 702, 15},
    {'T', 1098, 1502, 17}, {'U', 764, 1540, 19}, {'V', 236, 1342, 20, 3}, {'W', 239, 1662, 31, 3}, {'X', 832, 580, 19},
    {'Y', 193, 740, 17}, {'Z', 57, 702, 16, 3},
};
constexpr int kBigHigh = 47, kSmallHigh = 32;

// From "1P HANDICAP" and "2P HANDICAP" in the same picture, whose letters are 25 dots high and not 23
struct Number { char letter; int x, y, wide, high, down; };  // `down`: from the piece's upper edge to the white's
constexpr Number kNumbers[] = {{'1', 123, 0, 19, 32, 3}, {'2', 124, 39, 18, 33, 4}};
constexpr float kNumberSize = 0.92f;
constexpr int kSmallDown = 4;  // the same, of a small letter

// No name of the game's has a large T. This is an I with the left end of a Z's upper bar and the right end of an E's. The game doesn't draw
// them in this order, so where two lie on each other they're both white: the black beside the I begins below the bar.
struct Part { int x, down, wide, high, left; char of; };
constexpr int kBarHigh = 14;
constexpr Part kT[] = {
    {-4, 0, 15, kBarHigh, -4, 'Z'}, {14, 0, 15, kBarHigh, 19, 'E'}, {1, 0, 10, kBigHigh, 10, 'I'}, {-4, 12, 20, kBigHigh - 12, 5, 'I'}};
constexpr int kTWide = 30;
// A large letter that isn't there and isn't a T is the small one, made as high: the white of the large ones is 40 dots high.
constexpr float kMadeLarge = 40.0f / 23.0f;

// The space between the white of two letters is this, and more or less on each side of some: measured from all of the game's names.
struct Side { char letter; float left, right; };
constexpr Side kBigSides[] = {
    {'A', -2.5f, -1.8f}, {'B', 1.3f, 2.2f}, {'C', 0, -0.6f}, {'D', 0.2f, 1}, {'E', 0.8f, -1.2f}, {'F', 1, -2}, {'G', 0.8f, 0.6f}, {'H', 1.8f, 2.1f},
    {'I', 0.9f, 2.1f}, {'J', -1, 1}, {'K', 1.4f, -2}, {'L', 1, -2.1f}, {'M', 0.7f, 1.9f}, {'N', 1.3f, 2.7f}, {'O', 0.6f, 1.7f}, {'P', 1.3f, -1},
    {'R', 1, 0.8f}, {'S', -0.4f, 0.1f}, {'T', -2.5f, -2}, {'U', 1, 1.4f}, {'V', -3, -2}, {'W', -1.6f, -2.1f}, {'X', -2.4f, -2.6f}, {'Y', -3.9f, -1.6f}, {'Z', -2, -0.7f}};
constexpr Side kSmallSides[] = {
    {'-', -0.5f, -1}, {'A', -1.3f, -0.9f}, {'C', 0.7f, -0.2f}, {'D', 1.3f, 1.3f}, {'E', 0.8f, -0.2f}, {'F', 1.3f, 0.4f}, {'G', 0.8f, -0.1f}, {'H', 1, 1.1f},
    {'I', 0.6f, 1.8f}, {'J', -0.7f, 1.5f}, {'K', 1, -0.5f}, {'L', 0.9f, -1.4f}, {'M', 0.6f, 0.9f}, {'N', 0.9f, 1.2f}, {'O', 0.4f, 0.7f}, {'P', 1.1f, -0.4f},
    {'Q', -1.1f, -1.2f}, {'R', 0.9f, 0.9f}, {'T', -1.5f, -0.9f}, {'U', 0.2f, 0.5f}, {'V', -1.9f, -0.8f}, {'W', -2.4f, -1.5f}, {'X', -0.9f, -0.9f}, {'Y', -1.5f, -0.6f},
    {'Z', -0.5f, -0.7f}};

// The game spaces short names of countries wider than HONG KONG.
constexpr float kBigBetween = 16, kBigBetweenLong = 13.4f, kSmallBetween = 9.1f, kBigSpace = 47, kSmallSpace = 31.5f;
constexpr int kLong = 8;  // letters
constexpr float kMiddle = 276;  // of the game's own names, on average: a little left of the middle of the piece
struct Row { bool big; int top, high; };
constexpr Row kRows[] = {{true, 0, 46}, {false, 62, 30}, {false, 100, 30}};

const Letter* Find(std::span<const Letter> letters, char c)
{
    const auto found = std::ranges::find(letters, c, &Letter::letter);
    return found == letters.end() ? nullptr : &*found;
}

// In this lettering these three numbers look like letters.
char Same(char c) { return c == '0' ? 'O' : c == '5' ? 'S' : c == '8' ? 'B' : c; }

struct Drawn {
    float wide = 0;                  // of the white
    std::vector<PlatePiece> pieces;  // from the left of the white and the top of the line
};
std::optional<Drawn> SmallLetter(char c)
{
    if (c == '\'') {  // the upper end of an I
        const Letter* const from = Find(kSmall, 'I');
        return Drawn{float(from->wide), {{from->x - from->around, from->y, from->wide + 2 * from->around, 13, float(-from->around), 0, 1}}};
    }
    if (const Letter* const letter = Find(kSmall, c))
        return Drawn{float(letter->wide), {{letter->x - letter->around, letter->y, letter->wide + 2 * letter->around, kSmallHigh, float(-letter->around), 0, 1}}};
    const auto number = std::ranges::find(kNumbers, c, &Number::letter);
    if (number == std::end(kNumbers)) return std::nullopt;
    return Drawn{float(number->wide) * kNumberSize,
                 {{number->x - 4, number->y, number->wide + 8, number->high, -4 * kNumberSize, float(kSmallDown) - float(number->down) * kNumberSize, kNumberSize}}};
}
std::optional<Drawn> BigLetter(char c)
{
    if (c == 'T') {
        Drawn drawn{float(kTWide), {}};
        for (const Part& part : kT) {
            const Letter* const from = Find(kBig, part.of);
            drawn.pieces.push_back({from->x + part.x, from->y + part.down, part.wide, part.high, float(part.left), float(part.down), 1});
        }
        return drawn;
    }
    if (const Letter* const letter = Find(kBig, c))
        return Drawn{float(letter->wide), {{letter->x - letter->around, letter->y, letter->wide + 2 * letter->around, kBigHigh, float(-letter->around), 0, 1}}};
    auto drawn = SmallLetter(c);
    if (!drawn) return std::nullopt;
    drawn->wide *= kMadeLarge;
    for (PlatePiece& piece : drawn->pieces)  // the white begins 3 dots down in a large line
        piece.left *= kMadeLarge, piece.top = 3 + (piece.top - kSmallDown) * kMadeLarge, piece.size *= kMadeLarge;
    return drawn;
}
std::optional<Drawn> Draw(char c, bool big) { return big ? BigLetter(Same(c)) : SmallLetter(Same(c)); }

Side SideOf(char c, bool big)
{
    const std::span<const Side> sides = big ? std::span<const Side>(kBigSides) : kSmallSides;
    const auto found = std::ranges::find(sides, Same(c), &Side::letter);
    return found == sides.end() ? Side{c, 0, 0} : *found;
}

void AddLine(std::vector<PlatePiece>& out, std::string_view line, const Row& row)
{
    const auto letters = std::ranges::count_if(line, [&](char c) { return Draw(c, row.big).has_value(); });
    const float between = !row.big ? kSmallBetween : letters >= kLong ? kBigBetweenLong : kBigBetween, space = row.big ? kBigSpace : kSmallSpace;
    std::vector<PlatePiece> pieces;
    float at = 0;
    char before = 0;
    bool spaced = false;
    for (const char c : line) {
        spaced |= c == ' ';
        const auto drawn = Draw(c, row.big);
        if (!drawn) continue;
        // To whole dots, or the letters would be less sharp than the game's
        if (before) at = std::round(at + (spaced ? space : between) + SideOf(before, row.big).right + SideOf(c, row.big).left);
        for (PlatePiece piece : drawn->pieces) piece.left += at, pieces.push_back(piece);
        at += drawn->wide;
        before = c, spaced = false;
    }
    if (pieces.empty()) return;
    const float size = std::min(1.0f, kPlateWidest / at);
    const float left = std::round(kMiddle - at * size / 2), top = float(row.top) + float(row.high) * (1 - size) / 2;
    for (PlatePiece& piece : pieces) {
        piece.left = left + piece.left * size, piece.top = top + piece.top * size, piece.size *= size;
        out.push_back(piece);
    }
}

}  // namespace

std::vector<PlatePiece> PlatePieces(const PlateLines& lines)
{
    std::vector<PlatePiece> out;
    for (size_t i = 0; i < lines.size(); ++i) AddLine(out, lines[i], kRows[i]);
    return out;
}

bool CanWrite(std::string_view line)
{
    return std::ranges::all_of(line, [](char c) { return c == ' ' || Draw(c, false); });
}

}  // namespace sf3tsoereborn::menu
