// Which projectile looks like which. Only the drawing changes: speed, hits and damage stay those of the move. Standard library only.
#pragma once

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
    int above;         // how much the pictures add to the row they're drawn with
    std::string FullName() const { return std::string(owner) + " " + name; }
};
inline constexpr int kSharedPictures = 27;
std::span<const ProjectileLook> ProjectileLooks();

// The projectiles that can look like another one: whose, and the game's animations for it, weak to strong and EX.
struct Thrown {
    int fighter;
    const char* name;  // as in effects.h
    std::initializer_list<uint8_t> animations;
};
std::span<const Thrown> AllThrown();
inline constexpr int kMostThrown = 4;                 // by one fighter
int ThrownBy(int fighter, std::string_view name);     // its place in AllThrown, or -1

// In the menu each pair has its own set of colours, kept in Changes under a row that no file has.
inline constexpr int kFirstSwap = 600;
constexpr int SwapRow(int thrown, int look) { return kFirstSwap + 20 * thrown + look; }

struct Swaps {
    std::map<int, int> looks;  // a place in AllThrown, and one in ProjectileLooks
    Changes colours;           // by SwapRow
    bool operator==(const Swaps&) const = default;
};
std::string SwapsToText(const Swaps& swaps);
std::optional<Swaps> SwapsFromText(std::string_view text, int fighter, std::string* problem = nullptr);

}  // namespace sf3tsoereborn::colours
