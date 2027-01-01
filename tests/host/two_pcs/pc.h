// One PC of the test: a process with a data folder, the real hooks, the real link, and a model of what the game does around them.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

#include "colours/colour_set.h"
#include "colours/projectiles.h"

namespace two_pcs {

using sf3tsoereborn::colours::Colour;
using Palette = std::array<Colour, sf3tsoereborn::colours::kColours>;

// Made-up game files, the same on all PCs: any two sets of colours differ nearly everywhere.
constexpr Colour MadeUp(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t x = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du;
    x ^= x >> 15, x *= 0x2C1B3C6Du, x ^= x >> 12, x *= 0x297A2D39u, x ^= x >> 15;
    return {uint8_t(x & 31), uint8_t(x >> 5 & 31), uint8_t(x >> 10 & 31)};
}
constexpr Colour OfFile(int fighter, int row, int n) { return MadeUp(uint32_t(100 + fighter), uint32_t(row), uint32_t(n)); }
constexpr Colour OfPack(int fighter, int pack, int outfit, int n) { return MadeUp(uint32_t(200 + fighter), uint32_t(pack * 10 + outfit), uint32_t(n)); }
constexpr Colour OfShared(int row, int n) { return MadeUp(300, uint32_t(row), uint32_t(n)); }  // default.bin
constexpr Colour OfSparks(int player, int n) { return MadeUp(400, uint32_t(player), uint32_t(n)); }

// What's on the screen of a PC, as the graphics card has it
inline constexpr int kFirstFree = 462, kFreeRows = 28, kMostShown = 8, kMostThings = 2;
struct SeenProjectile { int animation = -1, file = -1, picture = 0, row = 0, size = 0; bool lent = false; };
struct SeenThing { int shared = -1, drawn = -1; Palette colours{}; };  // what a fighter throws in a shared row's colours: that row, and the one it's really drawn with
struct Seen {
    std::array<int, 2> fighter{}, outfit{};
    std::array<Palette, 2> body{};                           // the strips that the fighters are painted with
    std::array<Palette, 64> rows{};                          // the table: 16 for each player, then the shared ones
    std::array<Palette, kFreeRows> free{};                   // for projectiles that look like others
    std::array<std::array<SeenProjectile, kMostShown>, 2> thrown{};
    std::array<std::array<SeenThing, kMostThings>, 2> things{};
};

struct Order {
    enum class What : int {
        kHost, kJoin, kReply, kLeave, kState,  // the player's, by play_online.cpp
        kHostAs, kJoinAs, kReplyAs, kStateAs,  // the link alone, as version `a`; `b`: with an address server
        kMatch,         // an online match is made: `a` our side, `b` and `c` the packs set in the two profiles
        kMatchOver,
        kNobody,        // offline: nobody is signed in for side `a` (player 2 in training); `b`: 1 somebody is again
        kSelect,        // the character select, afresh; `a`: 1 with the game's waits (kSlow)
        kPick,          // one frame of it: `a` and `b` the two controllers, `c` the fighters under the cursors, and kTimeIsUp, kAgain
        kKeep, kBack,   // what the game saves for winding back, into and out of place `a`
        kLoad,          // the colour file of player `a` has loaded
        kFight, kSwapSides, kSee,
        kArrived,       // `a`: nothing of the game's messages is on its way; text: what the friend's link sent of how he looks
        kQuit,
    } what;
    int a = 0, b = 0, c = 0;
};
// More of a frame, in `c` of kPick: the timer has run out; the frame is one that was wound back and is played again (0x821FBE58)
inline constexpr int kTimeIsUp = 0x10000, kAgain = 0x20000, kKeptPlaces = 32;
struct Answer {
    int state = 0, a = 0, b = 0;
    std::array<int, 2> step{}, kept{}, outfit{};
    // The menu after picking as the screen has it now (PickViews), and what was heard and sent so far
    std::array<int, 2> menu_on{}, menu_look{}, menu_starts{};
    int sounds = 0, sets_sent = 0;
    Seen seen;
};

// Runs a PC until it's told to quit. `place` is 1 to 3.
void RunPc(int pipe, int place, const std::filesystem::path& folder, int packs, uint16_t address_server, uint16_t game_port);

bool SendText(int pipe, const Order& order, const std::string& text);
bool ReadExactly(int pipe, void* to, size_t size);

// What colour_screen.cpp reads, from any folder. It needs the toolkit's drawing, so the few lines are here again; the reading itself is the real one.
std::string ReadText(const std::filesystem::path& path);
sf3tsoereborn::colours::Changes ReadChanges(const std::filesystem::path& folder, int fighter);
sf3tsoereborn::colours::ButtonSwaps ReadSwaps(const std::filesystem::path& folder, int fighter);

}  // namespace two_pcs
