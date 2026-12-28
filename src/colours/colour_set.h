#pragma once

// A player's own colours for the fighters: which colours are changed, and the text file they're kept in.
// How the game keeps its colours: docs/colours.md. No ReXGlue code in here, so tests/host can test it without the game.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace sf3tsoereborn::colours {

inline constexpr int kFighters = 20;   // the game's numbers: 0 Gill, 1 Alex, 2 Ryu, ...
inline constexpr int kOutfits = 13;    // 0 to 6: X, Y, RB, A, B, RT, X+B+RB. 7 to 12: the colour packs' X, Y, RB, A, B, RT
inline constexpr int kFirstEffect = 16, kEndEffects = 26;  // rows of the same file: effects, the same for all outfits
// Rows of the game's table of colours in use, from assets/Colors/default.bin: effects that both players share.
inline constexpr int kFirstShared = 32, kEndShared = 64;
inline constexpr int kColours = 64;    // in one outfit; 0 is see-through

struct Colour {  // each 0 to 31, all the game can show
    uint8_t red = 0, green = 0, blue = 0;
    bool operator==(const Colour&) const = default;
};

// The game's two bytes for a colour, low byte first in its files: 1 rrrrr ggggg bbbbb.
constexpr uint16_t ToGame(Colour c) { return uint16_t(0x8000 | c.red << 10 | c.green << 5 | c.blue); }
constexpr Colour FromGame(uint16_t v) { return {uint8_t(v >> 10 & 31), uint8_t(v >> 5 & 31), uint8_t(v & 31)}; }

// 0 to 31 as 0 to 255, with both ends the same.
constexpr uint8_t ToFull(uint8_t part) { return uint8_t(part << 3 | part >> 2); }

// The full set: 64 colours of four bytes, opaque, red, green, blue.
inline constexpr size_t kFullSize = 4 * size_t(kColours);
constexpr Colour FromFull(const uint8_t* at) { return {uint8_t(at[1] >> 3), uint8_t(at[2] >> 3), uint8_t(at[3] >> 3)}; }
void ApplyFull(const std::map<int, Colour>& colours, std::span<uint8_t> set);

// One fighter's changed colours: outfit or effect row, then colour number.
using Changes = std::map<int, std::map<int, Colour>>;

// As a text file, and back:
//   outfit 0
//   2 = 31 28 10
//   effect 20
//   1 = 31 31 31
// Empty lines and lines that start with # are skipped. A file with anything wrong gives nothing, and says where.
std::string ToText(const Changes& changes);
std::optional<Changes> FromText(std::string_view text, std::string* problem = nullptr);

// Puts the changes into a fighter's colour file, as the game has it in memory. A file too short for an outfit is left alone.
void Apply(const Changes& changes, std::span<uint8_t> file);

// The effects of one fighter as a message for the other player online, and back. Rows without changes aren't in it, and neither
// is what no longer fits: projectiles go first, flashes last.
// What arrives comes from another PC: anything that isn't exactly right gives nothing.
struct EffectColours {
    int fighter = 0;
    Changes changes;  // effect rows only
    bool operator==(const EffectColours&) const = default;
};
std::string PackEffects(int fighter, const Changes& changes);
std::optional<EffectColours> UnpackEffects(std::string_view packed);

}  // namespace sf3tsoereborn::colours
