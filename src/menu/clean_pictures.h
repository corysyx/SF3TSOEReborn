// How much memory the game sets aside for a compressed picture. Standard library only.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::menu {

// `format` is Direct3D's for the console. 0 for a picture that isn't DXT1, DXT3 or DXT5.
constexpr uint32_t PictureMemory(uint32_t width, uint32_t height, uint32_t format)
{
    const uint32_t kind = format & 0x3F;
    const uint32_t square = kind == 18 ? 8 : kind == 19 || kind == 20 ? 16 : 0;  // bytes for 4 by 4 dots
    if (!square || !width || !height || width > 8192 || height > 8192) return 0;
    const uint32_t across = (width + 3) / 4, down = (height + 3) / 4;
    // Tiled, as the menus' pictures are, comes in whole areas of 32 by 32 squares. Plain rows, as the character select's and the
    // fight's pictures are, only fill up each row, to 32 squares. Taking those for tiled wiped the start of the next thing in memory.
    return ((across + 31) & ~31u) * (format & 0x100 ? (down + 31) & ~31u : down) * square;
}

}  // namespace sf3tsoereborn::menu
