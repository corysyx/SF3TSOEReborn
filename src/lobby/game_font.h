// The menu font of the game, made from the player's own copy of it, so that what we draw looks like the rest. The game keeps
// it as a Flash font in assets/zip/font.wad.zip; this gives it as a TrueType font. Standard library only.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::lobby {

using Bytes = std::vector<uint8_t>;

// Raw "deflate" data, unpacked; nothing when it's damaged or bigger than `most`.
std::optional<Bytes> Inflate(std::span<const uint8_t> packed, size_t most);
// The first file in a zip whose name ends with `name`.
std::optional<Bytes> FromZip(std::span<const uint8_t> zip, std::string_view name);
// The font called `name` in an uncompressed Flash file, as a TrueType font. Its size is the height of the letter square, as
// in the game: 24 here is as big as 24 there. Only its space is wider.
std::optional<Bytes> FlashFontToTrueType(std::span<const uint8_t> flash, std::string_view name);

// All of it: from the bytes of font.wad.zip.
std::optional<Bytes> MenuFont(std::span<const uint8_t> zip);

}  // namespace sf3tsoereborn::lobby
