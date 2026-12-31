// Which projectile looks like which. Only the drawing changes: speed, hits and damage stay those of the move. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "colours/colour_set.h"

namespace sf3tsoereborn::colours {

// How a projectile can look. The game has all of this in its own lists; see docs/colours.md.
struct ProjectileLook {
    const char *owner, *name;
    int file;          // of the pictures: a fighter's own is his number + 1, kSharedPictures is Effect/ef07_A.bin
    int fighter;       // whose colour file
    int row;           // in that file; from kFirstShared on in the shared one
    int first, last;   // the pictures while it flies
    int show;          // the picture for the menu
    int record;        // in 0x820CCCF0, for how it ends; -1: that stays as it is
    int tall, dots;    // of its pictures, on average
    int above;         // how much the pictures add to the row they're drawn with
    int rows, to_rows; // which of the rows from 19 (or its own shared one) on its pictures use, first and last
    bool blue = false; // in the shades of Ryu's Hadoken
    int second = 0;    // many are two drawings in turn, each in colours of its own: one of the other kind
    int ends = 0, to_end = 0;  // the pictures of how it ends that have more colours of the same row
    bool fades = false;        // the game has pictures of it running out; the others never do, and have a stand-in there
    std::string FullName() const { return std::string(owner) + " " + name; }
};
inline constexpr int kSharedPictures = 27;
std::span<const ProjectileLook> ProjectileLooks();
// The ways a projectile ends, by their place in the game's record of it: it runs out, it hits, and two more.
inline constexpr int kRunsOut = 9, kHits = 10, kLastEnd = 12;
// Which of a look's own ends to show for one of those. Chun-Li's Kikoken runs out after half a second and Oro's disk after one or two; a
// Hadoken flies until it's off the screen. What the game has for a Hadoken that runs out is dust from the floor, with colours that are
// black in Sean's and Remy's rows. So a look that never runs out bursts as when it hits.
constexpr int EndShown(const ProjectileLook& look, int end) { return end == kRunsOut && !look.fades ? kHits : end; }

// The projectiles that can look like another one: whose, and the game's animations for it, weak to strong and EX.
struct Thrown {
    int fighter;
    const char* name;  // as in effects.h
    int looks;         // which of ProjectileLooks is this one, or -1
    std::initializer_list<uint8_t> animations;
};
std::span<const Thrown> AllThrown();
inline constexpr int kMostThrown = 5;                 // by one fighter
int ThrownBy(int fighter, std::string_view name);     // its place in AllThrown, or -1
// Akuma's one from the air is drawn flying down, and all others level. How far its pictures have to be turned so that it's drawn the way
// that the projectile flies, in degrees; 0 when it is already.
double TurnFor(int thrown, int look);
bool FliesDown(int thrown);

// In the menu each pair has its own set of colours, kept in Changes under a row that no file has.
inline constexpr int kFirstSwap = 600;
constexpr int SwapRow(int thrown, int look) { return kFirstSwap + 20 * thrown + look; }

// The new moves (moves/new_moves.h) throw projectiles that the game has no colours of for these fighters: his flies like `flies` and
// looks like `look`, in the blue of Ryu's Hadoken; Ken's in the colours of his fire, with that on.
struct NewThrown { int fighter; const char* name; std::initializer_list<uint8_t> flies; int look; };
std::span<const NewThrown> AllNewThrown();
bool IsNew(int thrown);  // a place in AllThrown
// And these look like another one with the new moves on, in the fighter's own colours for it: lightning and fire, as they hurt.
struct Livened { int fighter, first, last, look; bool down; double size = 1; };  // records in 0x820CCCF0; `down`: from the air
std::span<const Livened> AllLivened();
// A set of colours with the shades of another one, light for light.
std::map<int, Colour> InShadesOf(const std::map<int, Colour>& colours, const std::map<int, Colour>& shades);

// What one of the buttons does to his projectiles.
struct Swaps {
    std::map<int, int> looks;  // a place in AllThrown, and one in ProjectileLooks
    Changes colours;           // by SwapRow
    std::map<int, int> sizes;  // the same, in percent; without one it's FittingSize
    bool operator==(const Swaps&) const = default;
};
inline constexpr int kSmallest = 30, kBiggest = 150, kSizeStep = 10;
int FittingSize(int thrown, int look);  // so that it's about as big as the projectile was; never bigger than it is
int SizeOf(const std::map<int, int>& sizes, int thrown, int look);
// By the look that a fighter is picked in, so that each is a whole one: kPicked in fighters.h, for the original and for each colour pack.
using ButtonSwaps = std::array<Swaps, kLooks>;
std::string SwapsToText(const ButtonSwaps& swaps);
std::optional<ButtonSwaps> SwapsFromText(std::string_view text, int fighter, std::string* problem = nullptr);

// What the other player online has to know to see this fighter as we do, besides the outfit, which the game itself sends: the colours of
// his effects and hit sparks, and what his projectiles look like. As a message, and back.
struct SentLook {
    int fighter = 0;
    Changes effects;  // effect rows only
    Swaps swaps;      // with a size and colours only for the looks that he has
    Changes sparks;   // his hit sparks, 0 for when he's player 1 and 1 for player 2
    bool operator==(const SentLook&) const = default;
};
inline constexpr size_t kMostSent = 5200;  // more than all of one fighter's projectiles and effects; online/link_wire.h carries as much
std::string PackLook(const SentLook& look);
// What arrives comes from another PC: anything that isn't exactly right gives nothing.
std::optional<SentLook> UnpackLook(std::string_view packed);

}  // namespace sf3tsoereborn::colours
