// Two things that a player can change about a move in Move Edit (move_list.h) while a fight runs: the motion that it's done with, and
// whose version of it a fighter does. Ryu, Ken and Akuma each have their own Hadoken, Shoryuken and Tatsumaki Senpukyaku, with their own
// timing, path and hits, but in the same drawings. How the game does moves: docs/new-moves.md. The addresses are for the game without a
// title update. No ReXGlue code in here, so it can be tested without the game.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "moves/move_list.h"

namespace sf3tsoereborn::moves {

// What one player's fighter does differently, made from his Custom once and used every frame.
struct Plan {
    struct Change {
        int place = 0, slot = 0;  // of the move's own command, and where it's read. Those differ when the game has to look for it earlier or later
        int donor = 0;            // whose version, or 0: his own
        int ex = 0;               // Akuma's: whose with two buttons, or 0: as with one
        Input input{};            // what it's done with, or motion -1: as its own command says
        bool operator==(const Change&) const = default;
    };
    uint64_t off = 0;  // places of commands whose motion does nothing
    std::vector<Change> changes;
    bool operator==(const Plan&) const = default;
};
Plan PlanOf(int fighter, const Custom& custom);

// While the game reads a player's inputs, the commands that it reads are the ones that he chose. The game's lists are for a fighter, not for
// a player, so they're as they were right after it.
class OwnInputs {
public:
    OwnInputs(uint8_t* base, uint32_t fighter, const Plan& plan);
    ~OwnInputs();
    OwnInputs(const OwnInputs&) = delete;
    OwnInputs& operator=(const OwnInputs&) = delete;
    struct Start { int place; uint32_t command; };
    // The ones that the game is still reading as another command. It's told to begin them from the start; what's left is to make them ready.
    std::vector<Start> ToStart();

private:
    struct Put { uint32_t at, own; };
    uint8_t* base_;
    uint32_t player_;
    std::vector<Put> put_;
    std::vector<Start> read_;
};

// Before the game looks whether a special move comes out: what each motion leads to. The game keeps that for each player.
void Arrange(uint8_t* base, uint32_t fighter, const Plan& plan);
// After it: one came out, so its line has to be that of the move and not of the motion.
void Settle(uint8_t* base, uint32_t fighter, const Plan& plan);

// Whose move a fighter is in the middle of, or 0 for one of his own. It's in what the game saves with its state, so it's right again when
// an online fight is wound back.
int DonorNow(const uint8_t* base, uint32_t fighter);

// Whose animation a fighter is in, or 0 for one of his own. Longer than DonorNow: also while the game holds both for a moment after a hit,
// and as he gets up from the landing, which it does outside of the move.
int AnimationOwner(const uint8_t* base, uint32_t fighter);
// Who an attack belongs to: a fighter's, or something's that he threw. As it lands, the game asks for the attacker's number to look up how
// the other one flies and how much it hurts. 0: the attacker's own.
int AttackOwner(const uint8_t* base, uint32_t attacker);
// How somebody flies who is hit goes by the attacker's number, from a list that only has the paths of the two fighters who are there. This
// puts another one's in it. Without them the game reads from address 0 and stops.
void BringFlightPaths(uint8_t* base, int owner);

// For as long as the game runs a frame of the other one's move: all that belongs to him (animations, paths, boxes, hits) in place of the
// fighter's own.
class Borrowed {
public:
    Borrowed(uint8_t* base, uint32_t fighter, int donor);
    ~Borrowed();
    Borrowed(const Borrowed&) = delete;
    Borrowed& operator=(const Borrowed&) = delete;
    static constexpr size_t kTables = 24;

private:
    uint8_t* base_;
    uint32_t fighter_;
    std::array<uint32_t, kTables> own_;
};
// Right after the game has read a step of the animation: the fighter's own drawing, and none of Ken's flames.
void OwnDrawing(uint8_t* base, uint32_t fighter, int donor);
uint32_t OwnVoice(const uint8_t* base, uint32_t fighter, int donor, uint32_t sound);
// Ken's Shoryuken burns. Nobody else's version of it does.
bool DoesNotBurn(const uint8_t* base, uint32_t fighter);

int PictureOf(int fighter, int donor, int picture);  // counted from each one's first

}  // namespace sf3tsoereborn::moves
