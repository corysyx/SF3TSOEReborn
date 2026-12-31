// The name of a stage on the page where one is picked for a match: three lines, put together from the letters in the game's own picture of
// its names, so an old stage's looks like the others. Only where each letter is and where it goes. Standard library only.
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

using PlateLines = std::array<std::string, 3>;  // the country in large letters, the place, whose it is

// The game draws a name as one piece of hirez/endscreens/handicap_text, this large
inline constexpr int kPlateWide = 560, kPlateHigh = 159;
// The box around it has more room than that
inline constexpr float kPlateWidest = 760;

// A piece of that picture, and where it goes: in dots of a 1280 x 720 screen, from the left upper corner of the game's own piece.
struct PlatePiece {
    int x, y, wide, high;
    float left, top, size;  // 1: as large as in the picture
};
// Capitals, 0, 1, 2, 5, 8, spaces, - and '. The picture has no other numbers, and anything else is left out: see CanWrite.
std::vector<PlatePiece> PlatePieces(const PlateLines& lines);
bool CanWrite(std::string_view line);

}  // namespace sf3tsoereborn::menu
