// New moves: a Hadoken for Sean, as Ken's and with an EX one, and Akuma's Hadoken in the air for Ryu and Ken. They are made of what
// the game has: its commands, animations, projectiles and code, put in the lists of fighters who don't have them. How the game does
// moves, and what each address is: docs/new-moves.md. The addresses are for the game without a title update.
// No ReXGlue code in here, so it can be tested without the game.
#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace sf3tsoereborn::moves {

inline constexpr int kRyu = 2, kKen = 11, kSean = 12, kAkuma = 14;

// Puts the new moves of these fighters in the game's lists, and its own back for the others. Between fights only: it changes what a fight
// reads all the time. False: these aren't the lists that it knows, and nothing was changed. No more than two of the three at a time.
// `tackle`: Sean's makes room for his Hadoken; without, it stays the game's own.
bool SetNewMoves(uint8_t* base, std::span<const int> fighters, bool tackle = true);
// The game copies a fighter's animations' addresses to another list as he loads. Puts ours there; wanted before each use of it.
void KeepAnimations(uint8_t* base, std::span<const int> fighters);

// What a fighter's own fireball does with the new moves on, by its record (0x820CCCF0): how it hurts to look at, and for the EX ones how hard.
enum Hurts : uint8_t { kPlain = 0, kFire = 1, kElectricity = 2 };  // as in the game's own hits
struct Fireball {
    int fighter, first, last;  // records
    Hurts hurts;
    int hit = 0;    // in the game's list of hits; 0: as it was
    int hits = 0;   // how many; the same
};
// `effect`: with the fire or the lightning. Without, only the EX ones in the air are anything special, as those are new.
const Fireball* FireballOf(int fighter, int record, bool effect = true);

// The place of a fighter's new command among his, or 0. The game only takes as many commands as it says each fighter has, so this one has to
// be made ready by itself, right after it did the others.
int NewCommand(int fighter, int which = 0);  // 1: Sean's Shoryuken; Ryu's new Super Arts: 2 in the air, 3 on the ground
int ReplacedCommand(int fighter);           // the place of the one that it takes the motion of, or 0
uint32_t CommandAt(const uint8_t* base, int fighter, int place);

// Ryu's and Ken's new move has Akuma's number, which the game does nothing with for them. True: this fighter is doing it.
bool InAirHadoken(const uint8_t* base, uint32_t fighter);
inline constexpr uint32_t kPaths = 0x1E4;  // of a fighter: how his moves go through the air
uint32_t AkumasPaths(const uint8_t* base);
// Ryu's Shinku Tatsumaki Senpukyaku stays at the height that it gets to until the spinning is over. Before a frame of an attack of his.
void HoldSpin(uint8_t* base, uint32_t fighter);

// Sean's Shoryuken is Ken's to the last box, so while the game runs a frame of it he borrows Ken's paths, boxes and hits.
bool InUppercut(const uint8_t* base, uint32_t fighter);
class UppercutTables {
public:
    UppercutTables(uint8_t* base, uint32_t fighter);
    ~UppercutTables();
    UppercutTables(const UppercutTables&) = delete;
    UppercutTables& operator=(const UppercutTables&) = delete;

private:
    struct Table { uint32_t at, number; };  // of a fighter, and in the list of his data
    static constexpr std::array<Table, 14> kTables{{{0x1DC, 12}, {0x1E0, 10}, {0x1E4, 11}, {0x1E8, 13}, {0x1EC, 14}, {0x1F8, 15}, {0x26C, 16},
                                                    {0x280, 17}, {0x288, 18}, {0x298, 19}, {0x2A0, 20}, {0x2A8, 21}, {0x2B4, 22}, {0x2BC, 23}}};
    uint8_t* base_;
    uint32_t fighter_;
    std::array<uint32_t, kTables.size()> own_;
};

}  // namespace sf3tsoereborn::moves
