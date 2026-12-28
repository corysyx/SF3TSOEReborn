// The new moves as they're chosen: on the plates of the Super Arts, after a fighter is picked. What each plate says, what a button does
// there, how the choice is kept in the game's own two variables, and which pieces of the game's own lettering make up the words.
// Standard library only.
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::moves {

// What can be chosen, one bit each. By fighter: Ryu's and Ken's Hadoken in the air, Sean's Hadoken; Ryu's lightning, Ken's fire, Sean's
// Shoryuken; and Ryu's Super Arts: the Shinku Hadoken in the air, the Shinku Tatsumaki Senpukyaku.
enum Choice : uint32_t { kFirstMove = 1, kSecondMove = 2, kAirSuper = 4, kSpin = 8, kEveryMove = 15 };

struct Plate {
    enum Kind : uint8_t { kMove, kEffect, kOriginal, kReady };
    std::string_view name;
    Kind kind;
    uint32_t choice = 0;   // for kMove and kEffect
    bool motion = false;  // show how it's done: down, forward and punch
};
std::span<const Plate> PlatesOf(int fighter);  // none for a fighter who has nothing new

// The choice while it's being made. The game keeps the row of the Super Art in two bytes for each player and uses three values of
// them, so the rest is in there too: that way it's saved, and online wound back, with everything else.
struct Choosing {
    int art = 0;     // the Super Art that's really picked
    int row = 0;     // of the game's three plates, the one in front
    int plate = 0;   // of ours
    uint32_t chosen = kEveryMove;
};
bool IsOurs(uint16_t kept);  // or the game's own, picking a Super Art
uint16_t Keep(const Choosing& now);
Choosing Kept(uint16_t kept);

// The same after it's made: with the last Super Art picked, one byte for each player.
bool HasChoice(uint8_t kept);
uint8_t KeepChoice(int art, uint32_t chosen);
int ArtOf(uint8_t kept);
uint32_t ChoiceOf(uint8_t kept);

// A button on the plate in front. True: that's it, on to the next thing.
bool Press(Choosing& now, std::span<const Plate> plates);
void Moved(Choosing& now, int row, std::span<const Plate> plates);  // the game went to this row
const Plate& PlateAt(const Choosing& now, int row, std::span<const Plate> plates);  // what one of the game's three says

// A piece of the game's lettering, and where it goes on a plate: from its middle, in dots of a 1280 x 720 screen, right and down.
struct Piece {
    int sheet, x, y, wide, high;  // sheet 0: hirez_loc/sa_names1f, 1: sa_names2f
    float left, top, size;
    uint32_t colour;
};
inline constexpr uint32_t kWhite = 0xFFFFFFFF, kYellow = 0xFFFFC800, kGrey = 0xFF9A9AA0;
std::vector<Piece> Words(const Plate& plate, uint32_t chosen, bool secret);  // `secret`: the other player's, online

// What each fighter had last, in a small file.
uint32_t SavedChoice(const std::filesystem::path& file, int fighter);
void SaveChoice(const std::filesystem::path& file, int fighter, uint32_t chosen);

}  // namespace sf3tsoereborn::moves
