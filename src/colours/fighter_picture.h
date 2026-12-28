// Reads one picture of a fighter from the player's own assets/Player/plNN.bin. The format: docs/colours.md. Standard library only.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

struct Picture {
    struct Run { uint16_t x, y, width; uint8_t colour; };  // a row of dots in the same colour, 1 to 63
    int width = 0, height = 0;
    std::vector<Run> runs;
    std::array<uint32_t, 64> dots{};  // how many dots each colour has
    int left = 0, top = 0;                    // from the point where the game has the fighter or the thing
};

std::optional<Picture> ReadPicture(std::span<const uint8_t> file, size_t number);
// Ryu's file with a colour of its own for his belt. In the game's pictures its black is the same one as in his hair and his
// outlines; here it's kBelt, which his pictures don't use. Nothing when the file isn't as expected.
inline constexpr int kBelt = 42, kBlack = 1;
// Looks saved before his belt had that colour may have it as one more shade of skin. That's taken out: his belt is black then.
void NoSkinOnBelt(Changes& ryus);
std::optional<std::vector<uint8_t>> WithOwnBelt(std::span<const uint8_t> file);
// Turned around the point where the game has it, so that what flies level to the left flies down by this many degrees (up when negative).
Picture Turned(const Picture& picture, double degrees);
// The air Hadoken of Ryu and Ken (moves/new_moves.h) is drawn with the pictures of their heavy punch in a jump. These have Akuma's open hand
// instead of the fist, in their own colours: the four use the same numbers for skin and gloves. Their file and his; nothing for another picture.
inline constexpr int kFirstOpenHand = 581, kLastOpenHand = 582;
std::optional<Picture> WithOpenHand(std::span<const uint8_t> file, std::span<const uint8_t> akumas, int number);
// Smaller by a factor, with its middle at that place.
Picture Shrunk(const Picture& picture, double size, int middle_x, int middle_y);
// Pictures of our own in the game's format, in two parts as it wants them. The numbers of the first picture and the first square are ours
// to choose: the parts are for a place in memory that begins that many numbers earlier. `row` is what they add to their row of colours.
struct PictureParts { std::vector<uint8_t> pictures, squares; };
PictureParts MakePictures(std::span<const Picture> pictures, uint32_t first_picture, uint32_t first_square, uint32_t row,
                          std::span<const Picture> in_front = {}, uint32_t their_row = 0);  // for each picture, one on top of it in another row
uint32_t RowOf(std::span<const uint8_t> file, size_t number);  // what a picture of the game's adds
// All of them as one, below each other.
Picture Stack(std::span<const Picture> pictures);

}  // namespace sf3tsoereborn::colours
