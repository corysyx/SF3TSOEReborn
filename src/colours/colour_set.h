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
// The looks a fighter can be picked in, in rows of seven: his own, those of each colour pack (DLC), all by the game's order of the buttons,
// and the player's custom ones, which start from his own. Changes keeps all but the first in rows of their own, which no file has.
inline constexpr int kLooksEach = 7, kPacks = 3, kCustomPack = kPacks, kLookRows = kPacks + 1, kLooks = kLooksEach * kLookRows;  // kPacks: with the original as number 0
constexpr bool IsCustom(int look) { return look / kLooksEach == kCustomPack; }
inline constexpr int kFirstPackRow = 100, kEndPackRows = kFirstPackRow + kLooks - kLooksEach;
constexpr int RowOfLook(int look) { return look < kLooksEach ? look : kFirstPackRow + look - kLooksEach; }
constexpr bool IsPackRow(int row) { return row >= kFirstPackRow && row < kEndPackRows; }
constexpr bool IsEffectRow(int row) { return row >= kFirstEffect && !IsPackRow(row); }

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
//   outfit 0          (100 to 106 are the first colour pack's, 107 to 113 the second's, 114 to 120 custom)
//   2 = 31 28 10
//   effect 20
//   1 = 31 31 31
// Empty lines and lines that start with # are skipped. A file with anything wrong gives nothing, and says where.
std::string ToText(const Changes& changes);
std::optional<Changes> FromText(std::string_view text, std::string* problem = nullptr);

// Puts the changes into a fighter's colour file, as the game has it in memory. A file too short for an outfit is left alone.
void Apply(const Changes& changes, std::span<uint8_t> file);

// Gill's file has his rows twice, the second time with the fire and the ice on the other side, for when he turns around. What a change
// of his is there: the two sides trade places, and everything else stays.
inline constexpr int kGillTurned = 28;  // so many rows further on
inline constexpr size_t kGillFile = 7168;  // twice as long as the others'
constexpr int OnTurnedGill(int colour) { return colour >= 1 && colour <= 15 ? colour + 16 : colour >= 17 && colour <= 31 ? colour - 16 : colour; }
Changes WithTurnedGill(const Changes& changes);  // his outfits' changes, for both

// Gill glows. In a fight the game paints colours 0 to 47 of both his rows again every four frames, from 21 steps that are in its program: light runs
// down each side, and the hair flares up. So what his file gives for those is never seen, and a player's own colours have to go into each step.
inline constexpr int kGillGlows = 48;
using GlowRow = std::array<Colour, kGillGlows>;
// One step as the game has painted it, in the player's colours. `normal` and `his` are the same row of his file, without and with the changes.
// Each colour of a step is one of the row's, mostly from another place in the same part of him, sometimes lighter or darker: it becomes the
// player's colour from that place, lighter or darker by as much. Where nothing is changed the step stays exactly as it is.
void GlowInHisColours(const GlowRow& normal, const GlowRow& his, GlowRow& step);

// Whether a fighter's file, the shared one or a colour pack can have changes in this row.
bool IsRow(int row);

}  // namespace sf3tsoereborn::colours
