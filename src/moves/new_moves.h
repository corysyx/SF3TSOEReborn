// New moves: a Hadoken for Sean, as Ken's and with an EX one, and Akuma's Hadoken in the air for Ryu and Ken. They are made of what
// the game has: its commands, animations, projectiles and code, put in the lists of fighters who don't have them. How the game does
// moves, and what each address is: docs/new-moves.md. The addresses are for the game without a title update.
// No ReXGlue code in here, so it can be tested without the game.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::moves {

inline constexpr int kRyu = 2, kKen = 11, kSean = 12, kAkuma = 14;

// Puts the new moves in the game's lists, or its own back. Between fights only: it changes what a fight reads all the time.
// False: these aren't the lists that it knows, and nothing was changed.
bool SetNewMoves(uint8_t* base, bool on);
// The game copies a fighter's animations' addresses to another list as he loads. Puts ours there; wanted before each use of it.
void KeepAnimations(uint8_t* base, bool on);

// The place of a fighter's new command among his, or 0. The game only takes as many commands as it says each fighter has, so this one has to
// be made ready by itself, right after it did the others.
int NewCommand(int fighter);
uint32_t CommandAt(const uint8_t* base, int fighter, int place);

// Ryu's and Ken's new move has Akuma's number, which the game does nothing with for them. True: this fighter is doing it.
bool InAirHadoken(const uint8_t* base, uint32_t fighter);
inline constexpr uint32_t kPaths = 0x1E4;  // of a fighter: how his moves go through the air
uint32_t AkumasPaths(const uint8_t* base);

}  // namespace sf3tsoereborn::moves
